
-- --- mission 1: the helicopter that takes off near the prison flies away for good ---
-- The mission starts it (302) and never takes it away: at the end of its route, at the edge of the map, it hovered there for the rest of the
-- mission (so in the original game). Here it is taken out of play once it is there. Counts frames, so both PCs of an online game do the same.
do
    local HELICOPTER, END = 302, 70500.0                  -- its last waypoint, HIND_01_8, is at z 70993; the rest of the route stays below 66700
    local inner_update, frame = update, 0
    function update()
        inner_update()
        frame = frame + 1
        if frame % 60 ~= 0 then return end
        local o = game.object(HELICOPTER)
        if not o or o == 0 or (game.read32(o + 0xC) or 0) % 2 == 0 then return end
        local x, y, z = game.position(HELICOPTER)
        if not z or z < END then return end
        print(string.format("Helicopter: at the end of its route (%.0f %.0f %.0f), taken away", x, y, z))
        game.deactivate(HELICOPTER)
    end
end
