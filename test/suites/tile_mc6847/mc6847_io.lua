-- A flat 64K and, for the SPC-1000, video memory in I/O space: out (c),a with
-- bc = the address (0..$17FF). The model's own controls are at $FFnn so they
-- cannot be mistaken for video addresses: out ($FF83) forgets the video memory.
local ram = {}
for i = 1, 0x10000 do ram[i] = 0 end
local vio = {}

function memory_read(addr, _type, _cycles) return ram[addr + 1] or 0 end
function memory_write(addr, value, _type, _cycles) ram[addr + 1] = value; return 0 end

function io_out(port, value)
    port = port & 0xffff
    if port == 0xff83 then vio = {}; return 0 end
    vio[port] = value
    return 0
end

function io_in(port) return vio[port & 0xffff] or 0 end

function memory_has_banks() return false end
function memory_bank_store(_bank, _offset, _value) return -1 end
function memory_banked_pc(_pc) return nil end
function memory_banked_caller(_saved, _ret) return nil end
function memory_reset_paging() end
function memory_mmu_text() return "MC6847 I/O test model" end
