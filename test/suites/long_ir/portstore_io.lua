-- Log the value of every OUT write to the path in PORTSTORE_IO_LOG.
local out = assert(io.open(os.getenv("PORTSTORE_IO_LOG"), "w"))

function io_out(port, value, cycles)
    if (port & 0xff) == 0xd0 then out:write(string.format("%d\n", value)); out:flush() end
    return -1
end
