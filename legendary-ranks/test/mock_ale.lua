-- Minimal fake of the ALE (Eluna) API used by legendary_ranks.lua, backed by a REAL MySQL/MariaDB through the CLI
-- (world DB with item_template + this package's world SQL, characters DB with the log table).
-- Inventory, money, quests and enchants are simulated in Lua.   NOT part of the install.
local M = {}
local MYSQL = os.getenv("LR_MYSQL") or "mariadb -S /tmp/mdb/sock -uroot"
local CHAR_DB = os.getenv("LR_CHARDB") or "acore_characters"
local WORLD_DB = os.getenv("LR_WORLDDB") or "acore_world"

M.log, M.world_msgs = {}, {}
M.events = { creature = {}, player = {} }
M.players = {}
local tmpl_cache = {}

local function run_sql(db, sql)
    local f = io.open("/tmp/lr_mock.sql", "w"); f:write(sql); f:close()
    local p = io.popen(MYSQL .. " -B -N " .. db .. " < /tmp/lr_mock.sql 2>&1")
    local out = p:read("*a"); p:close()
    return out
end
M.run_sql = run_sql

local Query = {}; Query.__index = Query
function Query:GetString(c) local v = self.rows[self.i][c + 1]; return v == "NULL" and "" or v end
function Query:GetUInt32(c) return tonumber(self.rows[self.i][c + 1]) or 0 end
function Query:NextRow() if self.i < #self.rows then self.i = self.i + 1; return true end return false end

local function db_query(db, sql)
    local out = run_sql(db, sql)
    if out:match("^ERROR") then
        M.log[#M.log + 1] = "SQL ERROR: " .. out
        error("SQL error: " .. out .. " in: " .. sql)
    end
    local rows = {}
    for line in out:gmatch("[^\n]+") do
        local r = {}
        for field in (line .. "\t"):gmatch("(.-)\t") do r[#r + 1] = field end
        rows[#rows + 1] = r
    end
    if #rows == 0 then return nil end
    return setmetatable({ rows = rows, i = 1 }, Query)
end
M.db_query = db_query

local function template(entry)
    entry = math.floor(entry)
    if tmpl_cache[entry] == nil then
        local q = db_query(WORLD_DB, "SELECT name, ItemLevel, maxcount FROM item_template WHERE entry=" .. entry)
        if q then
            tmpl_cache[entry] = { name = q:GetString(0), ilvl = q:GetUInt32(1), maxcount = q:GetUInt32(2) }
        else
            tmpl_cache[entry] = false
        end
    end
    return tmpl_cache[entry] or nil
end
function M.clear_cache() tmpl_cache = {} end

function M.install(env)
    env.CharDBQuery = function(sql) return db_query(CHAR_DB, sql) end
    env.CharDBExecute = env.CharDBQuery
    env.WorldDBQuery = function(sql) return db_query(WORLD_DB, sql) end
    env.PrintInfo = function(s) M.log[#M.log + 1] = s end
    env.SendWorldMessage = function(s) M.world_msgs[#M.world_msgs + 1] = s end
    env.RegisterCreatureGossipEvent = function(entry, ev, fn) M.events.creature[entry .. ":" .. ev] = fn end
    env.RegisterPlayerEvent = function(ev, fn) M.events.player[ev] = fn end
    env.GetItemTemplate = function(entry)
        local t = template(entry)
        if not t then return nil end
        return { GetName = function() return t.name end, GetItemLevel = function() return t.ilvl end }
    end
    env.GetPlayerByName = function(name) return M.players[name] end
end

-- ---------------------------------------------------------------------------------------------------- items
local next_guid = 1000
local function new_item(owner, entry, bag, slot)
    next_guid = next_guid + 1
    local it = { entry = entry, bag = bag, slot = slot, ench = {}, bound = false, valid = true, owner = owner, guid = next_guid, in_trade = false }
    local function chk(self) if not self.valid then error("use of invalidated Item object") end end
    function it:GetEntry() chk(self); return self.entry end
    function it:GetBagSlot() chk(self); return self.bag end
    function it:GetSlot() chk(self); return self.slot end
    function it:IsEquipped() chk(self); return self.bag == 255 and self.slot <= 18 end
    function it:IsInTrade() chk(self); return self.in_trade end
    function it:GetGUIDLow() return self.guid end
    function it:GetEnchantmentId(s) chk(self); return self.ench[s] or 0 end
    function it:SetEnchantment(id, s) chk(self); self.ench[s] = id; return true end
    function it:SetBinding(b) chk(self); self.bound = b end
    return it
end

-- ---------------------------------------------------------------------------------------------------- player
function M.new_player(name, guid, gold, opts)
    opts = opts or {}
    local p = { name = name, guid = guid, copper = gold * 10000, msgs = {}, menu = {}, level = opts.level or 80,
        bot = opts.bot or false, gm = opts.gm or 0, quests = {}, mats = {}, slots = {}, saves = 0, bag_slots = opts.bag_slots or 16,
        remove_fail_entry = nil }
    function p:GetName() return self.name end
    function p:GetGUIDLow() return self.guid end
    function p:GetCoinage() return self.copper end
    function p:ModifyMoney(d) if self.copper + d < 0 then error("negative money") end self.copper = self.copper + d end
    function p:GetLevel() return self.level end
    function p:IsBot() return self.bot end
    function p:GetGMRank() return self.gm end
    function p:GetSelection() return nil end
    function p:SendBroadcastMessage(s) self.msgs[#self.msgs + 1] = s end
    function p:GetQuestRewardStatus(q) return self.quests[q] == true end
    function p:SaveToDB() self.saves = self.saves + 1 end
    function p:GossipClearMenu() self.menu = {} end
    function p:GossipMenuAddItem(icon, text, sender, intid, code, popup, money) self.menu[#self.menu + 1] = { icon = icon, text = text, sender = sender, intid = intid, code = code, popup = popup, money = money } end
    function p:GossipSendMenu(npc_text, obj) self.sent = npc_text end
    function p:GossipComplete() self.closed = true end
    -- inventory: self.slots["bag:slot"] = item ; mats in self.mats[entry] = count (stackables/currency)
    function p:put(entry, bag, slot) local it = new_item(self, entry, bag, slot); self.slots[bag .. ":" .. slot] = it; return it end
    function p:set_ip_state(n) self.quests = {}; for i = 1, n do self.quests[66000 + i] = true end end
    function p:GetItemByEntry(entry)
        for _, it in pairs(self.slots) do if it.entry == entry then return it end end
        return nil
    end
    function p:GetItemCount(entry, bank)
        local n = self.mats[entry] or 0
        for _, it in pairs(self.slots) do
            if it.entry == entry and (bank or not (it.bag == 255 and it.slot >= 39)) then n = n + 1 end
        end
        return n
    end
    function p:AddItem(entry, count)
        count = count or 1
        local t = template(entry)
        if not t then error("valid ItemEntry expected") end
        if t.maxcount == 1 and self:GetItemCount(entry, true) > 0 then return nil end
        if t.maxcount ~= 1 then self.mats[entry] = (self.mats[entry] or 0) + count; return { entry = entry } end
        for s = 23, 23 + self.bag_slots - 1 do
            if not self.slots["255:" .. s] then return self:put(entry, 255, s) end
        end
        return nil
    end
    function p:RemoveItem(x, count)
        if type(x) == "table" then
            if self.remove_fail_entry == x.entry then return end   -- simulate a locked item
            for k, it in pairs(self.slots) do if it == x then self.slots[k] = nil; it.valid = false end end
        else
            local have = self.mats[x] or 0
            self.mats[x] = math.max(0, have - count)
        end
    end
    function p:EquipItem(it, slot)
        if self.slots["255:" .. slot] then return nil end
        for k, v in pairs(self.slots) do if v == it then self.slots[k] = nil end end
        it.bag, it.slot = 255, slot
        self.slots["255:" .. slot] = it
        return it
    end
    M.players[name] = p
    return p
end

return M
