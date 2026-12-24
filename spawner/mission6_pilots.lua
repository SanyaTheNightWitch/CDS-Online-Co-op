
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
