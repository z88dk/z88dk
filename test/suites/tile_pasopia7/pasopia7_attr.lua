-- ticks' Pasopia 7 model, plus a way for a test to see the attribute plane, which the CPU
-- cannot read: out ($F8) and out ($F9) set a video RAM address (low, high byte), in ($FA)
-- reads the attribute byte there (plane 3 of the video RAM, $C000 up).
dofile((os.getenv("ZCCCFG") or "") .. "/../ticks/memory/pasopia7.lua")
local lo, hi = 0, 0
function Pasopia.io_out(port, value)
    if port == 0xf8 then lo = value; return 0 end
    if port == 0xf9 then hi = value; return 0 end
    return nil
end
function Pasopia.io_in(port)
    if port == 0xfa then return Pasopia.vram(0xc000 + (hi << 8) + lo) end
    return nil
end
