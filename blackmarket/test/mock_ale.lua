-- Minimal fake of the ALE (Eluna) API used by blackmarket.lua, backed by a REAL MySQL/MariaDB through the CLI.
-- Purpose: run the script's logic + SQL end-to-end without a worldserver.   NOT part of the install.
local M = {}
local MYSQL = os.getenv("BM_MYSQL") or "mariadb -S /tmp/mdb/sock -uroot"
local CHAR_DB = os.getenv("BM_CHARDB") or "acore_characters"
local WORLD_DB = os.getenv("BM_WORLDDB") or "acore_world"

M.log = {}
M.mails = {}          -- every SendMail call
M.world_msgs = {}
M.events = { creature = {}, player = {}, timers = {} }
M.players = {}        -- by name
M.fake_time = nil

local function sh_quote(s) return "'" .. s:gsub("'", "'\\''") .. "'" end

local function run_sql(db, sql)
    local f = io.open("/tmp/bm_mock.sql", "w"); f:write(sql); f:close()
    local p = io.popen(MYSQL .. " -B -N " .. db .. " < /tmp/bm_mock.sql 2>&1")
    local out = p:read("*a"); p:close()
    return out
end

local Query = {}; Query.__index = Query
function Query:GetString(c) local v = self.rows[self.i][c + 1]; return v == "NULL" and "" or v end
function Query:GetUInt32(c) return tonumber(self.rows[self.i][c + 1]) or 0 end
Query.GetUInt64 = Query.GetUInt32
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

function M.install(env)
    env.CharDBQuery = function(sql) return db_query(CHAR_DB, sql) end
    env.CharDBExecute = env.CharDBQuery
    env.WorldDBQuery = function(sql) return db_query(WORLD_DB, sql) end
    env.PrintInfo = function(s) M.log[#M.log + 1] = s end
    env.SendWorldMessage = function(s) M.world_msgs[#M.world_msgs + 1] = s end
    env.RegisterCreatureGossipEvent = function(entry, ev, fn) M.events.creature[entry .. ":" .. ev] = fn end
    env.RegisterPlayerEvent = function(ev, fn) M.events.player[ev] = fn end
    env.CreateLuaEvent = function(fn, delay, repeats) M.events.timers[#M.events.timers + 1] = { fn = fn, delay = delay, repeats = repeats } return #M.events.timers end
    env.GetItemTemplate = function(entry)
        local q = db_query(WORLD_DB, "SELECT name, Quality FROM item_template WHERE entry=" .. math.floor(entry))
        if not q then return nil end
        local n, ql = q:GetString(0), q:GetUInt32(1)
        return { GetName = function() return n end, GetQuality = function() return ql end }
    end
    env.GetItemLink = function(entry)
        local q = db_query(WORLD_DB, "SELECT name FROM item_template WHERE entry=" .. math.floor(entry))
        if not q then error("valid ItemEntry expected") end
        return "|cffa335ee|Hitem:" .. entry .. ":0|h[" .. q:GetString(0) .. "]|h|r"
    end
    env.SendMail = function(subject, text, guid, sender, stationery, delay, money, cod, entry, amount)
        if entry and not env.GetItemTemplate(entry) then error("Item entry " .. entry .. " does not exist") end
        M.mails[#M.mails + 1] = { subject = subject, text = text, guid = guid, money = money or 0, entry = entry, amount = amount }
    end
    env.GetPlayerByName = function(name) return M.players[name] end
end

-- fake player ---------------------------------------------------------------------------------------------------------
function M.new_player(name, guid, copper, opts)
    opts = opts or {}
    local p = { name = name, guid = guid, copper = copper, msgs = {}, menu = {}, level = opts.level or 80, bot = opts.bot or false, gm = opts.gm or 0 }
    function p:GetName() return self.name end
    function p:GetGUIDLow() return self.guid end
    function p:GetCoinage() return self.copper end
    function p:ModifyMoney(d) if self.copper + d < 0 then error("negative money") end self.copper = self.copper + d end
    function p:GetLevel() return self.level end
    function p:IsBot() return self.bot end
    function p:GetGMRank() return self.gm end
    function p:SendBroadcastMessage(s) self.msgs[#self.msgs + 1] = s end
    function p:GossipClearMenu() self.menu = {} end
    function p:GossipMenuAddItem(icon, text, sender, intid, code, popup, money) self.menu[#self.menu + 1] = { icon = icon, text = text, sender = sender, intid = intid, code = code, popup = popup } end
    function p:GossipSendMenu(npc_text, obj) self.sent = npc_text end
    function p:GossipComplete() self.closed = true end
    M.players[name] = p
    return p
end

-- time travel -----------------------------------------------------------------------------------------------------------
function M.set_time(t) M.fake_time = t end
function M.advance(sec) M.fake_time = M.fake_time + sec end

return M
