"""Read files out of an OoTMM combo ROM (extra DMA table at the meta block)."""
import struct

class ComboRom:
    def __init__(self, path):
        self.data = open(path, 'rb').read()
        meta = len(self.data) - 0x1000
        self.extra_dma_addr, self.extra_dma_count = struct.unpack('>II', self.data[meta:meta+8])
        self.payload = {
            'oot': struct.unpack('>II', self.data[meta+8:meta+16]),
            'mm': struct.unpack('>II', self.data[meta+16:meta+24]),
        }
        self.extra = []
        for i in range(self.extra_dma_count):
            o = self.extra_dma_addr + i * 16
            self.extra.append(struct.unpack('>IIII', self.data[o:o+16]))

    def u32(self, off):
        return struct.unpack('>I', self.data[off:off+4])[0]

    def lookup(self, vrom):
        for e in self.extra:
            vs, ve, ps, pe = e
            if vrom == vs or (vs < vrom < ve):
                return e
        return None

    def file(self, vrom):
        e = self.lookup(vrom)
        if e is None:
            raise KeyError(hex(vrom))
        vs, ve, ps, pe = e
        if pe == 0:
            return self.data[ps:ps + (ve - vs)]
        if pe == 0xffffffff:
            raise ValueError('dummy file')
        return yaz0(self.data[ps:pe])[:ve - vs]

def yaz0(src):
    assert src[:4] == b'Yaz0', src[:4]
    size = struct.unpack('>I', src[4:8])[0]
    out = bytearray()
    i = 16
    while len(out) < size:
        code = src[i]; i += 1
        for bit in range(8):
            if len(out) >= size:
                break
            if code & (0x80 >> bit):
                out.append(src[i]); i += 1
            else:
                b1, b2 = src[i], src[i+1]; i += 2
                dist = ((b1 & 0xf) << 8 | b2) + 1
                n = b1 >> 4
                if n == 0:
                    n = src[i] + 0x12; i += 1
                else:
                    n += 2
                for _ in range(n):
                    out.append(out[-dist])
    return bytes(out)
