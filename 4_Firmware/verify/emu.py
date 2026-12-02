#!/usr/bin/env python3
"""Run a cam87 firmware image in Unicorn with a tiny STM32F103 peripheral model,
play a scripted scenario (boot, timer ticks, SPI commands, frames) and record
every write to a peripheral register together with the number of instructions
executed since the previous write."""
import struct, sys, subprocess
from unicorn import *
from unicorn.arm_const import *

FLASH, RAM, PERIPH, SCS, MAGIC = 0x08000000, 0x20000000, 0x40000000, 0xE0000000, 0x1FFF0000
REGS = [UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_R4, UC_ARM_REG_R5,
        UC_ARM_REG_R6, UC_ARM_REG_R7, UC_ARM_REG_R8, UC_ARM_REG_R9, UC_ARM_REG_R10, UC_ARM_REG_R11,
        UC_ARM_REG_R12, UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_XPSR]

from capstone import Cs, CS_ARCH_ARM, CS_MODE_THUMB
MD = Cs(CS_ARCH_ARM, CS_MODE_THUMB)

class Cam87:
    def __init__(self, image, settings=None, timing=False):
        self.img = image
        uc = self.uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
        uc.mem_map(FLASH, 0x10000); uc.mem_write(FLASH, b'\xff' * 0x10000); uc.mem_write(FLASH, image)
        if settings: uc.mem_write(FLASH + 0x3C00, settings)
        uc.mem_map(RAM, 0x5000)
        uc.mem_map(PERIPH, 0x30000)
        uc.mem_map(SCS, 0x100000)
        uc.mem_map(MAGIC, 0x1000); uc.mem_write(MAGIC, b'\xfe\xe7' * 8)      # b .
        self.vec = struct.unpack('<59I', image[:236])
        self.trace = []          # (addr, value, instructions since previous write, in_isr)
        self.icount = 0; self.last = 0
        self.budget = None       # stop after this many more peripheral writes
        self.in_isr = False
        self.spi_rx = 0
        self.idr_reads = 0
        self.pending = []
        self.flash_cr = 0
        uc.hook_add(UC_HOOK_MEM_WRITE, self.on_write, begin=PERIPH, end=SCS + 0xFFFFF)
        uc.hook_add(UC_HOOK_MEM_READ, self.on_read, begin=PERIPH, end=PERIPH + 0x2FFFF)
        uc.hook_add(UC_HOOK_MEM_WRITE, self.on_flash_write, begin=FLASH, end=FLASH + 0xFFFF)
        self.blk = {}
        if timing: uc.hook_add(UC_HOOK_BLOCK, self.on_block)
        uc.reg_write(UC_ARM_REG_SP, self.vec[0]); self.pc = self.vec[1]

    # ---- hooks ------------------------------------------------------------
    def on_block(self, uc, addr, size, _):
        n = self.blk.get((addr, size))
        if n is None:
            n = self.blk[(addr, size)] = sum(1 for _ in MD.disasm(bytes(uc.mem_read(addr, size)), addr))
        self.icount += n

    def on_read(self, uc, access, addr, size, value, _):
        v = None
        if addr == 0x40021000:                       # RCC_CR: oscillators always ready
            cr = struct.unpack('<I', uc.mem_read(addr, 4))[0]
            v = cr | ((cr & 0x10000) << 1) | ((cr & 0x1000000) << 1)
        elif addr == 0x40021004:                     # RCC_CFGR: SWS follows SW
            c = struct.unpack('<I', uc.mem_read(addr, 4))[0]
            v = (c & ~0xC) | ((c & 3) << 2)
        elif addr == 0x4000380C:                     # SPI2_DR
            v = self.spi_rx
        elif addr == 0x40010C08:                     # GPIOB_IDR: fake DS18B20 bit stream
            self.idr_reads += 1
            bit = (0xA5C3 >> (self.idr_reads % 16)) & 1 if self.ds_pattern is None else \
                  (self.ds_pattern >> ((self.idr_reads - 1) % 16)) & 1
            v = bit << 11
        elif addr == 0x4002200C:                     # FLASH_SR: never busy
            v = 0
        if v is not None:
            uc.mem_write(addr, struct.pack('<I', v))
    ds_pattern = None

    def on_flash_write(self, uc, access, addr, size, value, _):
        self.trace.append((addr, value & 0xFFFF, self.icount - self.last, self.in_isr)); self.last = self.icount

    def on_write(self, uc, access, addr, size, value, _):
        value &= (1 << (8 * size)) - 1
        self.trace.append((addr, value, self.icount - self.last, self.in_isr)); self.last = self.icount
        if addr == 0x40022010:                       # FLASH_CR: page erase
            if value & 0x40 and value & 0x02:
                ar = struct.unpack('<I', uc.mem_read(0x40022014, 4))[0]
                uc.mem_write(ar & ~0x3FF, b'\xff' * 0x400)
        if addr == 0xE000E100 + 0 and not self.in_isr:   # NVIC enable: update flag set by EGR is pending
            if value == 1 << 29: self.pending.append(29)
            if value == 1 << 30: self.pending.append(30)
        if self.in_isr: return
        stop = bool(self.pending)
        if self.budget is not None:
            self.budget -= 1
            if self.budget <= 0: stop = True
        if stop:
            # the store completes, but PC still points to it: resume on the next instruction
            pc = uc.reg_read(UC_ARM_REG_PC)
            ins = next(MD.disasm(bytes(uc.mem_read(pc, 4)), pc))
            assert ins.mnemonic.startswith('str'), ins.mnemonic
            self.resume = pc + ins.size
            uc.emu_stop()

    # ---- execution --------------------------------------------------------
    def _run(self):
        self.resume = None
        self.uc.emu_start(self.pc | 1, MAGIC + 0x100)
        self.pc = self.resume if self.resume else self.uc.reg_read(UC_ARM_REG_PC)

    def irq(self, n):
        uc = self.uc
        saved = [uc.reg_read(r) for r in REGS]
        self.in_isr = True
        uc.reg_write(UC_ARM_REG_LR, MAGIC | 1)
        try:
            uc.emu_start(self.vec[16 + n] | 1, MAGIC)
        finally:
            self.in_isr = False
        for r, v in zip(REGS, saved): uc.reg_write(r, v)

    def step(self, writes):
        """run the main program until `writes` more peripheral writes happened"""
        self.budget = writes
        while self.budget > 0:
            self._run()
            while self.pending: self.irq(self.pending.pop(0))
        self.budget = None

    def tick(self, n=1, gap=12):
        for _ in range(n):
            self.irq(30); self.step(gap)

    def spi(self, cmd, param=0):
        """3 byte SPI frame followed by the TIM3 time-out; returns the 16 bit answer"""
        out = []
        for b in (cmd, param >> 8, param & 0xFF):
            n = len(self.trace); self.spi_rx = b; self.irq(36)
            out += [v for a, v, _, _ in self.trace[n:] if a == 0x4000380C]
        self.irq(29)
        return ((out[0] & 0xFF) << 8 | (out[1] & 0xFF)) if len(out) >= 2 else None

    def ram(self, addr, fmt):
        return struct.unpack('<' + fmt, self.uc.mem_read(addr, struct.calcsize(fmt)))[0]
