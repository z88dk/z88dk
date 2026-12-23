-- Log "<low byte of port> <value>" for every OUT write to port 0xD0 or 0xD1, to the path in PORTSTORE_IO_LOG.
-- gbz80 has no OUT: ldh (0xD0),a stores at 0xFFD0, which is logged as port 0xD0.
local out = assert(io.open(os.getenv("PORTSTORE_IO_LOG"), "w"))

function io_out(port, value, cycles)
    local p = port & 0xff
    if p == 0xd0 or p == 0xd1 then out:write(string.format("%d %d\n", p, value)); out:flush() end
    return -1
end

function memory_write(addr, value, kind, cycles)
    if addr == 0xffd0 then out:write(string.format("%d %d\n", 0xd0, value)); out:flush() end
    return -1
end
