#!/usr/bin/env python3
"""Per write timing comparison (instructions executed since the previous
peripheral write) between GRIM's binary and the rebuilt one."""
import struct, collections
from emu import Cam87
from compare import ORIG, NEW, scenario
st = struct.pack('<4I', 0xFFFFFF60, 1, 20, 0x105)
a = Cam87(ORIG, st, True); scenario(a, 0x0191)
b = Cam87(NEW, st, True);  scenario(b, 0x0191)
assert [(x[0], x[1]) for x in a.trace] == [(x[0], x[1]) for x in b.trace]
N = {0x4001080C: 'GPIOA_ODR (pixel clocks, WR#)', 0x40010C0C: 'GPIOB_ODR (DS18B20, PELT, 15V)',
     0x40010C10: 'GPIOB_BSRR (vertical clocks)', 0x4001100C: 'GPIOC_ODR (AD9826 serial)'}
for reg, name in N.items():
    rows = [(x[2], y[2]) for x, y in zip(a.trace, b.trace) if x[0] == reg and not x[3] and not y[3]]
    exact = sum(1 for o, n in rows if o == n)
    print(f"{name}: {len(rows)} writes, {exact} with exactly the same instruction count")
    groups = collections.Counter((o, n) for o, n in rows if o != n)
    for (o, n), c in sorted(groups.items(), key=lambda kv: -kv[1])[:12]:
        print(f"     {c:7d} x   original {o:7d} instr   rebuilt {n:7d} instr   ({100.0*(n-o)/o:+.1f} %)")
