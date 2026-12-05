--[[
  Black Market Auctioneer  (MoP-style rotating rare-item auction) for AzerothCore + ALE (mod-ale / Eluna API)
  ---------------------------------------------------------------------------------------------------------
  * A rotation picks ITEMS_PER_ROTATION random items from world.custom_blackmarket_pool every ROTATION_HOURS.
  * Players talk to the NPC (creature entry NPC_ENTRY), pick an item and type a bid in gold.
  * Gold is taken immediately. If someone outbids you the gold is returned by mail. When the timer ends the highest
    bidder receives the item by mail; with no bids the item simply expires.
  * All state lives in the CHARACTER database (custom_blackmarket_*), every write is synchronous, so a crash/restart
    never double-sells or forgets an auction; on startup the script just carries on with whatever is in the tables.
  * Bots (mod-playerbots) cannot use this NPC: a bot never opens a gossip menu, and bot characters are also refused
    explicitly if ALLOW_BOTS = false and player:IsBot() says so.

  Lua 5.1/5.2/5.3/5.4/LuaJIT compatible (no goto, no integer-division, no bit operators).
  Edit the CONFIG table below, then `.reload ale` in-game (or restart worldserver).
]]

local CONFIG = {
    NPC_ENTRY            = 900001,    -- creature_template.entry created by sql/world/20_blackmarket_npc.sql
    NPC_TEXT_ID          = 900001,    -- npc_text row used as the gossip header (same SQL file)

    ITEMS_PER_ROTATION   = 4,         -- how many new auctions are posted per rotation ("items per day")
    ROTATION_HOURS       = 24,        -- time between rotations
    DURATIONS_HOURS      = { 12, 24, 48 }, -- every new auction gets one of these durations at random
    MAX_ACTIVE           = 12,        -- never have more than this many running auctions (rotation is skipped/trimmed)
    REPEAT_COOLDOWN_DAYS = 7,         -- an item listed in the last N days is not picked again (0 = no cooldown)

    MIN_INCREMENT_PERCENT = 5,        -- a new bid must beat the current bid by at least this percent ...
    MIN_INCREMENT_GOLD    = 100,      -- ... or this many gold, whichever is larger
    MAX_BID_GOLD          = 214000,   -- hard cap (WotLK gold cap is 214,748g; ModifyMoney takes a signed 32 bit copper value)
    ANTI_SNIPE_SECONDS    = 0,        -- >0: a bid placed in the last N seconds extends the auction ...
    ANTI_SNIPE_EXTEND     = 300,      -- ... by this many seconds (0 disables anti-sniping)
    MIN_BIDDER_LEVEL      = 1,        -- level required to bid (e.g. 80)
    ALLOW_BOTS            = false,    -- true: playerbot characters may bid if some other script drives them

    TICK_SECONDS         = 30,        -- how often finished auctions are settled / rotations checked
    MAIL_SENDER_GUID     = 0,         -- low guid of the character mails appear to come from (0 = nobody)
    ANNOUNCE_ROTATION    = true,      -- world message when new items are posted
    ANNOUNCE_WINNERS     = true,      -- world message when an item is won
    DEBUG                = false,
}

---------------------------------------------------------------------------------------------------------------
local G = 10000                       -- copper per gold
local TAG = "[BlackMarket] "
local STATIONERY_AUCTION = 62
local MENU_MAIN, MENU_VIEW = 1, 2
local INT_REFRESH, INT_MYBIDS, INT_HELP, INT_CLOSE = 1, 2, 3, 4
local INT_VIEW, INT_BID = 1000000, 2000000  -- intid = base + auction id (ids stay < 1,000,000)

local function log(msg) PrintInfo(TAG .. msg) end
local function dbg(msg) if CONFIG.DEBUG then PrintInfo(TAG .. "(debug) " .. msg) end end
local function now() return os.time() end
local function int(n) return string.format("%d", math.floor(n + 0.5)) end

-- ---------------------------------------------------------------- database helpers
-- CharDBQuery executes synchronously (also for INSERT/UPDATE). We deliberately use it for writes too, so every
-- read afterwards sees the write and there is no window where a restart could lose a payment.
local function cexec(sql) dbg(sql); CharDBQuery(sql) end

local READY = false
local function check_tables()
    local ok, r = pcall(CharDBQuery, "SELECT COUNT(*) FROM custom_blackmarket_auction")
    if not ok or not r then
        log("ERROR: table custom_blackmarket_auction missing - import sql/characters/20_blackmarket_tables.sql into acore_characters. Black Market disabled.")
        return false
    end
    local ok2, w = pcall(WorldDBQuery, "SELECT COUNT(*) FROM custom_blackmarket_pool")
    if not ok2 or not w then
        log("ERROR: table custom_blackmarket_pool missing - import sql/world/20_blackmarket_npc.sql and 21_blackmarket_pool_seed.sql into acore_world. Black Market disabled.")
        return false
    end
    return true
end

local function get_state(k)
    local r = CharDBQuery("SELECT v FROM custom_blackmarket_state WHERE k='" .. k .. "'")
    if r then return tonumber(r:GetString(0)) or 0 end
    return 0
end
local function set_state(k, v)
    cexec("REPLACE INTO custom_blackmarket_state (k, v) VALUES ('" .. k .. "', '" .. int(v) .. "')")
end

-- ---------------------------------------------------------------- formatting
local function fmt_money(copper)
    copper = math.floor(copper)
    local g = math.floor(copper / G)
    local s = math.floor((copper % G) / 100)
    local c = copper % 100
    local gs = tostring(g):reverse():gsub("(%d%d%d)", "%1,"):reverse():gsub("^,", "")
    local out = gs .. "g"
    if s > 0 then out = out .. " " .. s .. "s" end
    if c > 0 then out = out .. " " .. c .. "c" end
    return out
end

local function fmt_time(sec)
    if sec <= 0 then return "ended" end
    local d = math.floor(sec / 86400); sec = sec % 86400
    local h = math.floor(sec / 3600); sec = sec % 3600
    local m = math.floor(sec / 60)
    if d > 0 then return d .. "d " .. h .. "h" end
    if h > 0 then return h .. "h " .. m .. "m" end
    return m .. "m " .. (sec % 60) .. "s"
end

local QUALITY_COLOR = { [0]="9d9d9d", "ffffff", "1eff00", "0070dd", "a335ee", "ff8000", "e6cc80" }
local function item_info(entry)
    local name, q = "item " .. entry, 4
    local ok, t = pcall(GetItemTemplate, entry)
    if ok and t then
        local ok2, n = pcall(function() return t:GetName() end)
        if ok2 and n then name = n end
        local ok3, qq = pcall(function() return t:GetQuality() end)
        if ok3 and qq then q = qq end
    end
    return name, q
end
local function colored_name(entry)
    local n, q = item_info(entry)
    return "|cff" .. (QUALITY_COLOR[q] or "ffffff") .. "[" .. n .. "]|r"
end
local function item_link(entry)
    local ok, l = pcall(GetItemLink, entry)
    if ok and l then return l end
    return colored_name(entry)
end

-- ---------------------------------------------------------------- mail
local function mail(guid, subject, text, money, entry, qty)
    local ok, err
    if entry then
        ok, err = pcall(SendMail, subject, text, guid, CONFIG.MAIL_SENDER_GUID, STATIONERY_AUCTION, 0, money or 0, 0, entry, qty or 1)
    else
        ok, err = pcall(SendMail, subject, text, guid, CONFIG.MAIL_SENDER_GUID, STATIONERY_AUCTION, 0, money or 0, 0)
    end
    if not ok then log("SendMail failed for guid " .. tostring(guid) .. ": " .. tostring(err)) end
    return ok
end

local function notify_online(name, guidlow, msg)
    if not name or name == "" then return end
    local p = GetPlayerByName(name)
    if p and p:GetGUIDLow() == guidlow then p:SendBroadcastMessage(msg) end
end

-- ---------------------------------------------------------------- auction data access
local function row_to_auction(r)
    return {
        id = r:GetUInt32(0), entry = r:GetUInt32(1), qty = r:GetUInt32(2),
        start_bid = r:GetUInt64(3), cur_bid = r:GetUInt64(4),
        bidder = r:GetUInt32(5), bidder_name = r:GetString(6),
        end_time = r:GetUInt32(7), bids = r:GetUInt32(8), tier = r:GetString(9),
    }
end
local COLS = "id, item_entry, quantity, start_bid, current_bid, bidder_guid, bidder_name, end_time, bid_count, tier"

local function load_active()
    local out = {}
    local r = CharDBQuery("SELECT " .. COLS .. " FROM custom_blackmarket_auction WHERE status=0 ORDER BY end_time, id")
    if r then repeat out[#out + 1] = row_to_auction(r) until not r:NextRow() end
    return out
end
local function load_one(id)
    local r = CharDBQuery("SELECT " .. COLS .. " FROM custom_blackmarket_auction WHERE status=0 AND id=" .. int(id))
    if r then return row_to_auction(r) end
    return nil
end

local function min_next_bid(a)
    if a.bids == 0 or a.cur_bid == 0 then return a.start_bid end
    local inc = math.max(math.floor(a.cur_bid * CONFIG.MIN_INCREMENT_PERCENT / 100), CONFIG.MIN_INCREMENT_GOLD * G)
    return a.cur_bid + inc
end

-- ---------------------------------------------------------------- settlement
local function settle_finished()
    local rows = {}
    local r = CharDBQuery("SELECT " .. COLS .. " FROM custom_blackmarket_auction WHERE status=0 AND end_time<=" .. int(now()) .. " ORDER BY id")
    if r then repeat rows[#rows + 1] = row_to_auction(r) until not r:NextRow() end
    for _, a in ipairs(rows) do
        if a.bids > 0 and a.bidder > 0 then
            -- mark first (synchronously): a crash after this line can at worst lose one mail, never duplicate the item
            cexec("UPDATE custom_blackmarket_auction SET status=1, settled_time=" .. int(now()) .. " WHERE id=" .. int(a.id) .. " AND status=0")
            local ok = mail(a.bidder, "Black Market: you won!",
                "Congratulations! Your winning bid of " .. fmt_money(a.cur_bid) .. " took the item. Enjoy your new treasure.",
                0, a.entry, a.qty)
            if ok then
                log(string.format("auction %d SOLD %s to %s for %s", a.id, a.entry, a.bidder_name, fmt_money(a.cur_bid)))
                notify_online(a.bidder_name, a.bidder, "|cffffd700Black Market:|r you won " .. colored_name(a.entry) .. "! Check your mailbox.")
                if CONFIG.ANNOUNCE_WINNERS then
                    SendWorldMessage("|cffffd700[Black Market]|r " .. a.bidder_name .. " won " .. item_link(a.entry) .. " for " .. fmt_money(a.cur_bid) .. "!")
                end
            else
                -- could not deliver: give the money back and flag the auction so a GM can look at it
                cexec("UPDATE custom_blackmarket_auction SET status=3 WHERE id=" .. int(a.id))
                mail(a.bidder, "Black Market: refund", "We could not deliver your item, so your bid of " .. fmt_money(a.cur_bid) .. " is refunded.", a.cur_bid)
                log("auction " .. a.id .. " delivery FAILED, bidder refunded")
            end
        else
            cexec("UPDATE custom_blackmarket_auction SET status=2, settled_time=" .. int(now()) .. " WHERE id=" .. int(a.id) .. " AND status=0")
            log(string.format("auction %d expired with no bids (%s)", a.id, a.entry))
        end
    end
    return #rows
end

-- ---------------------------------------------------------------- rotation
local function load_pool()
    local pool = {}
    local r = WorldDBQuery("SELECT item_entry, tier, min_bid_gold, weight FROM custom_blackmarket_pool WHERE enabled=1 AND weight>0")
    if r then
        repeat
            local e = r:GetUInt32(0)
            local okT, t = pcall(GetItemTemplate, e)
            if okT and t then
                pool[#pool + 1] = { entry = e, tier = r:GetString(1), min_bid = r:GetUInt32(2), weight = r:GetUInt32(3) }
            else
                log("pool item " .. e .. " has no item_template - skipped")
            end
        until not r:NextRow()
    end
    return pool
end

local function rotate(force)
    local active = load_active()
    local room = CONFIG.MAX_ACTIVE - #active
    if room <= 0 then log("rotation skipped: " .. #active .. " active auctions (MAX_ACTIVE)"); return 0 end
    local n = math.min(CONFIG.ITEMS_PER_ROTATION, room)

    local pool = load_pool()
    local blocked = {}
    for _, a in ipairs(active) do blocked[a.entry] = true end
    if CONFIG.REPEAT_COOLDOWN_DAYS > 0 then
        local since = now() - CONFIG.REPEAT_COOLDOWN_DAYS * 86400
        local r = CharDBQuery("SELECT DISTINCT item_entry FROM custom_blackmarket_auction WHERE start_time>=" .. int(since))
        if r then repeat blocked[r:GetUInt32(0)] = true until not r:NextRow() end
    end
    local cand, total = {}, 0
    for _, p in ipairs(pool) do
        if not blocked[p.entry] then cand[#cand + 1] = p; total = total + p.weight end
    end
    if #cand == 0 and CONFIG.REPEAT_COOLDOWN_DAYS > 0 then
        -- everything is on cooldown: ignore the cooldown but still avoid items that are running right now
        for _, p in ipairs(pool) do
            local running = false
            for _, a in ipairs(active) do if a.entry == p.entry then running = true end end
            if not running then cand[#cand + 1] = p; total = total + p.weight end
        end
    end
    if #cand == 0 then log("rotation: pool is empty (or every item is already running)"); return 0 end

    local posted = {}
    for _ = 1, math.min(n, #cand) do
        local roll, pick = math.random() * total, nil
        for i, p in ipairs(cand) do
            roll = roll - p.weight
            if roll <= 0 or i == #cand then pick = i; break end
        end
        local p = table.remove(cand, pick)
        total = total - p.weight
        local dur = CONFIG.DURATIONS_HOURS[math.random(1, #CONFIG.DURATIONS_HOURS)] * 3600
        local t0 = now()
        cexec(string.format("INSERT INTO custom_blackmarket_auction (item_entry, quantity, tier, start_bid, current_bid, bidder_guid, bidder_name, bid_count, start_time, end_time, status) VALUES (%d, 1, '%s', %s, 0, 0, '', 0, %d, %d, 0)",
            p.entry, (p.tier:gsub("[^A-Za-z]", "")):sub(1, 1), int(p.min_bid * G), t0, t0 + dur))
        posted[#posted + 1] = p.entry
        log(string.format("posted %d (tier %s) min bid %s, runs %dh", p.entry, p.tier, fmt_money(p.min_bid * G), dur / 3600))
    end
    set_state("last_rotation", now())
    if CONFIG.ANNOUNCE_ROTATION and #posted > 0 then
        local links = {}
        for _, e in ipairs(posted) do links[#links + 1] = item_link(e) end
        SendWorldMessage("|cffffd700[Black Market]|r New treasures have arrived: " .. table.concat(links, ", ") .. " - speak to the Black Market Auctioneer!")
    end
    return #posted
end

local function tick()
    if not READY then return end
    local ok, err = pcall(function()
        settle_finished()
        local last = get_state("last_rotation")
        if last == 0 or now() - last >= CONFIG.ROTATION_HOURS * 3600 then rotate(false) end
    end)
    if not ok then log("tick error: " .. tostring(err)) end
end

-- ---------------------------------------------------------------- bidding
local function parse_gold(code)
    if not code then return nil end
    local s = tostring(code):lower():gsub("[%s,']", ""):gsub("g$", "")
    local mult = 1
    if s:sub(-1) == "k" then mult = 1000; s = s:sub(1, -2) end
    if not s:match("^%d+$") or #s > 9 then return nil end
    return tonumber(s) * mult
end

local function place_bid(player, id, code)
    if CONFIG.MIN_BIDDER_LEVEL > 1 and player:GetLevel() < CONFIG.MIN_BIDDER_LEVEL then
        return false, "You must be level " .. CONFIG.MIN_BIDDER_LEVEL .. " to bid."
    end
    if not CONFIG.ALLOW_BOTS then
        local okb, isbot = pcall(function() return player:IsBot() end)
        if okb and isbot then return false, "Bots cannot bid here." end
    end
    local gold = parse_gold(code)
    if not gold then return false, "Please type a whole number of gold, e.g. 15000 (or 15k)." end
    if gold > CONFIG.MAX_BID_GOLD then return false, "Maximum bid is " .. CONFIG.MAX_BID_GOLD .. "g." end
    local bid = gold * G

    local a = load_one(id)
    if not a or a.end_time <= now() then return false, "That auction has ended." end
    local minbid = min_next_bid(a)
    if bid < minbid then return false, "Your bid is too low. Minimum bid: " .. fmt_money(minbid) .. "." end

    local guid = player:GetGUIDLow()
    local name = player:GetName()
    local same = (a.bidder == guid and a.bids > 0)
    local cost = same and (bid - a.cur_bid) or bid          -- raising your own bid only costs the difference
    if player:GetCoinage() < cost then return false, "You need " .. fmt_money(cost) .. " but only have " .. fmt_money(player:GetCoinage()) .. "." end

    local end_time = a.end_time
    if CONFIG.ANTI_SNIPE_SECONDS > 0 and end_time - now() <= CONFIG.ANTI_SNIPE_SECONDS then
        end_time = end_time + CONFIG.ANTI_SNIPE_EXTEND
    end
    -- 1. persist the new top bid, 2. verify, 3. take the gold, 4. refund the old bidder
    cexec(string.format("UPDATE custom_blackmarket_auction SET current_bid=%s, bidder_guid=%d, bidder_name='%s', bid_count=bid_count+1, end_time=%d WHERE id=%d AND status=0 AND current_bid=%s",
        int(bid), guid, (name:gsub("[^%w]", "")), end_time, a.id, int(a.cur_bid)))
    local chk = load_one(a.id)
    if not chk or chk.bidder ~= guid or chk.cur_bid ~= bid then return false, "Someone else changed the auction at the same moment - please try again." end
    player:ModifyMoney(-math.floor(cost))
    cexec(string.format("INSERT INTO custom_blackmarket_bid_log (auction_id, guid, name, amount, bid_time) VALUES (%d, %d, '%s', %s, %d)",
        a.id, guid, (name:gsub("[^%w]", "")), int(bid), now()))
    if a.bids > 0 and a.bidder ~= guid and a.cur_bid > 0 then
        mail(a.bidder, "Black Market: you were outbid",
            "Someone placed a higher bid on " .. item_info(a.entry) .. ". Your bid of " .. fmt_money(a.cur_bid) .. " is returned to you.",
            a.cur_bid)
        notify_online(a.bidder_name, a.bidder, "|cffffd700Black Market:|r you were outbid on " .. colored_name(a.entry) .. ". Your gold is on its way by mail.")
    end
    return true, "You are now the highest bidder on " .. item_link(a.entry) .. " with " .. fmt_money(bid) .. "."
end

-- ---------------------------------------------------------------- gossip UI
local function say(player, text) player:SendBroadcastMessage(text) end

local function show_main(player, creature)
    player:GossipClearMenu()
    local list = load_active()
    local t = now()
    local guid = player:GetGUIDLow()
    if #list == 0 then
        player:GossipMenuAddItem(0, "No treasures are on offer right now. Come back later.", MENU_MAIN, INT_REFRESH)
    end
    for _, a in ipairs(list) do
        local price = (a.bids > 0) and ("bid " .. fmt_money(a.cur_bid)) or ("min " .. fmt_money(a.start_bid))
        local mark = (a.bids > 0 and a.bidder == guid) and "|cff00ff00(you lead)|r " or ""
        player:GossipMenuAddItem(1, mark .. colored_name(a.entry) .. " - " .. price .. " - " .. fmt_time(a.end_time - t),
            MENU_MAIN, INT_VIEW + a.id)
    end
    player:GossipMenuAddItem(0, "Refresh", MENU_MAIN, INT_REFRESH)
    player:GossipMenuAddItem(6, "My bids", MENU_MAIN, INT_MYBIDS)
    player:GossipMenuAddItem(7, "How does this work?", MENU_MAIN, INT_HELP)
    player:GossipSendMenu(CONFIG.NPC_TEXT_ID, creature)
end

local function show_auction(player, creature, id)
    local a = load_one(id)
    if not a or a.end_time <= now() then
        say(player, TAG .. "That auction has ended.")
        return show_main(player, creature)
    end
    say(player, string.format("|cffffd700Black Market:|r %s  -  %s  -  %s left  -  %d bid(s)",
        item_link(a.entry), (a.bids > 0) and ("current bid " .. fmt_money(a.cur_bid) .. " by " .. a.bidder_name) or ("no bids, minimum " .. fmt_money(a.start_bid)),
        fmt_time(a.end_time - now()), a.bids))
    say(player, "Minimum next bid: " .. fmt_money(min_next_bid(a)))
    player:GossipClearMenu()
    player:GossipMenuAddItem(6, "Place a bid (min " .. fmt_money(min_next_bid(a)) .. ")", MENU_VIEW, INT_BID + a.id, true,
        "Enter your bid in gold (e.g. 15000 or 15k).\nMinimum: " .. fmt_money(min_next_bid(a)))
    player:GossipMenuAddItem(0, "Refresh this item", MENU_VIEW, INT_VIEW + a.id)
    player:GossipMenuAddItem(0, "Back to the list", MENU_MAIN, INT_REFRESH)
    player:GossipSendMenu(CONFIG.NPC_TEXT_ID, creature)
end

local function on_hello(event, player, creature)
    if not CONFIG.ALLOW_BOTS then
        -- playerbots "rpg" idly near gossip NPCs; don't spend DB queries building menus for them
        local okb, isbot = pcall(function() return player:IsBot() end)
        if okb and isbot then return end
    end
    if not READY then
        say(player, TAG .. "The Black Market is closed (server script not ready).")
        return
    end
    show_main(player, creature)
end

local function on_select(event, player, creature, sender, intid, code, menu_id)
    if not READY then player:GossipComplete(); return end
    if intid == INT_REFRESH then return show_main(player, creature) end
    if intid == INT_CLOSE then player:GossipComplete(); return end
    if intid == INT_HELP then
        say(player, "|cffffd700Black Market:|r A few rare treasures are offered at a time. Pick one and type a bid in gold.")
        say(player, "Your gold is held while you lead. If you are outbid it is mailed back; when the timer ends the top bidder gets the item by mail.")
        say(player, string.format("Each new bid must beat the last by at least %d%% or %dg. New items arrive every %dh.", CONFIG.MIN_INCREMENT_PERCENT, CONFIG.MIN_INCREMENT_GOLD, CONFIG.ROTATION_HOURS))
        return show_main(player, creature)
    end
    if intid == INT_MYBIDS then
        local guid, any = player:GetGUIDLow(), false
        for _, a in ipairs(load_active()) do
            if a.bids > 0 and a.bidder == guid then
                any = true
                say(player, string.format("You lead on %s with %s (%s left)", item_link(a.entry), fmt_money(a.cur_bid), fmt_time(a.end_time - now())))
            end
        end
        if not any then say(player, TAG .. "You are not leading on any auction right now.") end
        return show_main(player, creature)
    end
    if intid >= INT_BID and intid < INT_BID + 1000000 then
        local ok, msg = place_bid(player, intid - INT_BID, code)
        say(player, (ok and "|cff00ff00" or "|cffff4040") .. TAG .. "|r" .. msg)
        return show_auction(player, creature, intid - INT_BID)
    end
    if intid >= INT_VIEW and intid < INT_VIEW + 1000000 then
        return show_auction(player, creature, intid - INT_VIEW)
    end
    player:GossipComplete()
end

-- ---------------------------------------------------------------- GM commands:  .bm status | list | rotate | settle
local function on_command(event, player, command)
    local cmd = tostring(command or ""):lower():gsub("^%.", "")
    local sub = cmd:match("^bm%s*(%S*)")
    if not sub then return true end
    if player and player:GetGMRank() < 2 then return true end
    local function out(s) if player then player:SendBroadcastMessage(s) else PrintInfo(s) end end
    if not READY then out(TAG .. "not ready (tables missing?)"); return false end
    if sub == "rotate" then
        out(TAG .. "posted " .. rotate(true) .. " auction(s)")
    elseif sub == "settle" then
        out(TAG .. "settled " .. settle_finished() .. " auction(s)")
    elseif sub == "list" or sub == "status" or sub == "" then
        local list = load_active()
        out(string.format("%sactive auctions: %d (next rotation in %s)", TAG, #list,
            fmt_time(get_state("last_rotation") + CONFIG.ROTATION_HOURS * 3600 - now())))
        for _, a in ipairs(list) do
            out(string.format("  #%d %s tier %s, %s%s, ends in %s", a.id, item_info(a.entry), a.tier,
                (a.bids > 0) and ("bid " .. fmt_money(a.cur_bid) .. " by " .. a.bidder_name) or ("min " .. fmt_money(a.start_bid)),
                "", fmt_time(a.end_time - now())))
        end
    else
        out(TAG .. "usage: .bm status | rotate | settle")
    end
    return false
end

-- ---------------------------------------------------------------- init
local function init()
    READY = check_tables()
    if not READY then return end
    math.randomseed(os.time() % 2147483647)
    RegisterCreatureGossipEvent(CONFIG.NPC_ENTRY, 1, on_hello)
    RegisterCreatureGossipEvent(CONFIG.NPC_ENTRY, 2, on_select)
    RegisterPlayerEvent(42, on_command)         -- PLAYER_EVENT_ON_COMMAND
    CreateLuaEvent(tick, CONFIG.TICK_SECONDS * 1000, 0)
    CreateLuaEvent(tick, 5000, 1)               -- first run shortly after startup
    log("loaded: " .. CONFIG.ITEMS_PER_ROTATION .. " items per " .. CONFIG.ROTATION_HOURS .. "h, NPC entry " .. CONFIG.NPC_ENTRY)
end

-- Test hook: the offline test-suite sets BLACKMARKET_TEST before dofile() to reach internals.
if BLACKMARKET_TEST then
    BLACKMARKET_TEST.api = { CONFIG = CONFIG, tick = tick, rotate = rotate, settle = settle_finished, place_bid = place_bid,
        on_hello = on_hello, on_select = on_select, load_active = load_active, init = init, fmt_money = fmt_money,
        parse_gold = parse_gold, INT_VIEW = INT_VIEW, INT_BID = INT_BID, on_command = on_command }
end
init()
