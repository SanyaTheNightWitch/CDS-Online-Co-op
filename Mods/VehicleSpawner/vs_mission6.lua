--@archive mission6
--@base Mission6.dll
--@scene VS_MISSION6.ENV
-- Vehicle Spawner: built by build_spawner.py, do not edit here (edit spawner.lua)

POOL = {
    {name = "Humvee", id = 86},
    {name = "Humvee TOW", id = 87},
    {name = "Land Rover", id = 88},
    {name = "US Truck", id = 89},
    {name = "M2 Bradley", id = 138},
    {name = "M1 Abrams", id = 144},
    {name = "T-72", id = 145},
    {name = "T-62", id = 146},
    {name = "BMP-1", id = 147},
    {name = "BMP-2", id = 250},
    {name = "ZSU-23-4 (fixed gun)", id = 251},
    {name = "Ural Truck", id = 302}
}
MISSIONS = {
    {"vs_training1.lua", "Boot camp 1"},
    {"vs_training2.lua", "Boot camp 2"},
    {"vs_training3.lua", "Boot camp 3"},
    {"vs_mission1.lua", "Mission 1"},
    {"vs_mission2.lua", "Mission 2"},
    {"vs_mission3.lua", "Mission 3"},
    {"vs_mission4.lua", "Mission 4"},
    {"vs_mission5a.lua", "Mission 5A"},
    {"vs_mission5b.lua", "Mission 5B"},
    {"vs_mission6.lua", "Mission 6"},
    {"vs_mission7.lua", "Mission 7"},
    {"vs_mission8.lua", "Mission 8"},
    {"vs_mission9.lua", "Mission 9"},
    {"vs_mission10.lua", "Mission 10"},
    {"vs_mission11a.lua", "Mission 11A"},
    {"vs_mission11b.lua", "Mission 11B"},
    {"vs_mission12a.lua", "Mission 12A"},
    {"vs_mission12b.lua", "Mission 12B"}
}
EXTRA = {
    {name = "T-72", id = 303},
    {name = "T-72", id = 304},
    {name = "T-62", id = 305},
    {name = "BMP-1", id = 306},
    {name = "BMP-2", id = 307},
    {name = "BMP-2", id = 308}
}
SOLDIERS = {
    {name = "Rifleman", id = 309, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 310, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 311, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 312, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 313, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 314, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 315, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 316, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 317, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 318, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 319, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 320, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 321, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 322, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 323, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 324, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 325, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 326, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 327, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 328, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 329, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 330, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 331, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 332, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 333, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 334, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 335, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 336, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 337, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 338, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 339, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 340, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 341, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 342, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 343, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 344, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 345, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 346, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 347, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 348, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 349, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 350, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Rifleman", id = 351, slot = "main", gun = "IR_WPN_AK47"},
    {name = "Machine gunner", id = 352, slot = "main", gun = "IR_WPN_PKGPMG"},
    {name = "Machine gunner", id = 353, slot = "main", gun = "IR_WPN_PKGPMG"},
    {name = "Machine gunner", id = 354, slot = "main", gun = "IR_WPN_PKGPMG"},
    {name = "Machine gunner", id = 355, slot = "main", gun = "IR_WPN_PKGPMG"},
    {name = "Machine gunner", id = 356, slot = "main", gun = "IR_WPN_PKGPMG"},
    {name = "Machine gunner", id = 357, slot = "main", gun = "IR_WPN_PKGPMG"},
    {name = "Machine gunner", id = 358, slot = "main", gun = "IR_WPN_PKGPMG"},
    {name = "Machine gunner", id = 359, slot = "main", gun = "IR_WPN_PKGPMG"},
    {name = "Machine gunner", id = 360, slot = "main", gun = "IR_WPN_PKGPMG"},
    {name = "Machine gunner", id = 361, slot = "main", gun = "IR_WPN_PKGPMG"},
    {name = "RPG gunner", id = 362, slot = "launcher", gun = "IR_WPN_RPG7V"},
    {name = "RPG gunner", id = 363, slot = "launcher", gun = "IR_WPN_RPG7V"},
    {name = "RPG gunner", id = 364, slot = "launcher", gun = "IR_WPN_RPG7V"},
    {name = "RPG gunner", id = 365, slot = "launcher", gun = "IR_WPN_RPG7V"},
    {name = "RPG gunner", id = 366, slot = "launcher", gun = "IR_WPN_RPG7V"},
    {name = "RPG gunner", id = 367, slot = "launcher", gun = "IR_WPN_RPG7V"},
    {name = "RPG gunner", id = 368, slot = "launcher", gun = "IR_WPN_RPG7V"},
    {name = "RPG gunner", id = 369, slot = "launcher", gun = "IR_WPN_RPG7V"},
    {name = "Sniper", id = 370, slot = "main", gun = "IR_WPN_SVDDragunov"},
    {name = "Sniper", id = 371, slot = "main", gun = "IR_WPN_SVDDragunov"},
    {name = "Sniper", id = 372, slot = "main", gun = "IR_WPN_SVDDragunov"},
    {name = "Sniper", id = 373, slot = "main", gun = "IR_WPN_SVDDragunov"},
    {name = "Sniper", id = 374, slot = "main", gun = "IR_WPN_SVDDragunov"},
    {name = "Sniper", id = 375, slot = "main", gun = "IR_WPN_SVDDragunov"},
    {name = "Sniper", id = 376, slot = "main", gun = "IR_WPN_SVDDragunov"},
    {name = "Sniper", id = 377, slot = "main", gun = "IR_WPN_SVDDragunov"}
}

-- Vehicle Spawner for Conflict: Desert Storm (needs DesertStormFix 3.0+)
--
-- The mission's scene holds a hidden, empty pool of vehicles (POOL, written above by build_spawner.py).
-- F5 opens the trainer menu: Left / Right change page (vehicles, cheats, tank, missions), Up / Down choose, Enter does it, F5 or
-- Backspace closes it. You can keep walking with the menu open.
-- Quick keys, with or without the menu:
--   K  choose the next vehicle
--   L  call the chosen vehicle: it appears a few metres in front of you, ready to get in
--   J  spare: get straight into the chosen vehicle (normally walk up to it and use the game's own get-in key)
--   B  send the chosen vehicle away (takes it out of play; call it again any time)
-- Online both players have this menu and these keys, each his own (who): it shows only on the screen of the one who opened it.
-- Both PCs run all of it alike; only drawing and pop-ups may ask whose PC this is (game.local_player).
-- In the free camera (F6, online each player his own) F5 opens the sandbox instead, in missions built with soldiers (SOLDIERS): place enemies and
-- vehicles, empty or with an enemy crew, where the camera points.
-- The original mission runs underneath unchanged (--@base).

local KEY_NEXT, KEY_CALL, KEY_AWAY, KEY_ENTER = 0x25, 0x26, 0x30, 0x24   -- DirectInput scan codes: K, L, B, J
local QUICK_VK = {[0x25] = 0x4B, [0x26] = 0x4C, [0x30] = 0x42, [0x24] = 0x4A}   -- the same as Windows' key codes
local API_MOUNT = 0x24C
local DISTANCE = 700.0                                  -- cm in front of the player

local API_KEY_DOWN, API_PLAYER_SOLDIER = 0x318, 0x3BC
local API_PLACE_AT, API_IS_IN_VEHICLE, API_DISMOUNT = 0x510, 0x250, 0x650

local held, selected, pending = {}, 1, nil              -- (held, selected: of the player whose turn it is, see turn_of)
local who = 0                                           -- whose menu and keys are being worked: 0 player 1, 1 player 2 online
local function players() return game.players and game.players() or 1 end
local ALL = {}                                          -- every vehicle of ours: POOL, then the sandbox's own
for _, list in ipairs({POOL, EXTRA or {}}) do
    for _, v in ipairs(list) do ALL[#ALL + 1] = v end
end
local SOLDIERS = SOLDIERS or {}
local in_pool = {}
for i, v in ipairs(ALL) do in_pool[v.id] = i end
local function flying() return #SOLDIERS > 0 and game.place_at and game.free_camera(who) end   -- (the player whose turn it is)

local function pressed(dik)
    local down
    if who == 0 then down = game.call(API_KEY_DOWN, dik) ~= 0 else down = game.key_down(QUICK_VK[dik], who) end
    local was = held[dik]
    held[dik] = down
    return down and not was
end

local function say(key, text, seconds)
    game.popup(text, seconds or 3, who)                 -- (for that player alone)
end

local function player()
    local p = game.call(API_PLAYER_SOLDIER, who)
    if p == nil or p < 0 then return nil end
    return p
end

local API_IS_ACTIVE, API_SHOW, API_RESPAWN = 0xC0, 0x2C0, 0xDC

-- the vehicle (or mounted gun) object the player sits in, 0 = on foot
local function seat_of(p)
    local po = game.object(p)
    return po ~= 0 and game.read32(po + 0x267C) or 0
end

-- which way the player looks on the map: degrees, 0 = +z, 90 = +x. From the camera's forward vector; the soldier's
-- stored start rotation if there is no camera
local CAMERA, CAM_FORWARD = 0x63C940, 0x128
local function view_yaw(p)
    local shared = game.view_yaw and game.view_yaw(who)    -- online: the drawn camera isn't the same on both PCs
    if shared then return shared end
    local cam = game.read32(CAMERA) or 0
    if cam ~= 0 then
        local x, z = game.readf(cam + CAM_FORWARD), game.readf(cam + CAM_FORWARD + 8)
        if x and z and x * x + z * z > 0.0001 then return math.deg(math.atan(x, z)) end
    end
    local yaw = game.readf(game.object(p) + 0x20C)
    return yaw and yaw == yaw and yaw or 0
end

-- is another called vehicle standing within 7 m of the spot?
local function occupied(v, x, z)
    for _, other in ipairs(ALL) do
        if other.id ~= v.id and game.call(API_IS_ACTIVE, other.id) ~= 0 then
            local ox, _, oz = game.position(other.id)
            if ox and (ox - x) ^ 2 + (oz - z) ^ 2 < 700.0 * 700.0 then return true end
        end
    end
    return false
end

-- a free point in front of the player, further out if another called vehicle is in the way
local function spot_in_front(p, v)
    local x, y, z = game.position(p)
    local distance, seat = DISTANCE, seat_of(p)
    if seat ~= 0 then                                   -- a seated soldier's own position reads 0, 0, 0
        local inst = game.read32(seat + 0x2C)
        x, y, z = game.readf(inst + 0xF4), game.readf(inst + 0xF8), game.readf(inst + 0xFC)
        distance = distance + 600.0
    end
    if not x then return nil end
    local yaw = view_yaw(p)
    local r = math.rad(yaw)
    for _ = 1, 4 do
        if not occupied(v, x + math.sin(r) * distance, z + math.cos(r) * distance) then break end
        distance = distance + 700.0
    end
    return x + math.sin(r) * distance, y + 50.0, z + math.cos(r) * distance, yaw
end

-- Room for a vehicle near the player: straight ahead first, then to the sides and behind, near before far. game.spot looks at the ground itself:
-- level enough, nothing standing there, no wall between, and which part of the map it belongs to. (Before 2.17 it stood 7 m ahead whatever was
-- there: inside a hillside or in another part of the map it fell out of the world.) Side on, so the door / hatch faces the player.
local SPOT_WAYS, SPOT_TURNS = {700, 1000, 1400, 1900}, {0, 25, -25, 50, -50, 80, -80, 120, -120, 180}
local function find_spot(p, v)
    local x, y, z = game.position(p)
    local yaw, seat = view_yaw(p), seat_of(p)
    if seat ~= 0 then
        local inst = game.read32(seat + 0x2C)
        x, y, z = game.readf(inst + 0xF4), game.readf(inst + 0xF8), game.readf(inst + 0xFC)
    end
    if not x then return nil end
    local tried, last = 0, "nothing"
    for strict = 1, 0, -1 do
        for _, way in ipairs(SPOT_WAYS) do
            for _, turn in ipairs(SPOT_TURNS) do
                local d = way + (seat ~= 0 and 600 or 0)
                local r = math.rad(yaw + turn)
                local sx, sz = x + math.sin(r) * d, z + math.cos(r) * d
                local heading = (yaw + turn + 90) % 360
                local h, zone = game.spot(v.id, x, y, z, sx, sz, heading, seat ~= 0 and 500 or 60, strict == 1, tried == 0)
                tried = tried + 1
                if h then
                    print(string.format("VehicleSpawner: %s: room %d cm off, %d degrees round, after %d tries", v.name, d, turn, tried))
                    return sx, h, sz, heading, zone
                end
                last = zone
            end
        end
    end
    print(string.format("VehicleSpawner: %s: no room round %.0f %.0f %.0f (%d tries, last: %s)", v.name, x, y, z, tried, tostring(last)))
    return nil
end

-- The game's own "get in" prompt only looks at vehicles with bit 0x200000 of +0x284 set, and it does not survive on
-- the pool (seen cleared on all of them in play): keep it on for every called vehicle.
local FLAGS, CAN_BOARD = 0x284, 0x200000
local function keep_boardable()
    for _, v in ipairs(ALL) do
        if game.call(API_IS_ACTIVE, v.id) ~= 0 then
            local o = game.object(v.id)
            local flags = o ~= 0 and game.read32(o + FLAGS)
            if flags and flags & CAN_BOARD == 0 then
                game.write32(o + FLAGS, flags | CAN_BOARD)
                print(string.format("VehicleSpawner: %s get-in switched on (flags were %08X)", v.name, flags))
            end
        end
    end
end

local function report(v, what)
    local x, y, z = game.position(v.id)
    print(string.format("VehicleSpawner: %s (%d) %s: active %s, at %s %s %s", v.name, v.id, what,
        tostring(game.call(API_IS_ACTIVE, v.id)), tostring(x and math.floor(x)), tostring(y and math.floor(y)),
        tostring(z and math.floor(z))))
end

-- a drivable vehicle keeps copies of its position in its physics state (body, wheels...: ~25 in the object): move
-- every float within a vehicle's size of the old coordinates by the same offset. The hiding place is chosen so that
-- x, y and z can't be confused (y far below the map, x and z apart).
local NEAR = 1500.0
-- heap blocks only: never the game's or a mission DLL's own image (code and tables live there)
local function is_ptr(a)
    if not a or a % 4 ~= 0 or a < 0x01000000 or a >= 0x7FFF0000 then return false end
    if a >= 0x10000000 and a < 0x10400000 then return false end      -- MissionN.dll
    return true
end

-- shift the floats of one block that are within a vehicle's size of the old coordinates
local function shift_block(base, size, ox, oy, oz, dx, dy, dz)
    local n = 0
    for off = 0, size - 4, 4 do
        local f = game.readf(base + off)
        if f and f == f then
            local d
            if math.abs(f - oy) < NEAR then d = dy
            elseif math.abs(f - ox) < NEAR then d = dx
            elseif math.abs(f - oz) < NEAR then d = dz end
            if d then game.writef(base + off, f + d); n = n + 1 end
        end
    end
    return n
end

-- does the block hold the old height (y is far below the map: only this vehicle's state has it)?
local function holds_y(base, size, oy)
    for off = 0, size - 4, 4 do
        local f = game.readf(base + off)
        if f and math.abs(f - oy) < NEAR then return true end
    end
    return false
end

-- a drivable vehicle keeps copies of its position in its own object and in separate blocks it points to (physics
-- bodies, wheels): move every float within a vehicle's size of the old coordinates by the same offset, in the object
-- and in the blocks (two levels deep) that hold the old height
local function shift_copies(v, x, y, z)
    if not game.writef then return 0, 0 end
    local o = game.object(v.id)
    local ox, oy, oz = game.position(v.id)
    if o == 0 or not ox then return 0, 0 end
    local dx, dy, dz = x - ox, y - oy, z - oz
    local seen, blocks, visited = {[o] = true}, {}, 0
    local function visit(base, size, depth)
        for off = 0, size - 4, 4 do
            local a = game.read32(base + off)
            if is_ptr(a) and not seen[a] and visited < 4000 then
                seen[a] = true
                visited = visited + 1
                if holds_y(a, 0x800, oy) then blocks[#blocks + 1] = a end
                if depth > 1 then visit(a, 0x400, depth - 1) end
            end
        end
    end
    visit(o, 0x4000, 3)
    local n = shift_block(o, 0x4000, ox, oy, oz, dx, dy, dz)
    local log = {}
    for _, a in ipairs(blocks) do
        local k = shift_block(a, 0x800, ox, oy, oz, dx, dy, dz)
        n = n + k
        log[#log + 1] = string.format("%08X:%d", a, k)
    end
    print("VehicleSpawner: " .. v.name .. " outside blocks moved (" .. visited .. " blocks searched): " .. table.concat(log, " "))
    return n, #blocks
end

-- an object keeps its spawn point (+0x1FC x, +0x200 y, +0x204 z) and spawn rotation (+0x208.. x, y, z in degrees);
-- respawn_unit (API +0xDC) rebuilds the model there
local SPAWN_POS, SPAWN_YAW = 0x1FC, 0x20C

local turn_of                                           -- (below)
local pending_moves = {}   -- {v, x, y, z, frames, tries}: physics bodies to move once the vehicle is live; by vehicle, in order

local calls = {}           -- called ones on their way: {v, x, y, z, yaw, frames, tries}
local function put_down(v)
    local p = player()
    local x, y, z, yaw, zone = find_spot(p, v)
    if not x then return false end
    for i = #calls, 1, -1 do
        if calls[i].v == v then table.remove(calls, i) end
    end
    local o = game.object(v.id)
    game.deactivate(v.id)                               -- (one still falling or burning somewhere: from the start again)
    game.writef(o + SPAWN_POS, x); game.writef(o + SPAWN_POS + 4, y + 60.0); game.writef(o + SPAWN_POS + 8, z)
    game.writef(o + SPAWN_YAW, yaw)
    game.write32(o + 0x214, zone)
    game.write32(o + 0x1F8, 0xFFFFFFFF); game.write32(o + 0x220, 0xFFFFFFFF)   -- no route
    if game.mend then game.mend(v.id) end
    game.call(API_RESPAWN, v.id)
    game.activate(v.id)
    -- At once: left at the hiding place (50000 down) for a frame, its physics drag it there, and where the ground is higher than
    -- about 1600 the game takes it out of play as lost (mission 6: every first call)
    game.place_at(v.id, x, y, z, yaw)
    calls[#calls + 1] = {v = v, x = x, y = y, z = z, yaw = yaw, frames = 1, tries = 0, who = who}
    return true
end

local function place(v, side)
    local p = player()
    if not p then return false end
    if game.spot and game.place_at and not side then return put_down(v) end
    local x, y, z, yaw = spot_in_front(p, v)
    if not x then return false end
    if side then                                        -- sideways offset (self-test row)
        local r = math.rad(yaw + 90)
        x, z = x + math.sin(r) * side, z + math.cos(r) * side
    end
    local o = game.object(v.id)
    if o == 0 or not game.writef then return false end
    -- where the vehicle really is now: its hiding place (or wherever it was last left)
    local ox, oy, oz = game.position(v.id)
    game.writef(o + SPAWN_POS, x); game.writef(o + SPAWN_POS + 4, y); game.writef(o + SPAWN_POS + 8, z)
    game.writef(o + SPAWN_YAW, (yaw + 90) % 360)        -- side on to the player, so the door / hatch faces him
    -- the zone (map area) the player stands in: +0x1C current, +0x20 its cell, +0x214 the spawn zone respawn uses.
    -- Left at the hiding place's zone, the vehicle never meets the ground where it is put and falls through it.
    local po = game.object(p)
    local zone_of_player, cell_of_player = nil, nil
    if po ~= 0 then
        zone_of_player, cell_of_player = game.read32(po + 0x1C), game.read32(po + 0x20)
        game.write32(o + 0x214, zone_of_player)          -- the spawn zone respawn files it in
    end
    -- no patrol route: a vehicle with one drives itself along it and fights whoever is at the wheel (+0x1F8 the start
    -- waypoint, which respawn copies to the current one at +0x220)
    game.write32(o + 0x1F8, 0xFFFFFFFF); game.write32(o + 0x220, 0xFFFFFFFF)
    game.call(API_RESPAWN, v.id)
    game.activate(v.id)
    -- the physics world keeps the chassis and wheel bodies in metres, apart from the object, and wins over it;
    -- activation rebuilds them a frame later, so they are moved then (see pending_moves in update)
    local moved = 0
    for i = #pending_moves, 1, -1 do
        if pending_moves[i].v == v then table.remove(pending_moves, i) end
    end
    pending_moves[#pending_moves + 1] = {v = v, x = x, y = y, z = z, frames = 1, tries = 0, zone = zone_of_player, cell = cell_of_player}
    print(string.format("VehicleSpawner: %s: %d physics copies moved", v.name, moved))
    print(string.format("VehicleSpawner: %s (%d) respawned at %.0f %.0f %.0f, heading %.1f", v.name, v.id, x, y, z, yaw))
    report(v, "now")
    return true
end

local watch = nil            -- {vehicle, frames left}
local enemy_in                                          -- sandbox: does an enemy sit in it? (below)
-- online: does the other player sit in it?
local function others_in(v)
    for i = 0, players() - 1 do
        local p = i ~= who and game.call(API_PLAYER_SOLDIER, i) or -1
        if p and p >= 0 and game.call(API_IS_IN_VEHICLE, p, v.id) ~= 0 then return true end
    end
    return false
end
local function call_vehicle(v)
    local p = player()
    if not p then return end
    if others_in(v) then
        say("VS_TAKEN", "The other player is in the " .. v.name, 2)
        return
    end
    if enemy_in(v) then
        say("VS_TAKEN", "There's an enemy in the " .. v.name, 2)
        return
    end
    if game.call(API_IS_IN_VEHICLE, p, v.id) ~= 0 then
        say("VS_INSIDE", "You're already in the " .. v.name, 2)
        return
    end
    local o = game.object(v.id)                         -- a wreck: respawning makes it whole
    local wreck = game.call(API_IS_ACTIVE, v.id) ~= 0 and o ~= 0 and (game.readf(o + 0x54) or 1) <= 0
    if not place(v) then
        say("VS_NOROOM", "No room for the " .. v.name .. " here", 3)
        return
    end
    watch = {v, 120}
    say((wreck and "VS_BACK_" or "VS_CALLED_") .. v.id, v.name .. (wreck and " is back, repaired" or " is here"), 2)
end

local function send_away(v)
    local p = player()
    if others_in(v) then
        say("VS_TAKEN", "The other player is in the " .. v.name, 2)
        return
    end
    if enemy_in(v) then
        say("VS_TAKEN", "There's an enemy in the " .. v.name, 2)
        return
    end
    if p and game.call(API_IS_IN_VEHICLE, p, v.id) ~= 0 then game.call(API_DISMOUNT, p) end
    game.deactivate(v.id)
    say("VS_AWAY_" .. v.id, v.name .. " sent away", 2)
end

-- vehicles whose driver works the guns himself (mouse = turret, fire = gun, Q = next gun):
-- seat the gun belongs to, real-life elevation limits in degrees up / down, name on screen,
-- seconds between two shots (0 = the game's), turret speed in degrees per second, seat of a second gun to fire along
-- this one's barrel instead (the Abrams' roof machine gun as its coaxial one: the game never gave it that), and where its
-- shots start: the end of the small tube beside the cannon, in the cannon's model (VHABRAMS_MAIN_GUN; the Bradley's has
-- one too, lower right of the chain gun: M2A1_BRADLEY_MAIN_CANNON). The Bradley has no machine gun in the game, so it
-- fires the one (same seat) of the first vehicle named at the end that is whole and empty, hidden ones included.
local ONE_SEAT = {
    ["M1 Abrams"] = {{2, 20, 10, "120MM CANNON", 4.5, 42}, {2, 20, 10, "COAX MACHINE GUN", 0, 42, 1, 11.3, -13.0, 93.9}},
    ["M2 Bradley"] = {{2, 60, 10, "25MM CHAIN GUN", 0, 47.3}, {1, 30, 20, "TOW MISSILE", 0, 47.3},
                      {2, 60, 10, "COAX MACHINE GUN", 0, 47.3, 1, 14.7, -30.7, 36.0, "M1 Abrams", "Humvee TOW"}},
    ["T-72"] = {{2, 14, 6, "125MM CANNON", 4.5, 25.2}},
    ["T-62"] = {{2, 16, 6, "115MM CANNON", 4.5, 21}},
    ["BMP-1"] = {{1, 33, 4, "73MM CANNON", 4.5, 25.2}},
    ["BMP-2"] = {{1, 74, 5, "30MM CANNON", 0, 36.8}},
}

function init()
    if not game.drive_turret then return end             -- older plugin
    for _, v in ipairs(ALL) do
        if game.ignore_when_empty then game.ignore_when_empty(v.id) end   -- enemies only shoot at it with someone inside
        if game.vehicle_hud then game.vehicle_hud(v.id, v.name:upper():gsub(" %(.*", "")) end    -- health bar
        for _, g in ipairs(ONE_SEAT[v.name] or {}) do
            local a, b                                  -- the vehicles that lend the gun
            for _, p in ipairs(POOL) do
                if p.name == g[11] then a = p.id elseif p.name == g[12] then b = p.id end
            end
            if (not g[7] or game.vehicle_hud) and (not g[11] or (a or b) and game.edit_loadout) then      -- (older plugins)
                game.drive_turret(v.id, g[1], g[2], g[3], g[4], g[5], g[6], g[7], g[8], g[9], g[10], a or b, a and b)
            end
        end
    end
end

-- SELFTEST (build_spawner.py --selftest): three vehicles in a row in front of the player at the start, each brought
-- into play a different way, with the results in DesertStormFix.log
local selftest_step = nil
local function selftest()
    local t = {
        {POOL[1], function(v) game.activate(v.id) end, "activate"},
        {POOL[4], function(v) game.activate(v.id) end, "activate"},
        {POOL[6], function(v) game.activate(v.id) end, "activate"},
    }
    for i, e in ipairs(t) do
        place(e[1], (i - 2) * 600.0)
    end
    selftest_step = t
    -- diagnostics: which plugin, the player's matrix rows, where the Humvee keeps copies of its position
    print("VehicleSpawner: game.teleport is " .. type(game.teleport))
    local pl = player()
    local po = pl and game.object(pl) or 0
    if po ~= 0 then
        for row = 0, 2 do
            print(string.format("VehicleSpawner: player row %d: %.3f %.3f %.3f", row, game.readf(po + row * 16),
                game.readf(po + row * 16 + 4), game.readf(po + row * 16 + 8)))
        end
        for off = 0x200, 0x220, 4 do
            print(string.format("VehicleSpawner: player +0x%X = %.3f", off, game.readf(po + off)))
        end
        print(string.format("VehicleSpawner: player +0x374 = %.3f", game.readf(po + 0x374)))
    end
    local v = POOL[1]
    local vo = game.object(v.id)
    local hx, hy, hz = game.position(v.id)
    if vo ~= 0 and hx then
        local hits = {}
        for off = 0, 0x4000, 4 do
            local f = game.readf(vo + off)
            if f and (math.abs(f - hx) < 2 or math.abs(f - hz) < 2) then hits[#hits + 1] = string.format("+0x%X=%.0f", off, f) end
        end
        print("VehicleSpawner: Humvee copies of x/z: " .. table.concat(hits, " "))
        local ptrs = {}
        for off = 0, 0x40, 4 do ptrs[#ptrs + 1] = string.format("+0x%X=%08X", off, game.read32(vo + off) or 0) end
        print("VehicleSpawner: Humvee head: " .. table.concat(ptrs, " "))
    end
end

-- the vehicle object keeps a few more positions of its own that respawn and the physics leave at the hiding place
-- (+0x240, +0x384, +0x390 on every vehicle tried: where its sound plays and what decides when its parts are drawn).
-- Move every x, y, z triple inside the object that still sits within 15 m of the old spot.
local function shift_object_triples(o, ox, oy, oz, dx, dy, dz)
    local n, r = 0, 1500.0
    for off = 0, 0x4000 - 12, 4 do
        local y = game.readf(o + off + 4)
        if y and math.abs(y - oy) < r then
            local x, z = game.readf(o + off), game.readf(o + off + 8)
            if x and z and math.abs(x - ox) < r and math.abs(z - oz) < r then
                game.writef(o + off, x + dx); game.writef(o + off + 4, y + dy); game.writef(o + off + 8, z + dz)
                n = n + 1
            end
        end
    end
    return n
end

-- A vehicle's extra drawn pieces - wheels at +0x2AF8 (count +0x2AF4), plus +0x2AEC / +0x2AF0 (tracks, turret) - are
-- shown by the vehicle's own activation (SetActive 0x43BBB0 -> FUN_0043b8e0: clears flag 0x4 "hidden" at piece +0xC),
-- which also starts the engine sounds where the vehicle is. A called vehicle comes back through respawn, which marks
-- it active without that step, so its wheels / tracks stay hidden and it is silent (a save load runs the activation,
-- which is why the pieces came back then). Switching it off and on once it stands in its new place runs it.
local function parts_report(o)
    local n, hidden = game.read32(o + 0x2AF4), 0
    if n < 0 or n > 32 then n = 0 end
    local pieces = {}
    for i = 0, n - 1 do pieces[#pieces + 1] = game.read32(o + 0x2AF8 + 4 * i) end
    pieces[#pieces + 1] = game.read32(o + 0x2AEC)
    pieces[#pieces + 1] = game.read32(o + 0x2AF0)
    local total = 0
    for _, piece in ipairs(pieces) do
        if piece ~= 0 then
            total = total + 1
            if game.read32(piece + 0xC) & 4 ~= 0 then hidden = hidden + 1 end
        end
    end
    return string.format("%d of %d pieces hidden", hidden, total)
end

local function refresh_vehicle(v)
    local o = game.object(v.id)
    if o == 0 then return end
    local before = parts_report(o)
    game.deactivate(v.id)
    game.activate(v.id)
    print(string.format("VehicleSpawner: %s switched off and on: before %s, after %s", v.name, before, parts_report(o)))
end

-- Its physics are there a frame after it is switched on, at the old place: moved with it then, and looked at until it stands.
local function work_call(m)                             -- true = done with
    m.frames = m.frames - 1
    if m.frames > 0 then return end
    if game.call(API_IS_ACTIVE, m.v.id) == 0 then return true end   -- sent away meanwhile
    local x, y, z = game.position(m.v.id)
    local near = m.tries > 0 and x and (x - m.x) ^ 2 + (z - m.z) ^ 2 < 300 ^ 2 and math.abs(y - m.y) < 350
    if near and not m.stands then
        m.stands, m.frames = true, 90                   -- once more when it has come to rest
        refresh_vehicle(m.v)
        return
    end
    local alive = (game.readf(game.object(m.v.id) + 0x54) or 0) > 0
    if m.stands and (near or alive and y > m.y - 350) then   -- (driven off by then, perhaps)
        print(string.format("VehicleSpawner: %s (%d) stands at %.0f %.0f %.0f after %d moves, health %.0f", m.v.name, m.v.id, x, y, z, m.tries,
            game.readf(game.object(m.v.id) + 0x54) or 0))
        return true
    end
    if m.tries >= 5 or m.stands then
        print(string.format("[fail] VehicleSpawner: %s (%d) is at %.0f %.0f %.0f instead of %.0f %.0f %.0f", m.v.name, m.v.id, x or 0, y or 0, z or 0, m.x, m.y, m.z))
        turn_of(m.who)
        if player() and not others_in(m.v) and game.call(API_IS_IN_VEHICLE, player(), m.v.id) == 0 then
            game.deactivate(m.v.id)
            say("VS_NOROOM", "No room for the " .. m.v.name .. " here", 3)
        end
        return true
    end
    game.place_at(m.v.id, m.x, m.y, m.z, m.yaw)
    m.tries, m.frames = m.tries + 1, 3
end

local function do_pending_move(m)                       -- true = done with
    m.frames = m.frames - 1
    if m.frames > 0 then return end
    local ox, oy, oz = game.position(m.v.id)
    if not ox then return true end
    local dx, dy, dz = m.x - ox, m.y - oy, m.z - oz
    if dx * dx + dy * dy + dz * dz < 200 * 200 or m.tries >= 4 then
        if m.zone and game.set_zone then game.set_zone(m.v.id, m.zone, m.cell) end
        print(string.format("VehicleSpawner: %s settled at %.0f %.0f %.0f after %d moves", m.v.name, ox, oy, oz, m.tries))
        refresh_vehicle(m.v)
        return true
    end
    local own = shift_object_triples(game.object(m.v.id), ox, oy, oz, dx, dy, dz)
    print(string.format("VehicleSpawner: %s: %d of its own position copies moved", m.v.name, own))
    local n, regions, last = -1, 0, 0
    if game.shift_near then
        n, regions, last = game.shift_near(ox / 100, oy / 100, oz / 100, 6.0, dx / 100, dy / 100, dz / 100)
    end
    print(string.format("VehicleSpawner: %s physics move %d: %d values from %.0f %.0f %.0f (%d regions, last %08X)",
        m.v.name, m.tries + 1, n, ox, oy, oz, regions or 0, last or 0))
    -- the game filed it in the hiding place's zone when it switched on underground: refile it where it now is,
    -- or the ground there doesn't exist for it and it falls through
    if m.zone and game.set_zone then
        game.set_zone(m.v.id, m.zone, m.cell)
        local o = game.object(m.v.id)
        print(string.format("VehicleSpawner: %s zone %08X cell %08X (player's %08X %08X)", m.v.name,
            game.read32(o + 0x1C), game.read32(o + 0x20), m.zone, m.cell))
    end
    m.tries, m.frames = m.tries + 1, 2
end

-- --- trainer menu (needs game.overlay / box / label / key_down / cheat: DesertStormFix with movie.cpp's menu calls) ---
local VK = {open = 0x74, close = 0x08, up = 0x26, down = 0x28, left = 0x25, right = 0x27, enter = 0x0D, away = 0x2E}
-- A pad does the same (the plugin turns its buttons into these keys while a menu is open): Select + D-pad up opens, D-pad, A / Cross, B / Circle, X / Square.
local function key(what, else_) return game.key_name and game.key_name(what) or else_ end   -- (its name or picture, only for drawing)
local HINT = 480                                        -- frames the keys are shown at the start of a mission
local hint = 0
local CHEATS = {{"invulnerable", "Invulnerable"}, {"infinite_health", "Infinite health"},
                {"infinite_ammo", "Infinite ammo"}, {"enemy_ai", "Enemy AI"},
                {"shoot_moving", "Shoot while moving"}}
-- the driver's preferences, percent (game.tank_setting, kept by the plugin); row 0 of the page is its title
local TANK = {{"turret_speed", "Turret speed"}, {"turret_weight", "Turret weight"}, {"aim_speed", "Mouse speed"}, {"stick_speed", "Controller speed"},
              {"camera_follow", "Camera follow speed"}, {"camera_distance", "Camera distance"}, {"scope_zoom", "Scope zoom"},
              {"mouse_aim", "Mouse aim", switch = true}}    -- off: the game's own tank controls
local PAGES = {"VEHICLES", "CHEATS", "TANK", "MISSIONS"}
local SHOWN = 12                                        -- missions on the screen at once
local function new_menu()
    return {on = false, page = 1, cheat = 1, tank = 0, mission = 1, sure = false, state = {}, tick = 0, held = 0, selected = 1, keys = {}, quick = {}}
end
local menus = {[0] = new_menu(), new_menu()}
local menu = menus[0]
local function pages() return game.vehicle_hud and 4 or game.tank_setting and 3 or 2 end   -- older plugin: fewer

-- Goes to another mission the way the game does it at the end of one: the next level is named, then the mission is won.
local function go_to_mission(m)
    print("VehicleSpawner: on to " .. m[1])
    game.set_next_level(m[1])
    game.end_mission(2)
end
local vk_held = menu.keys
menu.quick = held

-- From here on everything is about player p (0 or 1): his menu, keys, chosen vehicle and soldier.
function turn_of(p)
    if p == who then return end
    menu.selected = selected
    who, menu = p, menus[p]
    held, vk_held, selected = menu.quick, menu.keys, menu.selected
end

-- "120 m" for a vehicle in play, "" for one still in its hiding place (those sit far below the map)
local function refresh_states()
    local p = player()
    local px, py, pz
    if p then px, py, pz = game.position(p) end
    for i, v in ipairs(POOL) do
        local text = ""
        if game.call(API_IS_ACTIVE, v.id) ~= 0 then
            local x, y, z = game.position(v.id)
            local o = game.object(v.id)
            if o ~= 0 and (game.readf(o + 0x54) or 1) <= 0 then
                text = "destroyed"
            elseif x and px and y > -40000 then
                text = string.format("%d m", math.floor(math.sqrt((x - px) ^ 2 + (y - py) ^ 2 + (z - pz) ^ 2) / 100 + 0.5))
            end
        end
        menu.state[i] = text
    end
end

local function can_edit() return game.edit_loadout end

local draw_box                                          -- the sandbox's, below
local function draw_menu()                              -- (changes nothing: each PC draws only its own player's)
    local mine = game.local_player and game.local_player() or 0
    local menu, selected = menus[mine], mine == who and selected or menus[mine].selected
    if not menu.on then return end
    local GOLD, WHITE, DIM = 0xFFFFC840, 0xFFFFFFFF, 0xFFA0A0A0
    local cap = game.label_width("M")                    -- about the height of a capital letter
    if cap <= 0 then return end
    local row, pad = cap * 2.3, cap * 1.2
    local rows = {}
    if menu.page == 1 then
        for i, v in ipairs(POOL) do rows[i] = {v.name, menu.state[i] or "", i == selected} end
    elseif menu.page == 3 then
        for i, t in ipairs(TANK) do local now = game.tank_setting(t[1], nil, mine)
            rows[i] = {t[2], t.switch and (now ~= 0 and "ON" or "OFF") or now .. " %", i == menu.tank}
        end
        rows[#rows + 1] = {"Reset all", "", menu.tank == #TANK + 1}
    elseif menu.page == 4 then
        local first = math.max(1, math.min(menu.mission - SHOWN // 2, #MISSIONS - SHOWN + 1))
        for i = first, math.min(first + SHOWN - 1, #MISSIONS) do
            local sel = i == menu.mission
            rows[#rows + 1] = {MISSIONS[i][2], sel and menu.sure and "sure?" or i == first and i > 1 and "..."
                or i == first + SHOWN - 1 and i < #MISSIONS and "..." or "", sel}
        end
    else
        for i, c in ipairs(CHEATS) do rows[i] = {c[2], game.cheat(c[1]) and "ON" or "OFF", i == menu.cheat} end
        if can_edit() then rows[#rows + 1] = {"Change loadout", key("loadout", ""), menu.cheat == #CHEATS + 1} end
    end
    local enter, pages_close = key("enter", "Enter"), "Left / Right page   " .. key("close", "F5") .. " close"
    local help = menu.page == 1 and {enter .. " call   " .. key("away", "B") .. " send away", pages_close}
        or menu.page == 2 and {enter .. (menu.cheat > #CHEATS and " open the squad screen" or " switch on / off"), pages_close}
        or menu.page == 4 and {enter .. (menu.sure and " again to leave this mission" or " go to this mission"), pages_close}
        or menu.tank == 0 and {"Down to choose", pages_close}
        or menu.tank > #TANK and {enter .. " all back to normal", "Up to the top for pages"}
        or TANK[menu.tank].switch and {enter .. " ON / OFF   OFF: the original tank controls", "Up to the top for pages"}
        or {"Left / Right change", "Up to the top for pages"}
    local w = -cap * 2                                    -- wide enough for the page names too
    for i = 1, pages() do w = w + game.label_width(PAGES[i]) + cap * 2 end
    for _, e in ipairs(rows) do w = math.max(w, game.label_width(e[1]) + cap * 3 + game.label_width("0000 m")) end
    for _, h in ipairs(help) do w = math.max(w, game.label_width(h)) end
    local half = game.screen()
    local x0, y0 = -half + 0.04, 0.12
    local x1 = x0 + w + pad * 2
    local y1 = y0 + row * (#rows + #help + 1) + pad * 2
    game.box(x0, y0, x1, y1, 0xC0101408)
    game.box(x0, y0, x1, y0 + row + pad * 0.5, 0xE0303820)
    local y = y0 + pad * 0.25 + row * 0.5 + cap * 0.5     -- baseline that centres capitals in a row
    local x = x0 + pad
    for i = 1, pages() do
        local name = PAGES[i]
        game.label(name, x, y, i == menu.page and GOLD or DIM)
        x = x + game.label_width(name) + cap * 2
    end
    y = y + row + pad * 0.5
    for _, e in ipairs(rows) do
        if e[3] then game.box(x0, y - row * 0.5 - cap * 0.5, x1, y + row * 0.5 - cap * 0.5, 0x60FFC840) end
        game.label(e[1], x0 + pad, y, e[3] and GOLD or WHITE)
        if e[2] ~= "" then game.label(e[2], x1 - pad - game.label_width(e[2]), y, e[3] and GOLD or DIM) end
        y = y + row
    end
    y = y + pad * 0.5
    for _, h in ipairs(help) do
        game.label(h, x0 + pad, y, DIM)
        y = y + row
    end
end

-- For a few seconds at the start of a mission: what opens what, for the keyboard or the pad, whichever this player uses.
local function draw_hint()
    local cap = game.label_width("M")
    if cap <= 0 then return end
    local lines, w = {}, 0
    for _, e in ipairs({{"open", "Trainer"}, {"camera", "Free camera"}, {"loadout", "Loadout"}}) do
        local k = game.key_name(e[1])
        if k then
            lines[#lines + 1] = k .. "   " .. e[2]
            w = math.max(w, game.label_width(lines[#lines]))
        end
    end
    local row, pad = cap * 2.3, cap * 0.8
    local x0, y0 = -game.screen() + 0.04, 0.12
    game.box(x0, y0, x0 + w + pad * 2, y0 + row * #lines + pad, 0x90101408)
    for i, t in ipairs(lines) do game.label(t, x0 + pad, y0 + pad * 0.5 + row * (i - 0.5) + cap * 0.5, 0xFFFFFFFF) end
end
local boxes                                             -- the sandbox's two (below)
local function draw_all()                               -- one of them at most: in the camera the trainer is closed
    local mine = game.local_player and game.local_player() or 0
    if hint > 0 and not menus[mine].on and not boxes[mine].was_flying then draw_hint() end
    if draw_box then draw_box() end
    draw_menu()
end
local function show_menus()
    local fly = boxes and (boxes[0].was_flying or boxes[1].was_flying)
    game.overlay((fly or hint > 0 or menus[0].on or menus[1].on) and draw_all or nil)
end
local function menu_open(on)
    menu.on = on
    menu.sure = false
    if game.pad_menu then game.pad_menu(who, on) end
    if on then refresh_states() end
    show_menus()
end

local function update_menu()
    if not game.overlay then return end                  -- older plugin: the quick keys still work
    local hit = {}
    for name, vk in pairs(VK) do                         -- read every frame, so a key held while opening isn't a press
        local down = game.key_down(vk, who)
        hit[name] = down and not vk_held[name]
        vk_held[name] = down
    end
    if hit.open then menu_open(not menu.on) return end
    if not menu.on then return end
    if hit.close then menu_open(false) return end
    menu.tick = menu.tick + 1
    if menu.tick % 15 == 0 then refresh_states() end
    local step, side = (hit.down and 1 or 0) - (hit.up and 1 or 0), (hit.right and 1 or 0) - (hit.left and 1 or 0)
    if menu.page == 3 and menu.tank > 0 then
        menu.tank = (menu.tank + step) % (#TANK + 2)
        local way = (vk_held.right and 1 or 0) - (vk_held.left and 1 or 0)   -- held: after a moment it runs on
        menu.held = way ~= 0 and menu.held + 1 or 0
        if side == 0 and menu.held > 25 and menu.held % 4 == 0 then side = way end
        local t = TANK[menu.tank]
        if t and t.switch then
            local now = game.tank_setting(t[1], nil, who)
            local new = hit.enter and 1 - now or hit.right and 1 or hit.left and 0 or now
            if new ~= now then game.tank_setting(t[1], new, who) end
        elseif t and side ~= 0 then game.tank_setting(t[1], game.tank_setting(t[1], nil, who) + side * 5, who) end
        if menu.tank == #TANK + 1 and hit.enter then game.tank_setting("", nil, who) end
        return
    end
    if side ~= 0 then menu.page = (menu.page - 1 + side) % pages() + 1 end
    if side ~= 0 or step ~= 0 then menu.sure = false end
    if menu.page == 3 then
        menu.tank = step % (#TANK + 2)
        return
    end
    if menu.page == 1 then
        if #POOL == 0 then return end
        if hit.away then send_away(POOL[selected]) end
        selected = (selected - 1 + step) % #POOL + 1
        if hit.enter then
            call_vehicle(POOL[selected])
            menu_open(false)                             -- closed: a second call would land on top of the first
        end
    elseif menu.page == 4 then
        menu.mission = (menu.mission - 1 + step) % #MISSIONS + 1
        if hit.enter then
            if menu.sure then
                menu_open(false)
                go_to_mission(MISSIONS[menu.mission])
            else
                menu.sure = true
            end
        end
    else
        menu.cheat = (menu.cheat - 1 + step) % (#CHEATS + (can_edit() and 1 or 0)) + 1
        if hit.enter and menu.cheat > #CHEATS then
            menu_open(false)
            game.edit_loadout(who)                          -- the squad screen (F7 opens it too)
        elseif hit.enter then
            local name = CHEATS[menu.cheat][1]
            game.cheat(name, not game.cheat(name))
        end
    end
end

-- --- sandbox: the free camera places soldiers and vehicles (needs game.camera_aim / place_at / seat, freecam.cpp) ---
-- Soldiers come from a hidden pool like the vehicles. The game's respawn (0x49C850) brings a man back whole at his spawn
-- point, dead or never used, so the pool only limits how many are on the map at once.
local API_SET_TEAM, API_GET_TEAM = 0xE0, 0xE4
local HEALTH, IN_VEHICLE, HANDS = 0x54, 0x267C, 0x26B0
local ENEMY, OURS = 1, 0
-- the seats an enemy crew takes (0 driver, then the guns): the campaign's own tanks and BMPs have the same
local CREW = {["M1 Abrams"] = {1, 2}, ["M2 Bradley"] = {1, 2}, ["T-72"] = {1, 2}, ["T-62"] = {1, 2}, ["BMP-1"] = {1}, ["BMP-2"] = {1},
              ["ZSU-23-4 (fixed gun)"] = {1}, ["Humvee"] = {1}, ["Humvee TOW"] = {1, 2}, ["Land Rover"] = {1, 2}}
-- Each player has his own; what is on the map (gone, tick, jobs, moving) is everybody's.
local function new_box() return {on = false, row = 1, crew = true, note = "", note_left = 0, was_flying = false, held = {}} end
boxes = {[0] = new_box(), new_box()}
local box = boxes[0]
local gone, tick = {}, 0                                -- since when somebody lies dead
local jobs = {}                                         -- things that take a few frames: {frames, function}
local BOX_KEYS = {open = 0x74, close = 0x08, up = 0x26, down = 0x28, left = 0x25, right = 0x27, enter = 0x0D, click = 0x01, remove = 0x2E}

local function later(frames, f)                         -- done for the player who asked
    local his = who
    jobs[#jobs + 1] = {frames, function() turn_of(his) box = boxes[his] f() end}
end
local function note(text) box.note, box.note_left = text, 180 print("Sandbox: " .. text) end
local function active(id) return game.call(API_IS_ACTIVE, id) ~= 0 end
local function alive(id) local o = game.object(id) return o ~= 0 and (game.readf(o + HEALTH) or 0) > 0 end

function enemy_in(v)
    local vo = game.object(v.id)
    if vo == 0 then return false end
    for _, m in ipairs(SOLDIERS) do
        if active(m.id) and alive(m.id) and game.read32(game.object(m.id) + IN_VEHICLE) == vo then return true end
    end
    return false
end

-- Online both PCs must see the same: noted here for all of them, never by whoever only looks (the menu's numbers call free() on one PC).
local function note_dead()
    for _, list in ipairs({ALL, SOLDIERS}) do
        for _, e in ipairs(list) do
            local used = active(e.id)
            local dead = used and not alive(e.id)
            if not dead then gone[e.id .. "x"] = nil
            elseif not gone[e.id .. "x"] then gone[e.id .. "x"] = tick end
            if list == SOLDIERS then game.keep_awake(e.id, used) end   -- (also right again after the two games were put in step)
        end
    end
end

-- one that isn't on the map; else the one that has been dead longest (3 s at least, not while he falls)
local function free(list, name)
    local best, count
    count = 0
    for _, e in ipairs(list) do
        if e.name == name and game.object(e.id) ~= 0 then
            local used = active(e.id)
            local dead = used and not alive(e.id)
            local since = dead and gone[e.id .. "x"]
            if not used or since and tick - since > 180 and (list ~= SOLDIERS or game.read32(game.object(e.id) + IN_VEHICLE) == 0) then
                count = count + 1
                local rank = used and since or -1
                if not best or rank < best[2] then best = {e, rank} end
            end
        end
    end
    return best and best[1], count
end

local function spawn_point(o, x, y, z, yaw, zone)
    game.writef(o + SPAWN_POS, x); game.writef(o + SPAWN_POS + 4, y); game.writef(o + SPAWN_POS + 8, z)
    game.writef(o + SPAWN_YAW, yaw % 360)
    game.write32(o + 0x214, zone)
    game.write32(o + 0x1F8, 0xFFFFFFFF); game.write32(o + 0x220, 0xFFFFFFFF)   -- no route
end

local function put_soldier(name, x, y, z, yaw, zone)
    local m = free(SOLDIERS, name)
    if not m then return nil end
    local o = game.object(m.id)
    gone[m.id .. "x"] = nil
    spawn_point(o, x, y + 5.0, z, yaw, zone)
    game.call(API_RESPAWN, m.id)
    game.activate(m.id)
    if (game.read32(o + IN_VEHICLE) or 0) ~= 0 then     -- he died in one and still counts as sitting there
        game.call(API_DISMOUNT, m.id)
        if game.unseat and game.read32(o + IN_VEHICLE) ~= 0 then game.unseat(m.id) end
        print(string.format("Sandbox: %d let out of his old vehicle: %s", m.id, tostring(game.read32(o + IN_VEHICLE) == 0)))
    end
    local there = game.place_at(m.id, x, y, z)
    game.keep_awake(m.id, true)                         -- far from the squad he'd sleep
    later(3, function()
        if active(m.id) and alive(m.id) and game.read32(o + HANDS) == 0 then
            game.kit(m.id, {[m.slot] = m.gun, lock = false})   -- his gun lies where he fell
            print(string.format("Sandbox: %s %d armed again: %s", name, m.id, tostring(game.read32(o + HANDS) ~= 0)))
        end
    end)
    print(string.format("Sandbox: %s %d at %.0f %.0f %.0f, zone %08X, placed %s, health %s, gun %08X", name, m.id, x, y, z, zone,
        tostring(there), tostring(game.readf(o + HEALTH)), game.read32(o + HANDS) or 0))
    return m
end

local function crew_up(v, yaw, zone)
    local x, y, z = game.position(v.id)
    if not x then return end
    local r, sat = math.rad(yaw + 90), 0
    local seats = CREW[v.name] or {}
    game.call(API_SET_TEAM, v.id, ENEMY)
    for i, seat in ipairs(seats) do
        local m = put_soldier("Rifleman", x + math.sin(r) * (350 + 100 * i), y, z + math.cos(r) * (350 + 100 * i), yaw, zone)
        if not m then
            note("No soldiers left for the " .. v.name)
            break
        end
        local tries = 0
        local function sit()                            -- the game refuses while he still falls or gets up: again, for 4 s
            if not active(v.id) or not alive(v.id) or not active(m.id) or not alive(m.id) then return end
            tries = tries + 1
            local ok = game.seat(m.id, v.id, seat)
            if not ok and tries < 24 then later(10, sit) return end
            print(string.format("Sandbox: %d into %s (%d) seat %d: %s after %d tries", m.id, v.name, v.id, seat, tostring(ok), tries))
            if not ok then note("A crewman couldn't get into the " .. v.name) end
        end
        later(2, sit)
    end
end

local moving = nil                                      -- the vehicle being put down (who: by whom)
local function put_vehicle(name, x, y, z, yaw, zone, crew)
    local v = free(ALL, name)
    if not v then return nil end
    if occupied(v, x, z) or game.vehicle_near and game.vehicle_near(v.id, x, z) then return nil, "Another vehicle is in the way there" end   -- (one inside the other can end the game: MathEngine)
    local o = game.object(v.id)
    gone[v.id .. "x"] = nil
    game.call(API_SET_TEAM, v.id, OURS)
    spawn_point(o, x, y + 60.0, z, yaw, zone)
    if game.mend then game.mend(v.id) end
    game.call(API_RESPAWN, v.id)
    game.activate(v.id)
    game.place_at(v.id, x, y, z, yaw)                   -- (at once, as in put_down)
    moving = {v = v, x = x, y = y, z = z, yaw = yaw, zone = zone, crew = crew, frames = 1, tries = 0, who = who}
    return v
end

-- As in do_pending_move: its physics start at the hiding place and drag it back there until they are moved too.
local function move_vehicle()
    local m = moving
    m.frames = m.frames - 1
    if m.frames > 0 then return end
    turn_of(m.who)
    box = boxes[who]
    local x, y, z = game.position(m.v.id)
    if m.tries > 0 and x and (x - m.x) ^ 2 + (z - m.z) ^ 2 < 400 ^ 2 and math.abs(y - m.y) < 600 then
        moving = nil
        print(string.format("Sandbox: %s (%d) stands at %.0f %.0f %.0f after %d moves", m.v.name, m.v.id, x, y, z, m.tries))
        refresh_vehicle(m.v)
        if m.crew then later(3, function() crew_up(m.v, m.yaw, m.zone) end) end
        return
    end
    if m.tries >= 5 then
        moving = nil
        game.deactivate(m.v.id)
        note("No room for the " .. m.v.name .. " there")
        return
    end
    local ok = game.place_at(m.v.id, m.x, m.y, m.z, m.yaw)
    m.tries, m.frames = m.tries + 1, 3
    print(string.format("Sandbox: %s move %d: %s", m.v.name, m.tries, tostring(ok)))
end

local function player_in(v)
    local p = player()
    return p and game.call(API_IS_IN_VEHICLE, p, v.id) ~= 0 or others_in(v)
end

local function remove_soldier(m)
    if (game.read32(game.object(m.id) + IN_VEHICLE) or 0) ~= 0 then game.call(API_DISMOUNT, m.id) end
    game.keep_awake(m.id, false)
    game.deactivate(m.id)
end

local function remove_vehicle(v)
    if player_in(v) or moving and moving.v == v then return false end
    local o = game.object(v.id)
    for _, m in ipairs(SOLDIERS) do
        if active(m.id) and game.read32(game.object(m.id) + IN_VEHICLE) == o then remove_soldier(m) end
    end
    game.call(API_SET_TEAM, v.id, OURS)
    game.deactivate(v.id)
    return true
end

local function remove_at(x, y, z)
    local best, near = nil, 600.0 ^ 2
    for _, list in ipairs({SOLDIERS, ALL}) do
        for _, e in ipairs(list) do
            if active(e.id) and (list == ALL or game.read32(game.object(e.id) + IN_VEHICLE) == 0) then
                local ex, ey, ez = game.position(e.id)
                local d = ex and (ex - x) ^ 2 + (ey - y) ^ 2 + (ez - z) ^ 2
                if d and d < near then best, near = {e, list}, d end
            end
        end
    end
    if not best then note("Nothing of yours there") return end
    if best[2] == SOLDIERS then remove_soldier(best[1])
    elseif not remove_vehicle(best[1]) then note(others_in(best[1]) and "The other player is in that one" or "You're in that one") return end
    note(best[1].name .. " removed")
end

local function clear_all()
    local n = 0
    for _, v in ipairs(ALL) do
        if active(v.id) and remove_vehicle(v) then n = n + 1 end
    end
    for _, m in ipairs(SOLDIERS) do
        if active(m.id) then remove_soldier(m) n = n + 1 end
    end
    note(n .. " removed")
end

local BOX_ROWS = {}                                     -- {kind, name}
for _, list in ipairs({SOLDIERS, POOL}) do
    local seen = {}
    for _, e in ipairs(list) do
        if not seen[e.name] then BOX_ROWS[#BOX_ROWS + 1] = {list == POOL and "vehicle" or "soldier", e.name} end
        seen[e.name] = true
    end
end
BOX_ROWS[#BOX_ROWS + 1] = {"clear", "Remove everything"}

local function place_chosen()
    local row = BOX_ROWS[box.row]
    if row[1] == "clear" then clear_all() return end
    if moving then return end
    local x, y, z, yaw, zone = game.camera_aim(who)
    if not x then note("Point at the ground") return end
    if row[1] == "soldier" then
        note(put_soldier(row[2], x, y, z, yaw, zone) and row[2] .. " placed" or "All of those are on the map already")
    else
        local v, why = put_vehicle(row[2], x, y, z, yaw, zone, box.crew and CREW[row[2]] ~= nil)
        note(v and row[2] .. " placed" or why or "All of those are on the map already")
    end
end

function draw_box()
    local box = boxes[game.local_player and game.local_player() or 0]
    if not box.was_flying then return end
    local GOLD, WHITE, DIM = 0xFFFFC840, 0xFFFFFFFF, 0xFFA0A0A0
    local cap = game.label_width("M")
    if cap <= 0 then return end
    local x0, y0 = -game.screen() + 0.04, 0.12
    if not box.on then
        game.label(key("open", "F5") .. "  Sandbox", x0, y0, WHITE)
        return
    end
    local row, pad = cap * 2.3, cap * 1.2
    local rows = {}
    local first = math.max(1, math.min(box.row - SHOWN // 2, #BOX_ROWS - SHOWN + 1))
    for i = first, math.min(first + SHOWN - 1, #BOX_ROWS) do
        local e, right = BOX_ROWS[i], ""
        if e[1] ~= "clear" then
            local _, n = free(e[1] == "soldier" and SOLDIERS or ALL, e[2])
            right = tostring(n)
        end
        rows[#rows + 1] = {e[2], right, i == box.row}
    end
    local place_help = key("enter", "Enter") .. (key("enter", "Enter") == "Enter" and " or click place   " or " place   ") .. key("remove", "Delete") .. " remove"
    local help = {"Vehicle crew: " .. (box.crew and "ENEMY" or "NONE") .. "   (Left / Right)", place_help,
                  box.note_left > 0 and box.note or key("close", "F5") .. " close"}
    local w = game.label_width(place_help)
    for _, e in ipairs(rows) do w = math.max(w, game.label_width(e[1]) + cap * 6) end
    for _, h in ipairs(help) do w = math.max(w, game.label_width(h)) end
    local x1 = x0 + w + pad * 2
    local y = y0 + pad * 0.25 + row * 0.5 + cap * 0.5
    game.box(x0, y0, x1, y0 + row * (#rows + #help + 1) + pad * 2, 0xC0101408)
    game.box(x0, y0, x1, y0 + row + pad * 0.5, 0xE0303820)
    game.label("SANDBOX", x0 + pad, y, GOLD)
    y = y + row + pad * 0.5
    for _, e in ipairs(rows) do
        if e[3] then game.box(x0, y - row * 0.5 - cap * 0.5, x1, y + row * 0.5 - cap * 0.5, 0x60FFC840) end
        game.label(e[1], x0 + pad, y, e[3] and GOLD or WHITE)
        if e[2] ~= "" then game.label(e[2], x1 - pad - game.label_width(e[2]), y, e[3] and GOLD or DIM) end
        y = y + row
    end
    y = y + pad * 0.5
    for i, h in ipairs(help) do
        game.label(h, x0 + pad, y, i == 3 and box.note_left > 0 and GOLD or DIM)
        y = y + row
    end
end

-- What goes on by itself, whoever began it: once a frame.
local function run_sandbox()
    if #SOLDIERS == 0 or not game.place_at then return end
    tick = tick + 1
    for i = 0, 1 do
        if boxes[i].note_left > 0 then boxes[i].note_left = boxes[i].note_left - 1 end
    end
    if tick % 15 == 0 then note_dead() end
    if moving then move_vehicle() end
    local due = {}
    for i = #jobs, 1, -1 do
        jobs[i][1] = jobs[i][1] - 1
        if jobs[i][1] <= 0 then table.insert(due, 1, table.remove(jobs, i)) end
    end
    for _, j in ipairs(due) do j[2]() end
    if tick % 30 == 0 then                              -- its crew is dead: nobody's enemy any more
        for _, v in ipairs(ALL) do
            if active(v.id) and game.call(API_GET_TEAM, v.id) == ENEMY and not (moving and moving.v == v) and #jobs == 0 and not enemy_in(v) then
                game.call(API_SET_TEAM, v.id, OURS)
            end
        end
    end
end

-- The menu of the player whose turn it is; true while he flies the camera.
local function update_box()
    if #SOLDIERS == 0 or not game.place_at then return false end
    box = boxes[who]
    local now = flying()
    if now ~= box.was_flying then
        box.was_flying = now
        box.on = false
        if now and menu.on then menu_open(false) else show_menus() end
        if game.pad_menu then game.pad_menu(who, false) end
        for _, vk in pairs(BOX_KEYS) do box.held[vk] = true end   -- a key held on the way in isn't a press
    end
    if not now then return false end
    local hit = {}
    for name, vk in pairs(BOX_KEYS) do
        local down = game.key_down(vk, who)
        hit[name] = down and not box.held[vk]
        box.held[vk] = down
        if name ~= "click" and name ~= "remove" then vk_held[name] = down end   -- so the other menu doesn't see it either
    end
    if hit.open then
        box.on = not box.on
        if game.pad_menu then game.pad_menu(who, box.on) end
        return true
    end
    if not box.on then return true end
    if hit.close then
        box.on = false
        if game.pad_menu then game.pad_menu(who, false) end
        return true
    end
    box.row = (box.row - 1 + (hit.down and 1 or 0) - (hit.up and 1 or 0)) % #BOX_ROWS + 1
    if hit.left or hit.right then box.crew = not box.crew end
    if hit.remove then
        local x, y, z = game.camera_aim(who)
        if x then remove_at(x, y, z) end
    elseif hit.enter or hit.click and BOX_ROWS[box.row][1] ~= "clear" then
        place_chosen()
    end
    return true
end

local function quick_keys()
    if #POOL == 0 then return end
    if pressed(KEY_NEXT) then
        selected = selected % #POOL + 1
        say("VS_SEL_" .. selected, "Vehicle: " .. POOL[selected].name .. "   (L call, B send away)", 3)
    end
    if pressed(KEY_CALL) then call_vehicle(POOL[selected]) end
    if pressed(KEY_AWAY) then send_away(POOL[selected]) end
    if pressed(KEY_ENTER) then
        local p, v = player(), POOL[selected]
        if p and game.call(API_IS_ACTIVE, v.id) ~= 0 then
            game.call(API_MOUNT, p, v.id)
            print(string.format("VehicleSpawner: mount %s (%d) -> in vehicle %s", v.name, v.id,
                tostring(game.call(API_IS_IN_VEHICLE, p, v.id))))
        else
            say("VS_NOTHERE", "Call the " .. v.name .. " first (L)", 2)
        end
    end
end

function update()
    turn_of(0)
    if hint > 0 and not game.cutscene() then
        hint = hint - 1
        if hint == 0 then show_menus() end
    end
    run_sandbox()
    turn_of(0)
    for i = #calls, 1, -1 do
        if work_call(calls[i]) then table.remove(calls, i) end
    end
    turn_of(0)
    if #pending_moves > 0 then
        for i = #pending_moves, 1, -1 do
            if do_pending_move(pending_moves[i]) then table.remove(pending_moves, i) end
        end
    else
        keep_boardable()
    end
    if watch then
        watch[2] = watch[2] - 1
        if watch[2] % 20 == 0 or watch[2] == 118 then report(watch[1], "watch " .. (120 - watch[2])) end
        if watch[2] <= 0 then watch = nil end
    end
    if selftest_step then
        for _, e in ipairs(selftest_step) do report(e[1], "next frame") end
        selftest_step = nil
    end
    if pending then place(pending); pending = nil end
    for p = players() - 1, 0, -1 do                     -- (ends with player 1: the rest of the script is his)
        turn_of(p)
        if not update_box() then                        -- (else the camera has the keys)
            update_menu()
            quick_keys()
        end
    end
end

function on_message(id, a, b)
    if id == game.EVENT.START then
        game.timer(9001, 3.0)
    elseif id == game.EVENT.TIMER and a == 9001 then
        if game.key_name and game.overlay then
            hint = HINT
            show_menus()
            for p = 0, 1 do game.pad_menu(p, menus[p].on) end   -- (from here on the pad's buttons work the menus)
        else
            game.popup(game.overlay and "Press F5 for the trainer menu" or "Spawner: K choose, L call, B send away", 6)
        end
        if SELFTEST then selftest() end
    elseif id == game.EVENT.MOUNT_QUERY then
        if in_pool[b] then return true end   -- our vehicles can always be boarded
    end
end

-- --- mission 6: the two pilots come to the helicopter ---
-- The mission ends only when the co-pilot (82) is within 10 m of the landed helicopter (0). It sends him there once; whatever stops him,
-- it waits for ever. The other one (83) lies in a pose the game has no way out of. Here: up and sent again every 4 s while he gets no
-- nearer, after 20 s without any progress he is put next to the helicopter. Counts frames, so both PCs of an online game do the same.
do
    local PILOTS, HELICOPTER, NEAR = {82, 83}, 0, 700.0
    local API_IS_DEAD, API_GO_TO, API_STAND, API_STICK, API_ANIMATION = 0x100, 0x128, 0x20C, 0x1DC, 0x52C
    local inner_update, inner_message, landed, state = update, on_message, false, {}
    function on_message(id, a, b, ...)
        if id == game.EVENT.WAYPOINT and a == HELICOPTER and b == 1 then landed, state = true, {} end
        return inner_message(id, a, b, ...)
    end
    local function distance(id)
        local x, y, z = game.position(id)
        local a, b, c = game.position(HELICOPTER)
        if not x or not a then return nil end
        return math.sqrt((x - a) ^ 2 + (z - c) ^ 2), a, b, c
    end
    local function look_after(id)
        local far, x, y, z = distance(id)
        if not far or far <= NEAR or game.call(API_IS_DEAD, id) ~= 0 then state[id] = nil return end
        local s = state[id]
        if not s then s = {best = far, still = 0, tries = 0} state[id] = s return end
        if far < s.best - 50 then s.best, s.still = far, 0 return end
        s.still = s.still + 1
        if s.still % 4 ~= 0 then return end
        s.tries = s.tries + 1
        if s.tries >= 5 then
            local side = id == PILOTS[1] and 350 or -350
            print(string.format("Pilots: %d gets no nearer (%.0f), put next to the helicopter: %s", id, far, tostring(game.place_at and game.place_at(id, x + side, y, z + 350, 0))))
            state[id] = nil
            return
        end
        print(string.format("Pilots: %d gets no nearer (%.0f, pose %X, order %d), sent again", id, far, game.read32(game.object(id) + 0x2674) or 0, game.read32(game.object(id) + 0x2378) or 0))
        game.call(API_ANIMATION, id, 0)                   -- out of whatever pose he is in
        game.call(API_STICK, id, 0)
        game.call(API_GO_TO, id, x, y, z)
        game.call(API_STAND, id)
    end
    local frame = 0
    function update()
        inner_update()
        if not landed then return end
        frame = frame + 1
        if frame % 60 ~= 0 then return end
        for _, id in ipairs(PILOTS) do look_after(id) end
    end
end
