-- Sony SMC-777 Lua-owned memory model for z88dk-ticks: 64 KB of flat RAM and the 32 KB of graphics RAM behind the I/O ports.
-- A port $80-$FF (IN or OUT with C) reads or writes the graphics RAM byte at ((C & $7F) << 8) | B (320x200 4bpp: the left pixel in the high
-- nibble, 160 bytes a pixel row; pixel row y of a text row r is at (y mod 8) * $1000 + r * 160). Other ports are only logged.
--
-- Environment:
--   SMC777_OUTDIR  where files go (default .)
-- A program exports the graphics RAM with OUT ($7E),1: vram.bin (32768 bytes), and the other ports written to ports.txt with OUT ($7E),2.
local ram, vram = {}, {}
for i = 1, 0x10000 do ram[i] = 0 end
for i = 1, 0x8000 do vram[i] = 0 end
local ports = {}
local OUTDIR = os.getenv("SMC777_OUTDIR") or "."
local vram_reads, vram_writes = 0, 0

local function export(name, data)
    local f = assert(io.open(OUTDIR .. "/" .. name, "wb"))
    local chunk = {}
    for _, b in ipairs(data) do
        chunk[#chunk + 1] = string.char(b)
        if #chunk == 1024 then f:write(table.concat(chunk)); chunk = {} end
    end
    if #chunk > 0 then f:write(table.concat(chunk)) end
    f:close()
end

function memory_read(addr, _type, _cycles) return ram[addr + 1] or 0 end

function memory_write(addr, value, _type, _cycles)
    ram[addr + 1] = value
    return 0
end

local function vaddr(addr) return (((addr & 0x7f) << 8) | ((addr >> 8) & 0xff)) + 1 end

function io_in(addr)
    if addr & 0x80 ~= 0 then
        vram_reads = vram_reads + 1
        return vram[vaddr(addr)]
    end
    return nil
end

function io_out(addr, value)
    value = value & 0xff
    if addr & 0x80 ~= 0 then
        vram[vaddr(addr)] = value
        vram_writes = vram_writes + 1
        return 0
    end
    local port = addr & 0xff
    if port == 0x7e and value == 1 then
        export("vram.bin", vram)
    elseif port == 0x7e and value == 2 then
        local f = assert(io.open(OUTDIR .. "/ports.txt", "w"))
        f:write(string.format("vram_reads=%d\nvram_writes=%d\n", vram_reads, vram_writes))
        for _, item in ipairs(ports) do f:write(string.format("%d %d\n", item[1], item[2])) end
        f:close()
    else
        ports[#ports + 1] = { port, value }
    end
    return 0
end

function memory_mmu_text() return "SMC-777 (all RAM)" end
function memory_has_banks() return false end
function memory_bank_store(_bank, _offset, _value) return -1 end
function memory_banked_pc(_pc) return nil end
function memory_banked_caller(_saved, _ret) return nil end
function memory_reset_paging() end
