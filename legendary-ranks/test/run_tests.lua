-- Offline test-suite for lua_scripts/legendary_ranks.lua.   Run: ./test/run.sh   (needs a scratch MySQL/MariaDB, see run.sh)
-- It truncates custom_legendary_rank_log in the TEST character DB. Never point LR_CHARDB at a live DB!
local here = arg[0]:match("^(.*)/[^/]*$") or "."
local mock = dofile(here .. "/mock_ale.lua")

local pass, fail = 0, 0
local function check(cond, label)
    if cond then pass = pass + 1; print("  ok   " .. label) else fail = fail + 1; print("  FAIL " .. label) end
end
local function eq(a, b, label) check(a == b, label .. "  (got " .. tostring(a) .. ", want " .. tostring(b) .. ")") end
local function wipe() mock.run_sql(os.getenv("LR_CHARDB") or "acore_characters", "TRUNCATE custom_legendary_rank_log;") end
local function logrows(where)
    local q = mock.db_query(os.getenv("LR_CHARDB") or "acore_characters", "SELECT status, from_rank, to_rank, cost_gold, materials FROM custom_legendary_rank_log WHERE " .. (where or "1") .. " ORDER BY id")
    local t = {}
    if q then repeat t[#t + 1] = { status = q:GetUInt32(0), from = q:GetUInt32(1), to = q:GetUInt32(2), gold = q:GetUInt32(3), mats = q:GetString(4) } until not q:NextRow() end
    return t
end

local function load_script(cfg)
    mock.log, mock.world_msgs = {}, {}
    mock.events = { creature = {}, player = {} }
    mock.players = {}
    mock.clear_cache()
    mock.install(_G)
    LEGENDARY_TEST = {}
    dofile(here .. "/../lua_scripts/legendary_ranks.lua")
    local api = LEGENDARY_TEST.api
    if cfg then
        for k, v in pairs(cfg) do api.CONFIG[k] = v end
        api.init()
    end
    return api
end
local NPC = {}
local function menu_has(p, pat) for _, m in ipairs(p.menu) do if m.text:find(pat, 1, true) then return m end end end

---------------------------------------------------------------------------------------------------------------
print("== 1. startup")
wipe()
local lr = load_script({ GATING = "ip" })
check(mock.events.creature["900002:1"] and mock.events.creature["900002:2"], "gossip hello/select registered")
check(mock.events.player[42] ~= nil, "GM command hook registered")
local n = 0; for _ in pairs(lr.LADDERS()) do n = n + 1 end
eq(n, 18, "18 ladders loaded")
local ne = 0; for _ in pairs(lr.BY_ENTRY()) do ne = ne + 1 end
eq(ne, 150, "150 items (18 base + 132 ranks)")
eq(lr.mode(), "ip", "gating mode ip (forced)")
local lr_auto = load_script()
local ipq = mock.db_query("acore_world", "SELECT COUNT(*) FROM quest_template WHERE ID BETWEEN 66001 AND 66018"):GetUInt32(0)
eq(lr_auto.mode(), ipq > 0 and "ip" or "level", "auto mode picks " .. (ipq > 0 and "ip" or "level") .. " (IP quests in scratch DB: " .. ipq .. ")")

print("== 2. Thunderfury rank 0 -> 1 (equipped, IP state 8, level 70)")
lr = load_script({ GATING = "ip" })
local p = mock.new_player("Vitaly", 1, 1000, { level = 70 })
local tf = p:put(19019, 255, 15)
tf.ench[0] = 3789; tf.ench[1] = 2629   -- Berserking + a temporary enchant
p.mats[29434] = 25; p.mats[23572] = 2
p:set_ip_state(8)
eq(lr.ip_state(p), 8, "ip_state reads rewarded quests 66001..66008")
mock.events.creature["900002:1"](1, p, NPC)
local line = menu_has(p, "Thunderfury")
check(line and line.text:find("Rank 0/10", 1, true), "main menu lists Thunderfury Rank 0/10")
mock.events.creature["900002:2"](2, p, NPC, lr.S_VIEW, 19019)
local asc = menu_has(p, "Ascend to Rank 1")
check(asc ~= nil, "view shows Ascend option")
check(asc and asc.money == 300 * 10000, "confirm box shows 300g")
check(asc and asc.popup:find("temporary enchant", 1, true), "popup warns that the temporary enchant is lost")
mock.events.creature["900002:2"](2, p, NPC, lr.S_DO, 19019)
local nw = p.slots["255:15"]
eq(nw and nw.entry, 98001, "rank 1 item equipped in main hand slot")
eq(p:GetItemCount(19019, true), 0, "old Thunderfury gone")
eq(nw.ench[0], 3789, "permanent enchant carried over")
eq(nw.ench[1], nil, "temporary enchant not carried over")
check(nw.bound, "new item soulbound")
eq(p.copper, 700 * 10000, "300 gold charged")
eq(p.mats[29434], 5, "20 Badges taken"); eq(p.mats[23572], 0, "2 Primal Nether taken")
eq(p.saves, 1, "SaveToDB called exactly once")
local lg = logrows("guid=1")
eq(#lg, 1, "one log row"); eq(lg[1] and lg[1].status, 1, "log status 1 (upgraded)"); eq(lg[1] and lg[1].mats, "29434x20;23572x2", "materials logged")

print("== 3. next rank locked (needs Karazhan, state 9)")
mock.events.creature["900002:2"](2, p, NPC, lr.S_VIEW, 98001)
check(menu_has(p, "Prince Malchezaar") ~= nil, "requirement line names the boss")
check(menu_has(p, "Ascend") == nil, "no Ascend option while locked")
local ok, msg = lr.do_upgrade(p, 98001)
check(not ok, "direct do_upgrade refused: " .. tostring(msg))
eq(p.slots["255:15"].entry, 98001, "item unchanged"); eq(p.saves, 1, "no save")

print("== 4. bags full -> nothing charged")
p:set_ip_state(9); p.copper = 2000 * 10000; p.mats[29434] = 30; p.mats[30183] = 4
p.bag_slots = 0
ok, msg = lr.do_upgrade(p, 98001)
check(not ok and msg:find("bag slot", 1, true), "refused: " .. tostring(msg))
eq(p.slots["255:15"].entry, 98001, "old item still equipped"); eq(p.copper, 2000 * 10000, "gold untouched"); eq(p.mats[30183], 4, "mats untouched")
eq(logrows("guid=1 AND status=2")[1] ~= nil, true, "failure logged (status 2)")
p.bag_slots = 16
ok = lr.do_upgrade(p, 98001)
check(ok, "with a free slot it works"); eq(p.slots["255:15"].entry, 98002, "rank 2 equipped")

print("== 5. old item cannot be removed -> rollback")
p:set_ip_state(10); p.mats[29434] = 50; p.mats[30183] = 8
p.remove_fail_entry = 98002
ok, msg = lr.do_upgrade(p, 98002)
check(not ok, "refused: " .. tostring(msg))
eq(p:GetItemCount(98003, true), 0, "new rank item removed again")
eq(p.slots["255:15"].entry, 98002, "old still equipped"); eq(p.mats[30183], 8, "mats untouched")
p.remove_fail_entry = nil

print("== 6. bank item refused")
local q = mock.new_player("Banker", 2, 50000, { level = 80 })
q:put(32837, 255, 45)   -- Warglaive MH in bank slot
q:set_ip_state(18)
q.mats[40752] = 100; q.mats[43102] = 10
ok, msg = lr.do_upgrade(q, 32837)
check(not ok and msg:find("bank", 1, true), "bank item refused: " .. tostring(msg))

print("== 7. Kael'thas Warp Slicer in bags, 0 -> 1, stays in bags; cost_mult 0.75")
local k = mock.new_player("Kael", 3, 5000, { level = 80 })
k:put(30311, 255, 30); k:set_ip_state(13); k.mats[40752] = 30; k.mats[43102] = 5
ok, msg = lr.do_upgrade(k, 30311)
check(ok, "upgraded: " .. tostring(msg))
eq(k.slots["255:30"] and k.slots["255:30"].entry, nil, "old bag slot emptied")
local ws = k:GetItemByEntry(98201)
check(ws and ws.bag == 255 and ws.slot >= 23 and ws.slot <= 38, "rank 1 in backpack, not equipped")
eq(k.copper, (5000 - 1500) * 10000, "1500g (2000 x 0.75)"); eq(k.mats[40752], 30 - 19, "19 Emblems of Heroism (25 x 0.75 rounded up)")

print("== 8. gems + socket bonus kept rank 9 -> 10 (same socket layout)")
local gmp = mock.new_player("Gm", 4, 0, { level = 80, gm = 3 })
local gp = mock.new_player("Gemmer", 5, 20000, { level = 80 })
gp:put(19019, 255, 15)
mock.events.player[42](42, gmp, ".lr setrank thunderfury 9 gemmer")
local r9 = gp.slots["255:15"]
eq(r9 and r9.entry, 98009, "GM setrank swapped equipped Thunderfury to rank 9")
eq(logrows("guid=5 AND status=3")[1] ~= nil, true, "GM setrank logged (status 3)")
r9.ench[0] = 3789; r9.ench[2] = 3520; r9.ench[5] = 2877
gp:set_ip_state(18); gp.mats[49426] = 100; gp.mats[49908] = 12; gp.mats[34057] = 4
ok, msg = lr.do_upgrade(gp, 98009)
check(ok, "upgraded to 10: " .. tostring(msg))
local r10 = gp.slots["255:15"]
eq(r10.entry, 98010, "rank 10 equipped"); eq(r10.ench[2], 3520, "gem kept"); eq(r10.ench[5], 2877, "socket bonus kept"); eq(r10.ench[0], 3789, "enchant kept")
check(#mock.world_msgs == 1 and mock.world_msgs[1]:find("final rank", 1, true), "final-rank announcement")
mock.events.creature["900002:2"](2, gp, NPC, lr.S_VIEW, 98010)
check(menu_has(gp, "final rank") ~= nil, "view says final rank")
ok = lr.do_upgrade(gp, 98010)
check(not ok, "no rank beyond 10")

print("== 9. gems dropped when the new rank has no socket (GM downgrade 9 -> 4)")
gp.slots["255:15"].ench[2] = 3520
mock.events.player[42](42, gmp, ".lr setrank thunderfury 4 gemmer")
eq(gp.slots["255:15"].entry, 98004, "rank 4"); eq(gp.slots["255:15"].ench[2], nil, "gem not copied into a missing socket")

print("== 10. level-only mode")
lr = load_script({ GATING = "level" })
local lp = mock.new_player("Leveler", 6, 1000, { level = 67 })
lp:put(17182, 255, 15); lp.mats[29434] = 20; lp.mats[23572] = 2
ok = lr.do_upgrade(lp, 17182)
check(not ok, "level 67 refused (rank 1 fallback level 68)")
lp.level = 68
ok = lr.do_upgrade(lp, 17182)
check(ok, "level 68 accepted without any IP state"); eq(lp.slots["255:15"].entry, 98021, "Sulfuras rank 1")

print("== 11. bots refused")
local bp = mock.new_player("Botty", 7, 1000, { level = 80, bot = true })
bp:put(19019, 255, 15); bp:set_ip_state(18)
ok, msg = lr.do_upgrade(bp, 19019)
check(not ok and msg:find("Bots", 1, true), "bot refused")

print("== 12. buffed base item (wow-ashbringer --with-stats) -> downgrade ranks skipped")
mock.run_sql("acore_world", "UPDATE item_template SET ItemLevel=264 WHERE entry=13262;")
lr = load_script({ GATING = "ip" })
local ap = mock.new_player("Ash", 8, 20000, { level = 80 })
ap:put(13262, 255, 15); ap:set_ip_state(18); ap.mats[49426] = 100; ap.mats[49908] = 12; ap.mats[34057] = 4
mock.events.creature["900002:2"](2, ap, NPC, lr.S_VIEW, 13262)
check(menu_has(ap, "Next: Rank 10") ~= nil, "next rank offered is 10 (ilvl 277), ranks <= 264 skipped")
ok = lr.do_upgrade(ap, 13262)
check(ok, "upgrade 0 -> 10"); eq(ap.slots["255:15"].entry, 98130, "Ashbringer rank 10")
mock.run_sql("acore_world", "UPDATE item_template SET ItemLevel=76 WHERE entry=13262;")

print("== 13. GM commands")
lr = load_script({ GATING = "ip" })
local gm2 = mock.new_player("Admin", 9, 0, { gm = 3 })
p = mock.new_player("Vitaly", 1, 0, { level = 80 })   -- (load_script resets the online-player list)
local ret = mock.events.player[42](42, gm2, ".lr list")
eq(ret, false, ".lr handled (returns false)")
check(#gm2.msgs >= 19, ".lr list prints 18 ladders")
local pl = mock.new_player("Normal", 10, 0, { gm = 0 })
eq(mock.events.player[42](42, pl, ".lr list"), true, "non-GM: command passed through")
eq(mock.events.player[42](42, gm2, ".gm on"), true, "other commands untouched")
gm2.msgs = {}
mock.events.player[42](42, gm2, ".lr status vitaly")
check(gm2.msgs[1] and gm2.msgs[1]:find("Vitaly", 1, true), ".lr status <name> works (case-insensitive name)")
gm2.msgs = {}
mock.events.player[42](42, nil, ".lr setrank valanyr 2 vitaly")
check(p:GetItemByEntry(98342) ~= nil, "console setrank gives a new Val'anyr rank 2 when none held")

print("== 14. unique check: cannot upgrade into a rank you already own")
local up = mock.new_player("Twice", 11, 5000, { level = 70 })
up:put(19019, 255, 15); up:put(98001, 255, 25); up:set_ip_state(8); up.mats[29434] = 20; up.mats[23572] = 2
ok, msg = lr.do_upgrade(up, 19019)
check(not ok and msg:find("already own", 1, true), "refused: " .. tostring(msg))

print(string.format("\n%d passed, %d failed", pass, fail))
for _, l in ipairs(mock.log) do if l:find("ERROR", 1, true) then print("LOG: " .. l) end end
os.exit(fail == 0 and 0 or 1)
