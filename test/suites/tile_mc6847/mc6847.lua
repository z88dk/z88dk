-- A flat 64K for the MC6847 tile tests, with what the machines add:
--   MC-1000: port $80 bit 0 gives the video RAM ($8000 up) to the chip; a write
--            there with the chip owning it is lost and counted.
--   SPC-1000: video is in I/O space: out (c),a with bc = the address.
-- in ($80) reads the count of lost writes, in ($81) the last value written to $80.
local ram = {}
for i = 1, 0x10000 do ram[i] = 0 end
local vio = {}
local p80, p80_set, lost, outs80 = 0, false, 0, 0

function memory_read(addr, _type, _cycles)
    return ram[addr + 1] or 0
end

function memory_write(addr, value, _type, _cycles)
    if p80_set and (p80 & 1) == 1 and addr >= 0x8000 and addr < 0xa000 then
        lost = lost + 1
        return 0
    end
    ram[addr + 1] = value
    return 0
end

function io_out(port, value)
    if (port & 0xff) == 0x80 then
        p80, p80_set = value, true
        outs80 = outs80 + 1
        return 0
    end
    if (port & 0xff) == 0x81 then p80_set = false; lost = 0; outs80 = 0; return 0 end
    if (port & 0xff) == 0x83 then vio = {}; return 0 end
    vio[port & 0xffff] = value
    return 0
end

function io_in(port)
    local p = port & 0xff
    if p == 0x80 then return lost & 0xff end
    if p == 0x81 then return p80 end
    if p == 0x82 then return outs80 & 0xff end
    return vio[port & 0xffff] or 0
end

function memory_has_banks() return false end
function memory_bank_store(_bank, _offset, _value) return -1 end
function memory_banked_pc(_pc) return nil end
function memory_banked_caller(_saved, _ret) return nil end
function memory_reset_paging() end
function memory_mmu_text() return "MC6847 test model" end
