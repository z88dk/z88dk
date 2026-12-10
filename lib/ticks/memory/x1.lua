-- Sharp X1 Lua-owned memory model for z88dk-ticks: 64 KB of flat RAM and the three planes of graphics RAM behind the I/O ports.
-- A port address of $4000-$FFFF (OUT (C),A or IN A,(C) with BC the address) is a byte of the planes: $4000-$7FFF blue, $8000-$BFFF red,
-- $C000-$FFFF green (the 40 column mode, 320x200: pixel row y of the character row r is at (y mod 8) * $800 + r * 40 + the column in each).
-- Other ports are only logged.
--
-- Environment:
--   X1_OUTDIR  where files go (default .)
--   X1_SNAP    "cycles,...": write planes-<n>.bin (the three planes) at the first memory access after each
--   X1_STACK   "addr": note the lowest RAM address written at or above addr (a program's stack, below the top of memory), written to stack.txt with each snapshot
--   X1_POKE    "cycles:addr:value,...": store a byte in RAM at the first memory access after that many cycles (a key for a program that polls its own variable)
-- The vertical blank (port $1A01 bit 7) is set for the last 8% of every 66,667 cycles.
-- A program exports the planes with OUT ($7E),1: planes.bin (the three planes of 16384 bytes, blue first), and the other ports written to
-- ports.txt with OUT ($7E),2.
local ram, vram = {}, {}
for i = 1, 0x10000 do ram[i] = 0 end
for i = 1, 0xC000 do vram[i] = 0 end
local ports = {}
local OUTDIR = os.getenv("X1_OUTDIR") or "."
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

local now = 0
local snaps, snap_next, snap_n = {}, 1, 0
for c in (os.getenv("X1_SNAP") or ""):gmatch("(%d+)") do snaps[#snaps + 1] = tonumber(c) end
local stack_floor = tonumber(os.getenv("X1_STACK") or "")
local stack_low = 0x10000
local pokes, poke_next = {}, 1
for c, a, v in (os.getenv("X1_POKE") or ""):gmatch("(%d+):(%d+):(%d+)") do pokes[#pokes + 1] = { tonumber(c), tonumber(a), tonumber(v) } end

local function tick(cycles)
    now = cycles
    if snap_next <= #snaps and cycles >= snaps[snap_next] then
        snap_n = snap_n + 1
        snap_next = snap_next + 1
        export(string.format("planes-%d.bin", snap_n), vram)
        if stack_floor then
            local f = assert(io.open(OUTDIR .. "/stack.txt", "w"))
            f:write(string.format("%d\n", stack_low))
            f:close()
        end
    end
    while poke_next <= #pokes and cycles >= pokes[poke_next][1] do
        ram[pokes[poke_next][2] + 1] = pokes[poke_next][3]
        poke_next = poke_next + 1
    end
end

function memory_read(addr, _type, cycles)
    tick(cycles)
    return ram[addr + 1] or 0
end

function memory_write(addr, value, _type, cycles)
    tick(cycles)
    if stack_floor and addr >= stack_floor and addr < stack_low then stack_low = addr end
    ram[addr + 1] = value
    return 0
end

function io_in(addr)
    if addr == 0x1a01 then return (now % 66667) >= 61334 and 0x80 or 0 end
    if addr >= 0x4000 and addr <= 0xFFFF then
        vram_reads = vram_reads + 1
        return vram[addr - 0x4000 + 1]
    end
    return nil
end

function io_out(addr, value)
    value = value & 0xff
    if addr >= 0x4000 and addr <= 0xFFFF then
        vram[addr - 0x4000 + 1] = value
        vram_writes = vram_writes + 1
        return 0
    end
    if addr == 0x017e then
        export("planes.bin", vram)
    elseif addr == 0x027e then
        local f = assert(io.open(OUTDIR .. "/ports.txt", "w"))
        f:write(string.format("vram_reads=%d\nvram_writes=%d\n", vram_reads, vram_writes))
        for _, item in ipairs(ports) do f:write(string.format("%d %d\n", item[1], item[2])) end
        f:close()
    else
        ports[#ports + 1] = { addr, value }
    end
    return 0
end

function memory_mmu_text() return "Sharp X1 (all RAM)" end
function memory_has_banks() return false end
function memory_bank_store(_bank, _offset, _value) return -1 end
function memory_banked_pc(_pc) return nil end
function memory_banked_caller(_saved, _ret) return nil end
function memory_reset_paging() end
