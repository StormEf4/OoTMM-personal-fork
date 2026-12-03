"""Run the randomizer's own compiled code (the payload and the custom overlays) out of a generated ROM.

The payload is taken from the ROM, as the game loads it, and runs in a MIPS CPU emulator (unicorn). The game
itself (OoT or MM) is not loaded: a call into game code is caught and done in Python. The calls the DMA path
makes (LoadFile, DMARomToRam, osEPiReadIo, Yaz0) are done with the ROM's bytes, so a read like
comboDmaLoadFilePartial runs the payload's own comboDmaLookup, extra DMA table walk, DmaManagerRunRequest and
dmaReadRaw. Any other game function returns 0 and is counted in `unknown_calls`.

Fork tool, see docs/custom/payload-emu.md.
"""
import struct

from elftools.elf.elffile import ELFFile
from unicorn import Uc, UcError, UC_ARCH_MIPS, UC_MODE_MIPS32, UC_MODE_BIG_ENDIAN, UC_HOOK_CODE, UC_HOOK_MEM_UNMAPPED
from unicorn.mips_const import UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3, UC_MIPS_REG_PC, \
    UC_MIPS_REG_RA, UC_MIPS_REG_SP, UC_MIPS_REG_V0

from rom import ComboRom, yaz0

PAYLOAD_VRAM = {'oot': 0x80400000, 'mm': 0x80700000}
OVERLAYS = (0x80D00000, 0x81000000)  # where the ELF links the custom overlays
MAGIC_RET = 0x80000010               # return address of an emulated call
RAM_SIZE = 0x02000000
STACK_TOP = 0x81F00000
CALL_SP = STACK_TOP - 0x100
HEAP = 0x81000000
SCRATCH = 0x81E00000                 # the DmaRequest the LoadFile stand-in passes to DmaManagerRunRequest
ARGS = [UC_MIPS_REG_A0, UC_MIPS_REG_A1, UC_MIPS_REG_A2, UC_MIPS_REG_A3]


def phys(addr):
    return addr & 0x1FFFFFFF


class Emu:
    def __init__(self, rom, elf_path, game):
        self.game = game
        self.rom = rom if isinstance(rom, ComboRom) else ComboRom(rom)
        self.syms, self.local, self.names = {}, {}, {}
        self.mu = Uc(UC_ARCH_MIPS, UC_MODE_MIPS32 + UC_MODE_BIG_ENDIAN)
        self.mu.mem_map(0, RAM_SIZE)  # KSEG0 addresses map to physical memory
        paddr, plen = self.rom.payload[game]
        self.payload_start = PAYLOAD_VRAM[game]
        self.payload_end = self.payload_start + plen
        self.mu.mem_write(phys(self.payload_start), self.rom.data[paddr:paddr + plen])
        self.ovl_ranges = []
        with open(elf_path, 'rb') as f:
            elf = ELFFile(f)
            for s in elf.get_section_by_name('.symtab').iter_symbols():
                if not s.name:
                    continue
                table = self.local if s['st_info']['bind'] == 'STB_LOCAL' else self.syms
                table.setdefault(s.name, s['st_value'])
                self.names.setdefault(s['st_value'], s.name)
            for sec in elf.iter_sections():
                a = sec['sh_addr']
                if OVERLAYS[0] <= a < OVERLAYS[1] and sec['sh_size'] and sec['sh_type'] in ('SHT_PROGBITS', 'SHT_NOBITS'):
                    if sec['sh_type'] == 'SHT_PROGBITS':
                        self.mu.mem_write(phys(a), sec.data())
                    self.ovl_ranges.append((a, a + sec['sh_size']))
        self.heap = HEAP
        self.unknown_calls = {}
        self.dma_reads = []  # (vrom, size, stack depth at LoadFile)
        self.game_handlers = {
            'osEPiReadIo': self._osEPiReadIo,
            'DMARomToRam': self._DMARomToRam,
            'LoadFile': self._LoadFile,
            '_Yaz0_Decompress': self._Yaz0,  # OoT: the payload wraps it
            'Yaz0_Decompress': self._Yaz0,   # MM: the game's own
            'osSetThreadPri': self._ret0,
            'osInvalDCache': self._ret0,
            'osWritebackDCache': self._ret0,
            'osInvalICache': self._ret0,
            'osSetIntMask': self._ret1,
            '__osDisableInt': self._ret0,
            '__osRestoreInt': self._ret0,
            'Sleep_Usec': self._ret0,
        }
        intercepts = {self.sym('malloc'): self._malloc, self.sym('free'): self._ret0}
        self.mu.hook_add(UC_HOOK_CODE, self._game_hook, begin=0x80000000, end=self.payload_start - 1)
        self.mu.hook_add(UC_HOOK_CODE, self._game_hook, begin=self.payload_end, end=OVERLAYS[0] - 1)
        for addr, fn in intercepts.items():
            self.mu.hook_add(UC_HOOK_CODE, lambda mu, a, s, _, fn=fn: fn(), begin=addr, end=addr)
        self.mu.hook_add(UC_HOOK_MEM_UNMAPPED, lambda *a: False)

    # Memory
    def r8(self, a): return self.mu.mem_read(phys(a), 1)[0]
    def r16(self, a): return struct.unpack('>H', self.mu.mem_read(phys(a), 2))[0]
    def r32(self, a): return struct.unpack('>I', self.mu.mem_read(phys(a), 4))[0]
    def w8(self, a, v): self.mu.mem_write(phys(a), bytes([v & 0xFF]))
    def w16(self, a, v): self.mu.mem_write(phys(a), struct.pack('>H', v & 0xFFFF))
    def w32(self, a, v): self.mu.mem_write(phys(a), struct.pack('>I', v & 0xFFFFFFFF))
    def read(self, a, n): return bytes(self.mu.mem_read(phys(a), n))
    def write(self, a, b): self.mu.mem_write(phys(a), bytes(b))
    def reg(self, r): return self.mu.reg_read(r)

    def sym(self, name):
        """A global symbol, else a static one (first of that name)."""
        return self.syms[name] if name in self.syms else self.local[name]

    def call(self, func, *args, limit=20_000_000):
        """Call a payload or overlay function (name or address); returns v0. Raises RuntimeError on a crash."""
        if isinstance(func, str):
            func = self.sym(func)
        for i, a in enumerate(args):
            if i < 4:
                self.mu.reg_write(ARGS[i], a & 0xFFFFFFFF)
            else:
                self.w32(CALL_SP + 0x10 + (i - 4) * 4, a)
        self.mu.reg_write(UC_MIPS_REG_SP, CALL_SP)
        self.mu.reg_write(UC_MIPS_REG_RA, MAGIC_RET)
        self.mu.reg_write(UC_MIPS_REG_V0, 0)
        try:
            self.mu.emu_start(func, MAGIC_RET, count=limit)
        except UcError as e:
            pc = self.reg(UC_MIPS_REG_PC)
            raise RuntimeError(f'{e} at {pc:#x} ({self.names.get(pc, "?")})') from None
        pc = self.reg(UC_MIPS_REG_PC)
        if pc != MAGIC_RET:
            raise RuntimeError(f'no return after {limit} instructions (pc {pc:#x} {self.names.get(pc, "?")})')
        return self.reg(UC_MIPS_REG_V0)

    # Game code stand-ins
    def _return(self, v0=0):
        self.mu.reg_write(UC_MIPS_REG_V0, v0 & 0xFFFFFFFF)
        self.mu.reg_write(UC_MIPS_REG_PC, self.reg(UC_MIPS_REG_RA))

    def _game_hook(self, mu, addr, size, _):
        if addr == MAGIC_RET:
            mu.emu_stop()
            return
        name = self.names.get(addr)
        handler = self.game_handlers.get(name)
        if handler is None:
            key = name or hex(addr)
            self.unknown_calls[key] = self.unknown_calls.get(key, 0) + 1
            self._return(0)
        else:
            handler()

    def _ret0(self): self._return(0)
    def _ret1(self): self._return(1)

    def _malloc(self):
        size = (self.reg(UC_MIPS_REG_A0) + 15) & ~15
        ptr, self.heap = self.heap, self.heap + size
        self._return(ptr)

    def _osEPiReadIo(self):
        dev, dst = self.reg(UC_MIPS_REG_A1), self.reg(UC_MIPS_REG_A2)
        self.w32(dst, self.rom.u32(dev - 0x10000000))
        self._return(0)

    def _DMARomToRam(self):
        src, dst, size = (self.reg(r) for r in ARGS[:3])
        off = src - 0x10000000
        # The PI needs an 8-byte aligned RAM address and an even ROM address and size
        if dst & 7 or off & 1 or size & 1:
            raise RuntimeError(f'bad PI DMA rom {off:#x} ram {dst:#x} size {size:#x}')
        self.write(dst, self.rom.data[off:off + size])
        self._return(0)

    def _LoadFile(self):
        # The game queues a DmaRequest that its DMA thread hands to DmaManagerRunRequest (the payload's). Run it
        # here instead; it returns straight to LoadFile's caller.
        dst, vrom, size = (self.reg(r) for r in ARGS[:3])
        self.dma_reads.append((vrom, size, CALL_SP - self.reg(UC_MIPS_REG_SP)))
        self.write(SCRATCH, struct.pack('>III', vrom, dst, size) + bytes(0x14))
        self.mu.reg_write(UC_MIPS_REG_A0, SCRATCH)
        self.mu.reg_write(UC_MIPS_REG_PC, self.sym('DmaManagerRunRequest'))

    def _Yaz0(self):
        src, dst, size = (self.reg(r) for r in ARGS[:3])
        self.write(dst, yaz0(self.rom.data[src:src + size]))
        self._return(0)
