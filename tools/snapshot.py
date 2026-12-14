"""Reader for ringmaster_snapshot.bin (written by the renderer research builds).

Format: b"RMSNAP01", then records {u32 base, u32 size, u32 type, u32 protect, data},
ending with a record of size 0.

    from snapshot import Snapshot
    s = Snapshot("ringmaster_snapshot.bin")
    s.u32(0x01d4c608); s.f32(addr); s.read(addr, n); s.ok(addr)
"""
import bisect
import struct
import sys


class Snapshot:
    def __init__(self, path):
        data = open(path, "rb").read()
        if data[:8] != b"RMSNAP01":
            raise ValueError("not a Ringmaster snapshot")
        self.regions = []          # (base, size, type, protect, offset into data)
        off = 8
        while off + 16 <= len(data):
            base, size, typ, prot = struct.unpack_from("<IIII", data, off)
            off += 16
            if size == 0:
                break
            self.regions.append((base, size, typ, prot, off))
            off += size
        self.regions.sort()
        self.bases = [r[0] for r in self.regions]
        self.data = data

    def _find(self, addr):
        i = bisect.bisect_right(self.bases, addr) - 1
        if i >= 0:
            base, size, _, _, off = self.regions[i]
            if base <= addr < base + size:
                return base, size, off
        return None

    def ok(self, addr, n=1):
        r = self._find(addr)
        return bool(r) and addr + n <= r[0] + r[1]

    def read(self, addr, n):
        r = self._find(addr)
        if not r or addr + n > r[0] + r[1]:
            raise KeyError(f"{addr:#x}+{n} not in snapshot")
        base, _, off = r
        return self.data[off + addr - base: off + addr - base + n]

    def u32(self, a): return struct.unpack("<I", self.read(a, 4))[0]
    def i32(self, a): return struct.unpack("<i", self.read(a, 4))[0]
    def u16(self, a): return struct.unpack("<H", self.read(a, 2))[0]
    def f32(self, a): return struct.unpack("<f", self.read(a, 4))[0]
    def vec(self, a, n=3): return struct.unpack(f"<{n}f", self.read(a, 4 * n))
    def cstr(self, a, n=128):
        b = self.read(a, n) if self.ok(a, n) else self.read(a, 1)
        return b.split(b"\0")[0].decode("latin-1")

    def hexdump(self, a, n=0x40):
        b = self.read(a, n)
        for i in range(0, n, 16):
            row = b[i:i + 16]
            words = " ".join(f"{w:08x}" for w in struct.unpack_from(f"<{len(row)//4}I", row))
            print(f"  {a + i:08x} +{i:03x}  {words}")

    def summary(self):
        tot = sum(r[1] for r in self.regions)
        print(f"{len(self.regions)} regions, {tot / 1048576:.1f} MB")


if __name__ == "__main__":
    s = Snapshot(sys.argv[1])
    s.summary()
