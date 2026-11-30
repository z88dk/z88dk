-- ticks' MZ-800 model with RAM mapped at $0000 and $E000, as the crt leaves it
-- (OUT ($E0) and OUT ($E1)), so a +test program can run in it.
dofile((os.getenv("ZCCCFG") or "") .. "/../ticks/memory/mz800.lua")
io_out(0xe0, 0)
io_out(0xe1, 0)
