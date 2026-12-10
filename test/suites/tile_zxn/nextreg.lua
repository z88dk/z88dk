-- A flat 64K and the next registers: out ($243B) selects, in/out ($253B) read and
-- write the selected one. Registers read as 0 until written.
local ram = {}
for i = 1, 0x10000 do ram[i] = 0 end
local regs, sel = {}, 0

function memory_read(addr, _type, _cycles) return ram[addr + 1] or 0 end
function memory_write(addr, value, _type, _cycles) ram[addr + 1] = value; return 0 end

function io_out(port, value)
    port = port & 0xffff
    if port == 0x243b then sel = value; return 0 end
    if port == 0x253b then regs[sel] = value; return 0 end
    return -1
end

function io_in(port)
    port = port & 0xffff
    if port == 0x253b then return regs[sel] or 0 end
    return nil
end

function memory_has_banks() return false end
function memory_bank_store(_bank, _offset, _value) return -1 end
function memory_banked_pc(_pc) return nil end
function memory_banked_caller(_saved, _ret) return nil end
function memory_reset_paging() end
function memory_mmu_text() return "next registers test model" end
