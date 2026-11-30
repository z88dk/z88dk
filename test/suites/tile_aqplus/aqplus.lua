-- A flat 64K and the Aquarius+'s video RAM (page 20, 16K): port $F2 selects the
-- page seen in $8000-$BFFF (20 = the video RAM, anything else = the RAM).
local ram = {}
for i = 1, 0x10000 do ram[i] = 0 end
local vram = {}
for i = 1, 0x4000 do vram[i] = 0 end
local bank2 = 0

function memory_read(addr, _type, _cycles)
    if bank2 == 20 and addr >= 0x8000 and addr < 0xc000 then return vram[addr - 0x8000 + 1] end
    return ram[addr + 1] or 0
end

function memory_write(addr, value, _type, _cycles)
    if bank2 == 20 and addr >= 0x8000 and addr < 0xc000 then vram[addr - 0x8000 + 1] = value; return 0 end
    ram[addr + 1] = value
    return 0
end

function io_out(port, value)
    if (port & 0xff) == 0xf2 then bank2 = value; return 0 end
    return -1
end

function io_in(port)
    if (port & 0xff) == 0xf2 then return bank2 end
    return nil
end

function memory_has_banks() return false end
function memory_bank_store(_bank, _offset, _value) return -1 end
function memory_banked_pc(_pc) return nil end
function memory_banked_caller(_saved, _ret) return nil end
function memory_reset_paging() bank2 = 0 end
function memory_mmu_text() return "Aquarius+ video RAM test model" end
