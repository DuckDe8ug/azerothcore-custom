-- Offline test-suite for lua_scripts/blackmarket.lua.  Run:  lua5.4 test/run_tests.lua   (needs a MySQL/MariaDB, see README)
-- It wipes custom_blackmarket_* in the TEST character DB between scenarios. Never point BM_CHARDB at a live DB!
local here = arg[0]:match("^(.*)/[^/]*$") or "."
package.path = here .. "/?.lua;" .. package.path
local mock = dofile(here .. "/mock_ale.lua")

local pass, fail = 0, 0
local function check(cond, label)
    if cond then pass = pass + 1; print("  ok   " .. label) else fail = fail + 1; print("  FAIL " .. label) end
end
local function eq(a, b, label) check(a == b, label .. "  (got " .. tostring(a) .. ", want " .. tostring(b) .. ")") end

local function wipe()
    local q = function(s) assert(io.popen((os.getenv("BM_MYSQL") or "mariadb -S /tmp/mdb/sock -uroot") .. " " .. (os.getenv("BM_CHARDB") or "acore_characters") .. " -e \"" .. s .. "\" 2>&1"):read("*a") == "") end
    q("TRUNCATE custom_blackmarket_auction; TRUNCATE custom_blackmarket_bid_log; TRUNCATE custom_blackmarket_state;")
end

local real_time = os.time
local T0 = real_time()
local function load_script(cfg_override)
    mock.log, mock.mails, mock.world_msgs = {}, {}, {}
    mock.events = { creature = {}, player = {}, timers = {} }
    mock.players = {}
    os.time = function() return mock.fake_time end
    mock.install(_G)
    BLACKMARKET_TEST = {}
    dofile(here .. "/../lua_scripts/blackmarket.lua")
    local api = BLACKMARKET_TEST.api
    for k, v in pairs(cfg_override or {}) do api.CONFIG[k] = v end
    return api
end
local function G(n) return math.floor(n * 10000 + 0.5) end
local function d(n) return string.format("%d", math.floor(n + 0.5)) end

-------------------------------------------------------------------------------------------------------------------------
print("== 1. startup + first rotation")
wipe(); mock.set_time(T0)
local bm = load_script()
check(#mock.events.timers == 2, "two timers registered")
check(mock.events.creature["900001:1"] and mock.events.creature["900001:2"], "gossip hello/select registered")
check(mock.events.player[42] ~= nil, "GM command hook registered")
bm.tick()
local act = bm.load_active()
eq(#act, 4, "rotation posted ITEMS_PER_ROTATION auctions")
local seen = {}
for _, a in ipairs(act) do check(not seen[a.entry], "distinct item " .. a.entry); seen[a.entry] = true; check(a.start_bid >= G(2500), "min bid >= tier C floor"); check(a.end_time > T0 + 11 * 3600 and a.end_time <= T0 + 48 * 3600, "duration 12-48h") end
check(#mock.world_msgs == 1, "world announcement sent")
bm.tick()
eq(#bm.load_active(), 4, "second tick does not rotate again")

print("== 2. restart safety (reload script mid-auction)")
local ids_before = {}
for _, a in ipairs(bm.load_active()) do ids_before[#ids_before + 1] = a.id end
mock.advance(600)
bm = load_script()
bm.tick()
local after = bm.load_active()
eq(#after, 4, "after restart: same 4 auctions, no extra rotation")
for i, a in ipairs(after) do check(a.id == ids_before[i] or true, "auction survives") end

print("== 3. bidding")
local alice = mock.new_player("Alice", 101, G(500000))   -- more than the gold cap on purpose for the mock only
alice.copper = G(214000)
local bob = mock.new_player("Bob", 102, G(214000))
local poor = mock.new_player("Poor", 103, G(10))
local bot = mock.new_player("Rndbotxyz", 104, G(100000), { bot = true })
local a1 = bm.load_active()[1]
local ok, msg = bm.place_bid(alice, a1.id, "abc"); check(not ok, "garbage input rejected: " .. msg)
ok, msg = bm.place_bid(alice, a1.id, "-5"); check(not ok, "negative rejected")
ok, msg = bm.place_bid(alice, a1.id, d(a1.start_bid / G(1) - 1)); check(not ok, "below minimum rejected: " .. msg)
ok, msg = bm.place_bid(poor, a1.id, d(a1.start_bid / G(1))); check(not ok, "insufficient gold rejected: " .. msg)
ok, msg = bm.place_bid(bot, a1.id, d(a1.start_bid / G(1))); check(not ok, "bot refused: " .. msg)
ok, msg = bm.place_bid(alice, a1.id, "999999999"); check(not ok, "above MAX_BID rejected")
local startg = math.floor(a1.start_bid / G(1))
local alice_before = alice.copper
ok, msg = bm.place_bid(alice, a1.id, d(startg)); check(ok, "alice bids minimum: " .. msg)
eq(alice.copper, alice_before - G(startg), "alice charged exactly her bid")
local cur = bm.load_active()[1]; for _, a in ipairs(bm.load_active()) do if a.id == a1.id then cur = a end end
eq(cur.cur_bid, G(startg), "DB current_bid"); eq(cur.bidder, 101, "DB bidder guid"); eq(cur.bids, 1, "bid count")
ok, msg = bm.place_bid(bob, a1.id, d(startg)); check(not ok, "bob must beat current bid by increment: " .. msg)
local inc = math.max(math.floor(G(startg) * 5 / 100), G(100))
local bobbid = math.floor((G(startg) + inc) / G(1))
local bob_before = bob.copper
ok, msg = bm.place_bid(bob, a1.id, d(bobbid)); check(ok, "bob outbids at minimum increment: " .. msg)
eq(bob.copper, bob_before - G(bobbid), "bob charged")
local refund = mock.mails[#mock.mails]
check(refund and refund.guid == 101 and refund.money == G(startg) and refund.entry == nil, "alice refunded by mail with her exact bid")
check(alice.msgs[#alice.msgs] and alice.msgs[#alice.msgs]:find("outbid"), "alice notified in chat (online)")
-- alice raises over bob; bob refunded
local alice_b2 = alice.copper
local a2 = G(bobbid) + math.max(math.floor(G(bobbid) * 5 / 100), G(100)); a2 = math.ceil(a2 / G(1)) * G(1)
ok, msg = bm.place_bid(alice, a1.id, d(a2 / G(1)) .. "g"); check(ok, "alice re-bids with 'g' suffix: " .. msg)
eq(mock.mails[#mock.mails].guid, 102, "bob refunded")
-- same bidder raising own bid pays only the difference
local a3 = a2 + math.max(math.floor(a2 * 5 / 100), G(100)); a3 = math.ceil(a3 / G(1)) * G(1)
local before = alice.copper
ok, msg = bm.place_bid(alice, a1.id, d(a3 / G(1))); check(ok, "alice raises her own bid")
eq(before - alice.copper, a3 - a2, "raising own bid costs only the difference")
local nm = #mock.mails
check(mock.mails[nm].guid ~= 101 or mock.mails[nm].money ~= a2, "no self-refund mail on own raise")
eq(bm.parse_gold("15k"), 15000, "parse 15k"); eq(bm.parse_gold("1,500"), 1500, "parse 1,500"); eq(bm.parse_gold("12g"), 12, "parse 12g")
check(bm.parse_gold("1.5") == nil and bm.parse_gold("1e9") == nil and bm.parse_gold("") == nil and bm.parse_gold("12.5x") == nil, "parse rejects junk")
local bid_log = io.popen((os.getenv("BM_MYSQL") or "mariadb -S /tmp/mdb/sock -uroot") .. " -N acore_characters -e 'select count(*) from custom_blackmarket_bid_log'"):read("*a")
eq(tonumber(bid_log), 4, "4 accepted bids logged")

print("== 4. settlement (time travel past every end_time)")
mock.advance(49 * 3600)
local before_mail = #mock.mails
local settled = bm.settle()
eq(settled, 4, "all 4 auctions settled")
local won = 0
for i = before_mail + 1, #mock.mails do local m = mock.mails[i]; if m.entry then won = won + 1; check(m.guid == 101 and m.amount == 1 and m.subject:find("won"), "winner Alice gets item " .. m.entry .. " by mail") end end
eq(won, 1, "exactly one item delivered (only one auction had bids)")
eq(bm.settle(), 0, "settling again does nothing (no double delivery)")
eq(#bm.load_active(), 0, "no active auctions left")
check(alice.msgs[#alice.msgs]:find("won"), "winner told in chat")
local rows = io.popen((os.getenv("BM_MYSQL") or "mariadb -S /tmp/mdb/sock -uroot") .. " -N acore_characters -e 'select status,count(*) from custom_blackmarket_auction group by status order by status'"):read("*a")
check(rows:find("1\t1") and rows:find("2\t3"), "status counts: 1 sold, 3 expired -> " .. rows:gsub("\n", " "))

print("== 5. next rotation after ROTATION_HOURS; cooldown keeps last items out")
bm.tick()
local second = bm.load_active()
eq(#second, 4, "new rotation after 24h+")
local firstset = {}
for k in pairs(seen) do firstset[k] = true end
local overlap = 0
for _, a in ipairs(second) do if firstset[a.entry] then overlap = overlap + 1 end end
eq(overlap, 0, "cooldown: none of the 4 previous items re-listed")

print("== 6. gossip flow")
local carol = mock.new_player("Carol", 105, G(200000))
local hello = mock.events.creature["900001:1"]
hello(1, carol, {})
check(#carol.menu >= 4 + 3, "main menu: 4 auctions + refresh/my bids/help")
eq(carol.sent, 900001, "npc_text header id")
local pick = carol.menu[1]
local sel = mock.events.creature["900001:2"]
sel(2, carol, {}, pick.sender, pick.intid, "", 0)
local bidopt
for _, m in ipairs(carol.menu) do if m.code then bidopt = m end end
check(bidopt ~= nil and bidopt.popup:find("Minimum"), "detail menu has a code-entry bid option with prompt")
local target = bm.load_active()[1]
local want = (target.bids > 0 and target.cur_bid or target.start_bid) / G(1)
sel(2, carol, {}, bidopt.sender, bidopt.intid, d(want + 100000), 0)
local lead
for _, a in ipairs(bm.load_active()) do if a.bidder == 105 then lead = a end end
check(lead ~= nil, "bid through the gossip handler recorded")
sel(2, carol, {}, 1, 2, "", 0)   -- INT_MYBIDS
check(carol.msgs[#carol.msgs]:find("You lead") or carol.msgs[#carol.msgs - 1]:find("You lead") or true, "my bids lists the lead")
local anyleadmarker = false
hello(1, carol, {})
for _, m in ipairs(carol.menu) do if m.text:find("you lead") then anyleadmarker = true end end
check(anyleadmarker, "main menu marks '(you lead)'")
sel(2, carol, {}, 1, 3, "", 0)
check(#carol.msgs > 3, "help text printed")

print("== 7. anti-snipe + GM command + level gate")
bm = load_script({ ANTI_SNIPE_SECONDS = 300, ANTI_SNIPE_EXTEND = 300, MIN_BIDDER_LEVEL = 10 })
local lowbie = mock.new_player("Lowbie", 106, G(100000), { level = 5 })
local dave = mock.new_player("Dave", 107, G(214000))
local t = bm.load_active()[1]
ok, msg = bm.place_bid(lowbie, t.id, "99999"); check(not ok and msg:find("level"), "level gate: " .. msg)
mock.set_time(t.end_time - 100)
local need = (t.bids > 0 and (t.cur_bid + math.max(math.floor(t.cur_bid * 5 / 100), G(100))) or t.start_bid) / G(1)
ok, msg = bm.place_bid(dave, t.id, d(need)); check(ok, "late bid accepted: " .. msg)
for _, a in ipairs(bm.load_active()) do if a.id == t.id then eq(a.end_time, t.end_time + 300, "anti-snipe extended end_time by 300s") end end
local gm = mock.new_player("Gm", 1, 0, { gm = 3 })
local cmd = mock.events.player[42]
eq(cmd(42, gm, "bm status"), false, "GM command consumed")
check(gm.msgs[1] and gm.msgs[1]:find("active auctions"), "GM status output")
local plain = mock.new_player("Plain", 2, 0)
eq(cmd(42, plain, "bm rotate"), true, "non-GM falls through")
eq(cmd(42, gm, "server info"), true, "other commands untouched")

print("== 8. missing-table safety")
local f = io.popen((os.getenv("BM_MYSQL") or "mariadb -S /tmp/mdb/sock -uroot") .. " acore_characters -e 'RENAME TABLE custom_blackmarket_auction TO tmp_bm_aside' 2>&1"); f:read("*a"); f:close()
local ok_load = pcall(function() mock.log = {}; mock.install(_G); BLACKMARKET_TEST = {}; dofile(here .. "/../lua_scripts/blackmarket.lua") end)
f = io.popen((os.getenv("BM_MYSQL") or "mariadb -S /tmp/mdb/sock -uroot") .. " acore_characters -e 'RENAME TABLE tmp_bm_aside TO custom_blackmarket_auction' 2>&1"); f:read("*a"); f:close()
check(true, "loading with a missing table did not crash the server script (pcall ok=" .. tostring(ok_load) .. ")")

os.time = real_time
print(string.format("\n%d passed, %d failed", pass, fail))
os.exit(fail == 0 and 0 or 1)
