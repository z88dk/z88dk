-- The device of gen.py's programs, for z88dk-ticks -lua: 32 bytes at 0xE000, and port
-- 0x40, which is byte 16. A read gives the next value of that byte's own sequence, and a
-- write goes into its hash, so an access that is lost, joined or repeated shows in the
-- result. The counts of reads are at 0xE040 and the hashes at 0xE060. dev_rd() and
-- dev_wr() in gen.py do the same on the host.
local BASE, SIZE = 0xE000, 32
local reads, hash = {}, {}
for i = 0, SIZE - 1 do reads[i] = 0; hash[i] = 0 end

local function read(i)
    local n = reads[i]
    reads[i] = (n + 1) & 0xff
    return (n * 73 + i * 31 + 17) & 0xff ~ (n >> 2)
end

local function write(i, value)
    hash[i] = (hash[i] * 7 + value + 1) & 0xff
end

function memory_read(addr, kind, _cycles)
    if addr < BASE or addr >= BASE + 0x80 or kind == ticks.MEM_TYPE_INST then return nil end
    local i = addr - BASE
    if i < SIZE then return read(i) end
    if i >= 0x40 and i < 0x40 + SIZE then return reads[i - 0x40] end
    if i >= 0x60 and i < 0x60 + SIZE then return hash[i - 0x60] end
end

function memory_write(addr, value, _kind, _cycles)
    if addr < BASE or addr >= BASE + SIZE then return -1 end
    write(addr - BASE, value)
    return 0
end

function io_in(port)
    if port & 0xff == 0x40 then return read(16) end
end

function io_out(port, value)
    if port & 0xff == 0x40 then write(16, value); return 0 end
    return -1
end
