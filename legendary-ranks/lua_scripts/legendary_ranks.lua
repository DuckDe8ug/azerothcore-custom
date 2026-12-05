--[[
  Legendary Ascension - Legion-artifact-style rank upgrades for legendary weapons
  AzerothCore 3.3.5a + ALE (mod-ale, Eluna API) + optional mod-individual-progression (IP)
  -----------------------------------------------------------------------------------------------------------------
  * Every laddered legendary has one item_template entry per rank (sql/world/30_legendary_rank_items.sql). Ranking up
    SWAPS the item for the next entry: same model and name, better stats. world.custom_legendary_ranks tells this script
    which entry is which rank and what each rank needs (sql/world/31_legendary_rank_table.sql).
  * Ranks unlock with progression. GATING = "auto" uses IP when it is installed: IP stores a character's progression as
    hidden rewarded quests 66001..66018 (quest 66000+N rewarded = state N reached), exactly what IP's own
    GetPlayerProgressionFromQuests() reads, so we read the same thing with player:GetQuestRewardStatus(). Without IP
    (or GATING = "level") each rank needs its fallback_level instead.
  * The swap is crash-safe: nothing is written to the character's inventory/money rows until the final
    player:SaveToDB(), which AzerothCore commits as ONE transaction. A crash before that = old weapon + gold still
    there; after it = new weapon, cost paid. No dupes, no losses. Every attempt is logged in
    characters.custom_legendary_rank_log.
  * Permanent enchant and gems are carried over (gems only into sockets the new rank also has; the socket bonus is
    kept when the socket layout is identical). Temporary enchants (poisons, oils, stones) are not carried over.
  * Bots (mod-playerbots) never open gossip menus, so they will not use this; bot characters are refused anyway.

  GM commands (GM rank >= GM_RANK):  .lr status [name] | .lr list | .lr setrank <ladder> <rank> [name] | .lr reload
  Lua 5.1-5.4/LuaJIT compatible. Edit CONFIG, then `.reload ale` or restart the worldserver.
]]

local CONFIG = {
    NPC_ENTRY        = 900002,     -- creature_template.entry (sql/world/32_legendary_rank_npc.sql)
    NPC_TEXT_ID      = 900002,     -- npc_text greeting
    NPC_TEXT_HELP    = 900003,     -- npc_text "how does this work"

    GATING           = "auto",     -- "auto" (IP if installed, else level) | "ip" | "level"
    IP_QUEST_BASE    = 66000,      -- IP's hidden progression quests are 66000 + state
    IP_MAX_STATE     = 18,
    LEVEL_ALSO_IN_IP = true,       -- in IP mode still require the rank's req_level (recommended)

    COST_MULT        = 1.0,        -- global multiplier on gold and material costs (0 = free upgrades)
    KEEP_ENCHANTS    = true,       -- copy permanent enchant (slot 0)
    KEEP_GEMS        = true,       -- copy gems (slots 2-4) and socket bonus (slot 5)
    ALLOW_BOTS       = false,
    GM_RANK          = 2,          -- account level needed for .lr commands
    ANNOUNCE         = true,       -- server message when someone reaches a ladder's final rank
    DEBUG            = false,
}

----------------------------------------------------------------------------------------------------------------------
local TAG = "[Legendary] "
local G = 10000
local BAG0 = 255
local SLOT_PERM, SLOT_TEMP, SLOT_SOCK1, SLOT_SOCK3, SLOT_BONUS = 0, 1, 2, 4, 5
local S_MAIN, S_VIEW, S_DO, S_HELP, S_PROG, S_CLOSE = 0, 1, 2, 3, 4, 9

local IP_STATE_NAMES = {
    [0] = "Vanilla (start)", [1] = "Molten Core", [2] = "Onyxia", [3] = "Blackwing Lair", [4] = "Pre-Ahn'Qiraj",
    [5] = "Ahn'Qiraj war", [6] = "Ahn'Qiraj", [7] = "Naxxramas (40)", [8] = "The Dark Portal is open",
    [9] = "Karazhan cleared", [10] = "Tempest Keep cleared", [11] = "Zul'Aman", [12] = "Black Temple cleared",
    [13] = "Sunwell Plateau cleared", [14] = "Naxxramas cleared", [15] = "Ulduar cleared",
    [16] = "Trial of the Crusader cleared", [17] = "Icecrown Citadel cleared", [18] = "Ruby Sanctum cleared",
}

local function log(m) PrintInfo(TAG .. m) end
local function dbg(m) if CONFIG.DEBUG then PrintInfo(TAG .. "(debug) " .. m) end end
local function int(n) return string.format("%d", math.floor(n + 0.5)) end
local function green(s) return "|cff1eff00" .. s .. "|r" end
local function red(s) return "|cffff2020" .. s .. "|r" end
local function orange(s) return "|cffff8000" .. s .. "|r" end
local function esc(s) return (tostring(s):gsub("\\", "\\\\"):gsub("'", "\\'")) end

-- ------------------------------------------------------------------ rank data
local LADDERS = {}     -- ladder -> { key, name, max, ranks = {[r] = row}, base }
local BY_ENTRY = {}    -- item entry -> row
local ENTRIES = {}     -- list of every laddered entry (scan order)
local READY, MODE = false, "level"

local function load_ranks()
    LADDERS, BY_ENTRY, ENTRIES = {}, {}, {}
    local ok, q = pcall(WorldDBQuery, "SELECT ladder, ladder_name, rank_no, max_rank, item_entry, base_entry, item_level, req_level, req_ip_state, fallback_level, cost_gold, mat1_entry, mat1_count, mat2_entry, mat2_count, mat3_entry, mat3_count, mat4_entry, mat4_count, sockets, socket_sig, dps, label FROM custom_legendary_ranks WHERE enabled = 1 ORDER BY ladder, rank_no")
    if not ok or not q then
        log("ERROR: world.custom_legendary_ranks missing or empty - import sql/world/31_legendary_rank_table.sql. Disabled.")
        return false
    end
    repeat
        local r = { ladder = q:GetString(0), name = q:GetString(1), rank = q:GetUInt32(2), max = q:GetUInt32(3),
            entry = q:GetUInt32(4), base = q:GetUInt32(5), ilvl = q:GetUInt32(6), req_level = q:GetUInt32(7),
            state = q:GetUInt32(8), fb_level = q:GetUInt32(9), gold = q:GetUInt32(10), mats = {},
            sockets = q:GetUInt32(19), sig = q:GetString(20), dps = tonumber(q:GetString(21)) or 0, label = q:GetString(22) }
        for i = 0, 3 do
            local e, c = q:GetUInt32(11 + i * 2), q:GetUInt32(12 + i * 2)
            if e > 0 and c > 0 then r.mats[#r.mats + 1] = { entry = e, count = c } end
        end
        local L = LADDERS[r.ladder]
        if not L then L = { key = r.ladder, name = r.name, max = r.max, ranks = {}, base = r.base }; LADDERS[r.ladder] = L end
        L.ranks[r.rank] = r
        BY_ENTRY[r.entry] = r
        ENTRIES[#ENTRIES + 1] = r.entry
    until not q:NextRow()

    -- sanity: every rank item must exist in item_template (i.e. 30_*.sql imported AND worldserver restarted)
    local n = 0
    for key, L in pairs(LADDERS) do
        for rk = 0, L.max do
            local r = L.ranks[rk]
            local t = r and GetItemTemplate(r.entry)
            if not t then
                log("ERROR: ladder " .. key .. " rank " .. rk .. " item " .. (r and r.entry or "?") .. " has no item_template - ladder disabled (import 30_legendary_rank_items.sql and restart).")
                L.disabled = true
                break
            end
        end
        -- coexistence with other packages that buff the BASE item (e.g. wow-ashbringer 11_ashbringer_stats.sql):
        -- ranks that are not better than the live base item are skipped, so ranking up is never a downgrade.
        if not L.disabled then
            local bt = GetItemTemplate(L.base)
            local live = bt and bt:GetItemLevel() or 0
            for rk = 1, L.max do
                if L.ranks[rk].ilvl <= live then L.ranks[rk].skip = true end
            end
            if L.ranks[1].skip then
                log("note: base item " .. L.base .. " (" .. key .. ") is ilvl " .. live .. " on this server (modified by another package?) - ranks at or below that are skipped.")
            end
            n = n + 1
        end
    end
    log("loaded " .. n .. " ladders, " .. #ENTRIES .. " items")
    return true
end

local function detect_mode()
    if CONFIG.GATING == "ip" or CONFIG.GATING == "level" then return CONFIG.GATING end
    local ok, q = pcall(WorldDBQuery, "SELECT COUNT(*) FROM quest_template WHERE ID BETWEEN " .. (CONFIG.IP_QUEST_BASE + 1) .. " AND " .. (CONFIG.IP_QUEST_BASE + CONFIG.IP_MAX_STATE))
    if ok and q and q:GetUInt32(0) > 0 then return "ip" end
    return "level"
end

-- ------------------------------------------------------------------ helpers
local function ip_state(player)
    local st = 0
    for i = 1, CONFIG.IP_MAX_STATE do
        if player:GetQuestRewardStatus(CONFIG.IP_QUEST_BASE + i) then st = i end
    end
    return st
end

local function money_str(copper)
    local g = math.floor(copper / G)
    return g .. "g"
end

local function item_name(entry)
    local t = GetItemTemplate(entry)
    return t and t:GetName() or ("item " .. entry)
end

local function next_rank(L, cur)
    for rk = cur + 1, L.max do
        local r = L.ranks[rk]
        if r and not r.skip then return r end
    end
    return nil
end

local function cost_of(r)
    local gold = math.floor(r.gold * CONFIG.COST_MULT + 0.5)
    local mats = {}
    for _, m in ipairs(r.mats) do
        local c = math.ceil(m.count * CONFIG.COST_MULT)
        if c > 0 then mats[#mats + 1] = { entry = m.entry, count = c } end
    end
    return gold, mats
end

-- where is the item? returns "equipped", "bags", "bank" (not allowed) or nil
local function location(item)
    local bag, slot = item:GetBagSlot(), item:GetSlot()
    if bag == BAG0 then
        if slot <= 18 then return "equipped" end
        if slot >= 23 and slot <= 38 then return "bags" end
        return "bank"
    end
    if bag >= 19 and bag <= 22 then return "bags" end
    return "bank"
end

-- all laddered items the player carries (equipped or in bags; bank items are listed as such)
local function held_items(player)
    local list = {}
    for _, entry in ipairs(ENTRIES) do
        local r = BY_ENTRY[entry]
        if not LADDERS[r.ladder].disabled then
            local it = player:GetItemByEntry(entry)
            if it then list[#list + 1] = { item = it, row = r, where = location(it) } end
        end
    end
    return list
end

-- requirement check. returns ok, lines (for the menu)
local function check_reqs(player, r)
    local lines, ok = {}, true
    local mark = function(cond, txt) lines[#lines + 1] = (cond and green("[ok] ") or red("[x] ")) .. txt; if not cond then ok = false end end
    if MODE == "ip" then
        if CONFIG.LEVEL_ALSO_IN_IP and r.req_level > 0 then mark(player:GetLevel() >= r.req_level, "Level " .. r.req_level) end
        if r.state > 0 then
            local st = ip_state(player)
            mark(st >= r.state, r.label .. " (progression " .. r.state .. ", you: " .. st .. ")")
        end
    else
        local lvl = math.max(r.fb_level, 0)
        if lvl > 0 then mark(player:GetLevel() >= lvl, "Level " .. lvl) end
    end
    local gold, mats = cost_of(r)
    if gold > 0 then mark(player:GetCoinage() >= gold * G, gold .. " gold") end
    for _, m in ipairs(mats) do
        local have = player:GetItemCount(m.entry, false)
        mark(have >= m.count, m.count .. "x " .. item_name(m.entry) .. " (you have " .. have .. ")")
    end
    return ok, lines
end

-- ------------------------------------------------------------------ logging (characters DB, synchronous)
local function log_row(player, L, from_r, to_r, old_entry, new_entry, status, gold, mats, note)
    local mt = {}
    for _, m in ipairs(mats or {}) do mt[#mt + 1] = m.entry .. "x" .. m.count end
    CharDBQuery(string.format(
        "INSERT INTO custom_legendary_rank_log (guid, name, ladder, from_rank, to_rank, old_entry, new_entry, status, cost_gold, materials, note, ts) VALUES (%d, '%s', '%s', %d, %d, %d, %d, %d, %d, '%s', '%s', %d)",
        player:GetGUIDLow(), esc(player:GetName()), esc(L.key), from_r, to_r, old_entry, new_entry, status, gold or 0,
        esc(table.concat(mt, ";")), esc(note or ""), os.time()))
end

-- ------------------------------------------------------------------ the swap
-- Replaces `item` (entry old) with a fresh item `new_entry`, carrying enchant/gems. Does NOT charge and does NOT save.
-- returns new_item or nil, message
local function swap_item(player, item, new_row)
    local old_entry = item:GetEntry()
    local old_row = BY_ENTRY[old_entry]
    local where = location(item)
    if where == "bank" then return nil, "Take it out of your bank first." end
    if item:IsInTrade() then return nil, "It is in a trade window." end
    local was_equipped = (where == "equipped")
    local slot = item:GetSlot()
    local ench = {}
    for s = SLOT_PERM, SLOT_BONUS do ench[s] = item:GetEnchantmentId(s) or 0 end
    local before = player:GetItemCount(old_entry, true)

    local new = player:AddItem(new_row.entry, 1)
    if not new then return nil, "You need one free bag slot." end

    if CONFIG.KEEP_ENCHANTS and ench[SLOT_PERM] > 0 then new:SetEnchantment(ench[SLOT_PERM], SLOT_PERM) end
    if CONFIG.KEEP_GEMS then
        for s = SLOT_SOCK1, SLOT_SOCK3 do
            if ench[s] > 0 and (s - SLOT_SOCK1 + 1) <= new_row.sockets then new:SetEnchantment(ench[s], s) end
        end
        if ench[SLOT_BONUS] > 0 and old_row and old_row.sig ~= "" and old_row.sig == new_row.sig then
            new:SetEnchantment(ench[SLOT_BONUS], SLOT_BONUS)
        end
    end
    new:SetBinding(true)

    player:RemoveItem(item, 1)
    if player:GetItemCount(old_entry, true) ~= before - 1 then
        -- could not remove the old weapon: undo, nothing was charged or saved
        player:RemoveItem(new, 1)
        return nil, "Could not take the old weapon (is it locked?). Nothing was changed."
    end
    if was_equipped then
        local eq = player:EquipItem(new, slot)
        if not eq then player:SendBroadcastMessage(TAG .. "Could not re-equip it automatically - it is in your bags.") else new = eq end
    end
    return new
end

local function gems_lost(item, new_row)
    if not CONFIG.KEEP_GEMS then return false end
    for s = SLOT_SOCK1, SLOT_SOCK3 do
        if (item:GetEnchantmentId(s) or 0) > 0 and (s - SLOT_SOCK1 + 1) > new_row.sockets then return true end
    end
    return false
end

local function is_bot(player)
    local ok, b = pcall(function() return player:IsBot() end)
    return ok and b
end

-- player-initiated upgrade of the held item with entry `entry`. returns ok, message
local function do_upgrade(player, entry)
    if not READY then return false, "The forge is cold (script not ready)." end
    if is_bot(player) and not CONFIG.ALLOW_BOTS then return false, "Bots cannot ascend weapons." end
    local cur = BY_ENTRY[entry]
    if not cur then return false, "That is not a legendary I know." end
    local L = LADDERS[cur.ladder]
    if L.disabled then return false, "This weapon is disabled on this server." end
    local item = player:GetItemByEntry(entry)
    if not item then return false, "You no longer carry it." end
    local nxt = next_rank(L, cur.rank)
    if not nxt then return false, "It has reached its final rank." end
    if player:GetItemCount(nxt.entry, true) > 0 then return false, "You already own the next rank of this weapon." end
    local ok = check_reqs(player, nxt)
    if not ok then return false, "You do not meet the requirements yet." end
    local gold, mats = cost_of(nxt)

    local new, msg = swap_item(player, item, nxt)
    if not new then
        log_row(player, L, cur.rank, nxt.rank, entry, nxt.entry, 2, 0, nil, msg)
        return false, msg
    end
    if gold > 0 then player:ModifyMoney(-gold * G) end
    for _, m in ipairs(mats) do player:RemoveItem(m.entry, m.count) end
    player:SaveToDB()   -- single transaction: new item + old item deletion + money + materials
    log_row(player, L, cur.rank, nxt.rank, entry, nxt.entry, 1, gold, mats, "")
    if CONFIG.ANNOUNCE and nxt.rank == L.max then
        SendWorldMessage(TAG .. player:GetName() .. " has ascended " .. L.name .. " to its final rank!")
    end
    return true, L.name .. " is now Rank " .. nxt.rank .. " (item level " .. nxt.ilvl .. ")."
end

-- ------------------------------------------------------------------ gossip
local function show_main(player, creature)
    player:GossipClearMenu()
    local held = held_items(player)
    if #held == 0 then
        player:GossipMenuAddItem(0, "You carry no legendary weapon I can work with.", S_HELP, 0)
    end
    for _, h in ipairs(held) do
        local L = LADDERS[h.row.ladder]
        local txt = h.row.name .. "  -  Rank " .. h.row.rank .. "/" .. L.max .. " (ilvl " .. h.row.ilvl .. ")"
        if h.where == "bank" then txt = txt .. red("  [in bank]")
        elseif not next_rank(L, h.row.rank) then txt = txt .. orange("  [final rank]") end
        player:GossipMenuAddItem(3, txt, S_VIEW, h.row.entry)
    end
    player:GossipMenuAddItem(0, "How does ascension work?", S_HELP, 0)
    player:GossipMenuAddItem(0, "Where am I in my journey?", S_PROG, 0)
    player:GossipMenuAddItem(0, "Goodbye.", S_CLOSE, 0)
    player:GossipSendMenu(CONFIG.NPC_TEXT_ID, creature)
end

local function show_item(player, creature, entry)
    local cur = BY_ENTRY[entry]
    local item = cur and player:GetItemByEntry(entry)
    if not item then return show_main(player, creature) end
    local L = LADDERS[cur.ladder]
    player:GossipClearMenu()
    player:GossipMenuAddItem(0, L.name .. ": Rank " .. cur.rank .. " of " .. L.max .. ", item level " .. cur.ilvl, S_VIEW, entry)
    local nxt = next_rank(L, cur.rank)
    if not nxt then
        player:GossipMenuAddItem(0, orange("This weapon has reached its final rank."), S_VIEW, entry)
    elseif location(item) == "bank" then
        player:GossipMenuAddItem(0, red("Take it out of your bank first."), S_VIEW, entry)
    else
        player:GossipMenuAddItem(0, "Next: Rank " .. nxt.rank .. " - item level " .. nxt.ilvl .. (nxt.dps > 0 and (", " .. nxt.dps .. " DPS") or ""), S_VIEW, entry)
        local ok, lines = check_reqs(player, nxt)
        for _, l in ipairs(lines) do player:GossipMenuAddItem(0, l, S_VIEW, entry) end
        if ok then
            local gold = cost_of(nxt)
            local warn = ""
            if (item:GetEnchantmentId(SLOT_TEMP) or 0) > 0 then warn = warn .. "\nThe temporary enchant (poison/oil/stone) will be lost." end
            if gems_lost(item, nxt) then warn = warn .. "\nSome gems will be lost (the new rank has fewer sockets)." end
            player:GossipMenuAddItem(9, green("Ascend to Rank " .. nxt.rank), S_DO, entry, false,
                "Ascend " .. L.name .. " to Rank " .. nxt.rank .. "?\nEnchant and gems are kept." .. warn, gold * G)
        end
    end
    player:GossipMenuAddItem(0, "Back", S_MAIN, 0)
    player:GossipSendMenu(CONFIG.NPC_TEXT_ID, creature)
end

local function show_progress(player, creature)
    player:GossipClearMenu()
    if MODE == "ip" then
        local st = ip_state(player)
        player:GossipMenuAddItem(0, "Your progression: " .. st .. " - " .. (IP_STATE_NAMES[st] or "?"), S_PROG, 0)
    else
        player:GossipMenuAddItem(0, "Ranks unlock by level on this server (you are level " .. player:GetLevel() .. ").", S_PROG, 0)
    end
    player:GossipMenuAddItem(0, "Back", S_MAIN, 0)
    player:GossipSendMenu(CONFIG.NPC_TEXT_ID, creature)
end

local function on_hello(event, player, creature)
    if not READY then player:SendBroadcastMessage(TAG .. "not ready."); return end
    if is_bot(player) and not CONFIG.ALLOW_BOTS then return end
    show_main(player, creature)
end

local function on_select(event, player, creature, sender, intid, code)
    if sender == S_MAIN then return show_main(player, creature) end
    if sender == S_VIEW then return show_item(player, creature, intid) end
    if sender == S_PROG then return show_progress(player, creature) end
    if sender == S_HELP then
        player:GossipClearMenu()
        player:GossipMenuAddItem(0, "Back", S_MAIN, 0)
        player:GossipSendMenu(CONFIG.NPC_TEXT_HELP, creature)
        return
    end
    if sender == S_DO then
        local ok, msg = do_upgrade(player, intid)
        player:SendBroadcastMessage(TAG .. msg)
        if ok then
            local new_row = next_rank(LADDERS[BY_ENTRY[intid].ladder], BY_ENTRY[intid].rank)
            return show_item(player, creature, new_row.entry)
        end
        return show_item(player, creature, intid)
    end
    player:GossipComplete()
end

-- ------------------------------------------------------------------ GM commands
local function find_target(gm, name)
    if name and name ~= "" then
        local p = GetPlayerByName(name:sub(1, 1):upper() .. name:sub(2):lower())
        return p
    end
    if gm then
        local ok, sel = pcall(function() return gm:GetSelection() end)
        if ok and sel then
            local ok2, p = pcall(function() return sel:ToPlayer() end)
            if ok2 and p then return p end
        end
    end
    return gm
end

-- GM: put a ladder item at rank `rk` (any direction, free). Swaps the held one or creates it.
local function gm_setrank(target, key, rk)
    local L = LADDERS[key]
    if not L then return false, "unknown ladder '" .. key .. "' (see .lr list)" end
    local row = L.ranks[rk]
    if not row then return false, "rank must be 0.." .. L.max end
    if target:GetItemCount(row.entry, true) > 0 then return false, "already owns that rank" end
    local held
    for r = 0, L.max do
        local it = target:GetItemByEntry(L.ranks[r].entry)
        if it then held = { item = it, row = L.ranks[r] }; break end
    end
    if held then
        local new, msg = swap_item(target, held.item, row)
        if not new then return false, msg end
        target:SaveToDB()
        log_row(target, L, held.row.rank, rk, held.row.entry, row.entry, 3, 0, nil, "GM setrank")
        return true, "swapped " .. L.name .. " rank " .. held.row.rank .. " -> " .. rk
    end
    local it = target:AddItem(row.entry, 1)
    if not it then return false, "no bag space" end
    target:SaveToDB()
    log_row(target, L, 0, rk, 0, row.entry, 3, 0, nil, "GM setrank (new item)")
    return true, "gave " .. L.name .. " rank " .. rk
end

local function on_command(event, player, command)
    local cmd = tostring(command or ""):gsub("^%.", "")
    local args = {}
    for w in cmd:gmatch("%S+") do args[#args + 1] = w end
    if not args[1] or args[1]:lower() ~= "lr" then return true end
    if player and player:GetGMRank() < CONFIG.GM_RANK then return true end
    local out = function(s) if player then player:SendBroadcastMessage(s) else PrintInfo(s) end end
    local sub = (args[2] or "status"):lower()
    if sub == "reload" then
        MODE = detect_mode(); READY = load_ranks()
        out(TAG .. "reloaded, gating mode: " .. MODE)
        return false
    end
    if not READY then out(TAG .. "not ready (tables missing?)"); return false end
    if sub == "list" then
        local keys = {}
        for k in pairs(LADDERS) do keys[#keys + 1] = k end
        table.sort(keys)
        out(TAG .. #keys .. " ladders, gating mode " .. MODE)
        for _, k in ipairs(keys) do
            local L = LADDERS[k]
            out(string.format("  %s: %s, base %d, ranks 0-%d (%d..%d)%s", k, L.name, L.base, L.max, L.ranks[1].entry, L.ranks[L.max].entry, L.disabled and " DISABLED" or ""))
        end
    elseif sub == "status" then
        local t = find_target(player, args[3])
        if not t then out(TAG .. "player not found/online"); return false end
        out(TAG .. t:GetName() .. ": level " .. t:GetLevel() .. ", gating " .. MODE .. (MODE == "ip" and (", IP state " .. ip_state(t)) or ""))
        local held = held_items(t)
        if #held == 0 then out("  no laddered legendaries") end
        for _, h in ipairs(held) do
            out(string.format("  %s rank %d/%d (item %d, %s)", h.row.ladder, h.row.rank, LADDERS[h.row.ladder].max, h.row.entry, h.where))
        end
    elseif sub == "setrank" then
        local key, rk = args[3], tonumber(args[4] or "")
        if not key or not rk then out(TAG .. "usage: .lr setrank <ladder> <rank> [player]"); return false end
        local t = find_target(player, args[5])
        if not t then out(TAG .. "player not found/online"); return false end
        local ok, msg = gm_setrank(t, key:lower(), math.floor(rk))
        out(TAG .. (ok and "" or "failed: ") .. msg)
    else
        out(TAG .. "usage: .lr status [player] | list | setrank <ladder> <rank> [player] | reload")
    end
    return false
end

-- ------------------------------------------------------------------ init
local function check_char_table()
    local ok, q = pcall(CharDBQuery, "SELECT COUNT(*) FROM custom_legendary_rank_log")
    if not ok or not q then
        log("ERROR: characters.custom_legendary_rank_log missing - import sql/characters/30_legendary_rank_log.sql. Disabled.")
        return false
    end
    return true
end

local function init()
    MODE = detect_mode()
    READY = check_char_table() and load_ranks()
    RegisterCreatureGossipEvent(CONFIG.NPC_ENTRY, 1, on_hello)
    RegisterCreatureGossipEvent(CONFIG.NPC_ENTRY, 2, on_select)
    RegisterPlayerEvent(42, on_command)   -- PLAYER_EVENT_ON_COMMAND
    log("gating mode: " .. MODE .. (READY and "" or " (NOT READY)"))
end

if LEGENDARY_TEST then
    LEGENDARY_TEST.api = { CONFIG = CONFIG, init = init, do_upgrade = do_upgrade, on_hello = on_hello, on_select = on_select,
        on_command = on_command, ip_state = ip_state, held_items = held_items, LADDERS = function() return LADDERS end,
        BY_ENTRY = function() return BY_ENTRY end, mode = function() return MODE end, load_ranks = load_ranks,
        S_VIEW = S_VIEW, S_DO = S_DO, S_MAIN = S_MAIN }
end
init()
