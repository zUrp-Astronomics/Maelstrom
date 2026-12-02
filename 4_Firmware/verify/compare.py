#!/usr/bin/env python3
"""Play the same scenario on GRIM's binary and on the rebuilt one, compare the
sequence of peripheral writes (address + value) and the timing between them."""
import os, sys, struct, collections
from emu import Cam87

# Paths relative to 4_Firmware/, whatever the current directory: the reference
# is GRIM's binary kept in 4_Firmware/, the rebuild is what `make` leaves in build/.
FW = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ORIG = open(os.path.join(FW, 'cam87 v1.0.bin'), 'rb').read()
NEW  = open(os.path.join(FW, 'build', 'cam87.bin'), 'rb').read()

def scenario(c, ds):
    log = []
    c.ds_pattern = ds
    c.step(400)                                   # boot, init, first idle loops
    c.tick(300)                                   # > 1 s: temperature read, regulation
    for cmd, par in [(0xab, (-160) & 0xFFFF), (0x9b, 1), (0xe0, 37), (0xe1, 256 + 12)]:
        log.append((cmd, c.spi(cmd, par))); c.step(5)
    c.tick(600)                                   # 2 regulation periods + flash save
    for cmd in (0xbf, 0xbe, 0xbd, 0xbc, 0xbb, 0xba, 0x55):
        log.append((cmd, c.spi(cmd, 0))); c.step(5)
    # short exposure, no binning, ROI
    for cmd, par in [(0x4b, 3), (0x5b, 2), (0x8b, 0), (0x6b, 7), (0x1b, 0)]:
        log.append((cmd, c.spi(cmd, par)))
    c.step(200000)
    c.tick(40)
    # medium exposure, binning
    for cmd, par in [(0x4b, 0), (0x5b, 3), (0x8b, 1), (0x6b, 120), (0x1b, 0)]:
        log.append((cmd, c.spi(cmd, par)))
    c.step(150000)
    c.tick(300)
    # long exposure: 0x3b then 0x1b
    for cmd, par in [(0x6b, 2000), (0x3b, 0)]:
        log.append((cmd, c.spi(cmd, par)))
    c.step(50); c.tick(200)
    log.append((0x1b, c.spi(0x1b, 0)))
    c.step(120000)
    c.tick(30)
    log.append((0x9b, c.spi(0x9b, 0))); c.tick(300)
    log.append((0xdb, c.spi(0xdb, 0))); c.step(300); c.tick(20)
    return log

NAMES = {0x4001080C: 'GPIOA_ODR', 0x40010C0C: 'GPIOB_ODR', 0x40010C10: 'GPIOB_BSRR', 0x4001100C: 'GPIOC_ODR',
         0x4000380C: 'SPI2_DR'}
def main():
    ok = True
    for ds in (0x0191, 0xFF5E, 0x07D0):               # +25.06, -10.1, +125 degC raw patterns
        for settings in (None, struct.pack('<4I', 0xFFFFFF60, 1, 20, 0x105)):
            tm = (ds == 0x0191 and settings is not None)
            a = Cam87(ORIG, settings, tm); la = scenario(a, ds)
            b = Cam87(NEW, settings, tm);  lb = scenario(b, ds)
            ta = [(x[0], x[1]) for x in a.trace]; tb = [(x[0], x[1]) for x in b.trace]
            n = min(len(ta), len(tb)); first = next((i for i in range(n) if ta[i] != tb[i]), None)
            same = first is None and len(ta) == len(tb)
            print(f"DS18B20 pattern {ds:04x}, settings {'virgin' if settings is None else 'saved '}: "
                  f"{len(ta)} / {len(tb)} peripheral writes, SPI answers {'identical' if la == lb else 'DIFFERENT'}, "
                  f"sequence {'IDENTICAL' if same else 'DIFFERENT at #%s' % first}")
            if not same or la != lb:
                ok = False
                if first is not None:
                    for i in range(max(0, first - 3), min(n, first + 4)):
                        print('   ', i, hex(ta[i][0]), hex(ta[i][1]), '|', hex(tb[i][0]), hex(tb[i][1]))
                print(la); print(lb)
            fa = bytes(a.uc.mem_read(0x08003C00, 16)); fb = bytes(b.uc.mem_read(0x08003C00, 16))
            if fa != fb: ok = False; print('   settings page differs', fa.hex(), fb.hex())
            # timing: instructions executed between consecutive writes, per destination register
            if same and tm:
                d = collections.defaultdict(lambda: [0, 0, 0])
                for x, y in zip(a.trace, b.trace):
                    if x[3] or y[3]: continue
                    s = d[x[0]]; s[0] += 1; s[1] += x[2]; s[2] += y[2]
                for reg, (cnt, ia, ib) in sorted(d.items()):
                    if reg in NAMES:
                        print(f"      {NAMES[reg]:11s} {cnt:7d} writes, instructions before write: original {ia:9d}, rebuilt {ib:9d} ({100.0*(ib-ia)/max(ia,1):+.2f} %)")
            if not any(r not in (None,0,10) for cc,r in la if cc==0xbf) or not any(r for cc,r in la if cc==0xba): print('   WARNING: regulation path not exercised')
            print('   answers:', ' '.join(f"{c:02x}:{'-' if r is None else format(r,'04x')}" for c, r in la))
    print('RESULT:', 'OK' if ok else 'MISMATCH')

    return ok

if __name__ == '__main__':
    sys.exit(0 if main() else 1)
