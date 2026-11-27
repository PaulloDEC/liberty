"""Recursive-descent disassembler for Turbo Pascal 7 real-mode modules.

usage: dis.py MODULE.EXE out.asm [names.txt]
Produces a listing of every reachable routine, labelled sSSSS_OOOO (segment:offset as in the
unrelocated image), with caller xrefs, DS-variable references and hardware port use.
"""
import sys, os, struct, re, collections
sys.path.insert(0, os.path.dirname(__file__))
from mz import MZ
import units
from capstone import *
from capstone.x86 import *

class Module:
    def __init__(self, path):
        self.m = m = MZ(path)
        self.bounds, self.ds, self.system, self.initcalls = units.module_segments(m)
        self.relocset = set(m.reloc_addrs)
        self.cs = Cs(CS_ARCH_X86, CS_MODE_16); self.cs.detail = True
        self.insns = {}            # linear addr -> insn
        self.procs = {}            # linear addr -> set of caller linear addrs
        self.labels = set()
        self.segstart = {s: a for s, a, e in self.bounds}
        self.segend = {s: e for s, a, e in self.bounds}
    def seg_of(self, lin):
        for s, a, e in self.bounds:
            if a <= lin < e: return s
        return None
    def name(self, lin):
        s = self.seg_of(lin)
        return f's{s:04x}_{lin - s*16:04x}' if s is not None else f'L{lin:05x}'
    def add_proc(self, lin, caller=None):
        self.procs.setdefault(lin, set())
        if caller is not None: self.procs[lin].add(caller)
    def walk(self, start):
        seg = self.seg_of(start)
        if seg is None: return
        base = seg * 16; end = self.segend[seg]
        work = [start]
        while work:
            pc = work.pop()
            while base <= pc < end and pc not in self.insns:
                try: i = next(self.cs.disasm(bytes(self.m.image[pc:pc+16]), pc - base))
                except StopIteration: break
                self.insns[pc] = i
                mn = i.mnemonic; nxt = pc + i.size
                ops = i.operands
                if mn == 'lcall' and len(ops) == 2 and ops[0].type == X86_OP_IMM:
                    tseg, toff = ops[0].imm, ops[1].imm
                    tl = tseg * 16 + toff
                    if self.seg_of(tl) is not None:
                        self.add_proc(tl, pc); self.pending.append(tl)
                elif mn == 'call' and ops and ops[0].type == X86_OP_IMM:
                    tl = base + (ops[0].imm & 0xFFFF); self.add_proc(tl, pc); self.pending.append(tl)
                elif mn.startswith('j') or mn in ('loop', 'loope', 'loopne', 'jcxz'):
                    if ops and ops[0].type == X86_OP_IMM:
                        tl = base + (ops[0].imm & 0xFFFF); self.labels.add(tl); work.append(tl)
                    if mn == 'jmp' or mn == 'ljmp': break
                if mn in ('ret', 'retf', 'iret', 'hlt', 'ljmp'): break
                if mn == 'int' and ops[0].imm == 0x20: break
                pc = nxt
    def run(self):
        m = self.m
        entry = m.cs * 16 + m.ip
        self.pending = [entry]; self.add_proc(entry)
        # code pointers loaded as relocated segment immediates: "mov ax, SEG" preceded by offset load,
        # or push SEG / push OFF.  Collect all relocated words that are code segments, and look at the
        # word before (common TP pattern: mov ax, off / mov dx, seg  or  push seg / push off).
        while True:
            while self.pending: self.walk(self.pending.pop())
            if not self.sweep(): break
    def sweep(self):
        """Find procedure prologues in unexplored gaps of each code segment."""
        found = False
        covered = set()
        for a, i in self.insns.items(): covered.update(range(a, a + i.size))
        for s, a, e in self.bounds:
            p = a
            while p < e:
                if p in covered: p += 1; continue
                b = self.m.image[p:p+4]
                if b[:3] == b'\x55\x89\xe5' or b[:3] == b'\x55\x8b\xec' or (b[:1] == b'\xc8' and b[3] == 0 and b[2] < 4):
                    self.add_proc(p); self.pending.append(p); found = True
                    covered.update(range(p, p+3))
                p += 1
        return found

    def listing(self, out, names=None):
        names = names or {}
        dsrefs = collections.defaultdict(set); ports = collections.defaultdict(set)
        def nm(l): return names.get(self.name(l), self.name(l))
        lines = []
        lines.append(f'; {os.path.basename(self.m.path)}  DS(DGROUP)={self.ds:04x}  System={self.system:04x}  entry={self.name(self.m.cs*16+self.m.ip)}')
        for s, a, e in self.bounds:
            lines.append(f';   segment {s:04x}  size {e-a:5x}')
        prev_end = None; lastdx = None
        self.overlaps = []
        for pc in sorted(self.insns):
            i = self.insns[pc]
            if prev_end is not None and pc < prev_end: self.overlaps.append(pc)
            if pc in self.procs: lastdx = None
            if prev_end is not None and pc != prev_end:
                lines.append(f'        ; --- gap {prev_end:05x}-{pc:05x} ({pc-prev_end} bytes) ---')
            if pc in self.procs:
                callers = sorted(self.procs[pc])
                xr = ' '.join(nm(c) for c in callers[:8]) + (f' (+{len(callers)-8})' if len(callers) > 8 else '')
                lines.append('')
                lines.append(f'{nm(pc)}:    ; callers={len(callers)} {xr}')
            elif pc in self.labels:
                lines.append(f'  .{pc - self.seg_of(pc)*16:04x}:')
            op = i.op_str
            # annotate targets
            if i.mnemonic in ('call', 'lcall') or i.mnemonic.startswith('j'):
                if i.operands and i.operands[0].type == X86_OP_IMM:
                    if i.mnemonic == 'lcall' and len(i.operands) == 2:
                        op = nm(i.operands[0].imm*16 + i.operands[1].imm)
                    else:
                        tl = self.seg_of(pc)*16 + (i.operands[0].imm & 0xFFFF)
                        op = nm(tl) if i.mnemonic == 'call' else f'.{i.operands[0].imm & 0xFFFF:04x}'
            rel = any(r in self.relocset for r in range(pc, pc + i.size))
            # DS references (no segment override other than ds, base not bp)
            for o in i.operands:
                if o.type == X86_OP_MEM and o.mem.base in (0, X86_REG_BX, X86_REG_SI, X86_REG_DI) and o.mem.segment in (0, X86_REG_DS) and o.mem.base == 0 and o.mem.index == 0:
                    dsrefs[o.mem.disp & 0xFFFF].add(self.seg_of(pc))
            if i.mnemonic == 'mov' and i.op_str.startswith('dx, 0x') and len(i.operands) == 2 and i.operands[1].type == X86_OP_IMM:
                lastdx = i.operands[1].imm
            if i.mnemonic in ('in', 'out'):
                for o in i.operands:
                    if o.type == X86_OP_IMM: ports[o.imm].add(self.seg_of(pc))
                if 'dx' in i.op_str and lastdx is not None: ports[lastdx].add(self.seg_of(pc))
            cmt = '   ; RELOC' if rel else ''
            if i.mnemonic == 'mov' and i.op_str.startswith('di, 0x') and i.operands[1].type == X86_OP_IMM:
                nxt = self.insns.get(pc + i.size)
                if nxt is not None and nxt.mnemonic == 'push' and nxt.op_str in ('cs', 'ds'):
                    base = self.seg_of(pc)*16 if nxt.op_str == 'cs' else self.ds*16
                    a = base + i.operands[1].imm
                    if a < len(self.m.image):
                        n = self.m.image[a]; t = bytes(self.m.image[a+1:a+1+n])
                        if all(32 <= c < 127 for c in t): cmt += f'   ; "{t.decode()}"'
            lines.append(f'  {pc - self.seg_of(pc)*16:04x}: {i.bytes.hex():<14} {i.mnemonic:<7} {op}{cmt}')
            prev_end = pc + i.size
        open(out, 'w').write('\n'.join(lines) + '\n')
        return dsrefs, ports

if __name__ == '__main__':
    mod = Module(sys.argv[1]); mod.run()
    names = {}
    if len(sys.argv) > 3 and os.path.exists(sys.argv[3]):
        for ln in open(sys.argv[3]):
            ln = ln.split('#')[0].split()
            if len(ln) >= 2: names[ln[0]] = ln[1]
    dsrefs, ports = mod.listing(sys.argv[2], names)
    total = sum(1 for _ in mod.insns)
    per = collections.Counter(mod.seg_of(a) for a in mod.insns)
    print(f'{os.path.basename(sys.argv[1])}: {total} insns, {len(mod.procs)} procs, overlaps {[mod.name(x) for x in mod.overlaps][:30]}')
    for s, a, e in mod.bounds:
        cov = sum(mod.insns[x].size for x in mod.insns if a <= x < e)
        print(f'  seg {s:04x} size {e-a:5x} insns {per[s]:5} coverage {100*cov/max(1,e-a):5.1f}%  ports {sorted(hex(p) for p,ss in ports.items() if s in ss)}')
