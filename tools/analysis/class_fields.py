"""The fields of a class, as MCX.EXE's own code uses them: every offset from `this` its methods read or write.

    .venv/bin/python -I tools/analysis/class_fields.py Mover [more classes] [--exe game/install/MCX.EXE]
    .venv/bin/python -I tools/analysis/class_fields.py --hierarchy     # every class built with new: size, bases
    .venv/bin/python -I tools/analysis/class_fields.py --header 'BaseObject>GameObject>BigGameObject' ...

The exe's debug information has no layouts for the game's classes (docs/analysis.md), so they are read from the
code. For each class:

- its size, from every `new` of it: the size pushed before a call to an `operator new`, when the result goes to the
  class's constructor;
- its base class, from the constructor of another class that its constructor calls on the same `this`;
- its vtable, from the constructor's store of a `??_7Class@@6B@` address at `this`;
- every access its methods make at `this + offset`: the offset, the width (1, 2, 4, 8, 10 bytes, or `lea` for an
  address taken), whether it is read or written, and how many methods do it;
- the INI key read straight into the field, where an `init` reads one (`readIdFloat("Tonnage", &tonnage)`);
- a name for the field from the exe's own accessors: `getCurCV` or `setCurCV`, calling nothing, touching only
  that offset (or one vector or struct starting there) and no memory but its arguments', names it `curCV`.

`this` is followed through registers within each method: it arrives in ecx (thiscall), and a `mov` to another
register or to an `[ebp-n]`/`[esp+n]` slot carries it, until that register is written again or a call clobbers it
(eax, ecx, edx). It is read straight through, without following branches, so a register reused for something else
on one path can give a stray offset: an offset seen in one method only is worth checking by hand. Methods of
derived classes count for the base's fields only when listed with it (`Mover BattleMech`).

Prints one table per class: offset, widths, reads, writes, the methods. Needs capstone (in .venv).
"""
import re
import sys
from collections import defaultdict
from pathlib import Path

from capstone import CS_ARCH_X86, CS_MODE_32, Cs
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG

sys.path.insert(0, str(Path(__file__).resolve().parent))
from exeinfo import Exe  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
CLOBBERED = {'eax', 'ecx', 'edx'}
READ_ONLY = {'cmp', 'test', 'push', 'fld', 'fild', 'fcom', 'fcomp', 'fadd', 'fsub', 'fsubr', 'fmul', 'fdiv',
             'fdivr', 'fiadd', 'fimul', 'ficom', 'ficomp', 'bt'}
FPU_WRITES = {'fstp', 'fst', 'fistp', 'fist', 'fnstsw'}
REG32 = {'al': 'eax', 'ah': 'eax', 'ax': 'eax', 'bl': 'ebx', 'bh': 'ebx', 'bx': 'ebx', 'cl': 'ecx', 'ch': 'ecx',
         'cx': 'ecx', 'dl': 'edx', 'dh': 'edx', 'dx': 'edx', 'si': 'esi', 'di': 'edi', 'bp': 'ebp'}


class Code:
    def __init__(self, path):
        x = Exe(str(path))
        self.x = x
        text = next(s for s in x.sections if s[0] == '.text')
        self.tva = x.imagebase + text[1]
        self.code = x.b[text[3]:text[3] + text[4]]
        self.names = {}
        self.all_names = defaultdict(list)  # the linker folded identical functions: one address, several names
        for a, sec, m in x.cv_publics():
            if sec == '.text':
                self.names.setdefault(a, m)
                self.all_names[a].append(m)
        self.data_names = {a: m for a, sec, m in x.cv_publics() if sec != '.text'}
        self.starts = sorted(self.names)
        self.md = Cs(CS_ARCH_X86, CS_MODE_32)
        self.md.detail = True
        self.ini_readers = {a for a, m in self.names.items() if m.startswith('?readId') and '@FitIniFile@@' in m}

    def cstr(self, va):
        """The C string at a virtual address, or None when it isn't in a section or isn't printable."""
        for name, sva, vsize, raw, rsize in self.x.sections:
            o = va - self.x.imagebase - sva
            if 0 <= o < rsize:
                end = self.x.b.find(b'\0', raw + o)
                s = self.x.b[raw + o:end]
                return s.decode('latin1') if s and all(32 <= ch < 127 for ch in s) else None
        return None

    def body(self, addr):
        i = self.starts.index(addr)
        end = self.starts[i + 1] if i + 1 < len(self.starts) else self.tva + len(self.code)
        return list(self.md.disasm(self.code[addr - self.tva:min(end, addr + 0x8000) - self.tva], addr))

    def methods(self, cls):
        """[(address, decorated name)] of the class's own non-static methods (constructors and destructors too)."""
        tag = f'@{cls}@@'
        out = []
        for a, m in ((a, m) for a, ms in self.all_names.items() for m in ms):
            if not m.startswith('?') or m.startswith('??_'):
                continue
            if m.startswith(f'??0{cls}@@') or m.startswith(f'??1{cls}@@'):
                out.append((a, m))
                continue
            head = m.split('@@')[0] + '@@'
            if head.endswith(tag) and m.count('@') >= 2:
                rest = m[len(head):]
                # Access codes: Q/U/E/M (public/protected/private/... non-static, non-virtual), A/I/Q... MSVC
                # marks static methods with S, K, C (private static C, protected static K, public static S).
                if rest[:1] in ('S', 'K', 'C', 'Y'):
                    continue
                out.append((a, m))
        return sorted(out)


def fields(c, addr):
    """One method's accesses at this+offset, [(offset, width, kind, x87)] with kind 'r', 'w' or 'lea' and x87 true
    for an x87 load or store (a float or double); and the INI
    values it reads straight into a field, [(key, offset)]: `lea r, [this+offset]; push r; push "Key"; call
    FitIniFile::readId...`."""
    holders = {'ecx'}
    slots = set()  # frame slots holding this: ('ebp', disp) or ('esp', disp) adjusted by pushes
    esp_shift = 0
    accesses = []
    ini = []
    lea_regs = {}       # register: the this+offset it holds
    args = set()        # registers holding an argument (loaded from [ebp+n] or [esp+n] above the return address)
    foreign = False     # a memory access through anything else: what was read from a field, say
    pushed = []         # since the last call: ('field', offset) or ('imm', value)
    for ins in c.body(addr):
        ops = ins.operands
        mn = ins.mnemonic
        if mn in ('ret', 'int3') and ins.address != addr:
            if mn == 'ret':
                break
        # Accesses through this.
        for k, op in enumerate(ops):
            if op.type != X86_OP_MEM:
                continue
            base = ins.reg_name(op.mem.base) if op.mem.base else None
            if base and base not in holders and base not in args and base not in ('esp', 'ebp'):
                foreign = True
            if base in holders and not op.mem.index:
                disp = op.mem.disp
                if mn == 'lea':
                    accesses.append((disp, 0, 'lea', False))
                    continue
                if mn in READ_ONLY:
                    kind = 'r'
                elif mn in FPU_WRITES:
                    kind = 'w'
                elif k == 0 and len(ops) >= 1 and mn not in ('call', 'jmp'):
                    kind = 'w' if (len(ops) == 2 or mn.startswith(('inc', 'dec', 'neg', 'not', 'set'))) else 'r'
                    if mn in ('mul', 'imul', 'div', 'idiv') and len(ops) == 1:
                        kind = 'r'
                else:
                    kind = 'r'
                if mn in ('call', 'jmp'):
                    kind = 'r'
                x87 = mn.startswith('f') and mn not in ('fnstsw', 'fldcw', 'fnstcw', 'fild', 'fist', 'fistp', 'ficom',
                                                          'ficomp', 'fiadd', 'fimul', 'fisub', 'fidiv')
                accesses.append((disp, op.size, kind, x87))
        if mn == 'lea' and ops[1].mem.base and ins.reg_name(ops[1].mem.base) in holders and not ops[1].mem.index:
            lea_regs[ins.reg_name(ops[0].reg)] = ops[1].mem.disp
        elif ops and ops[0].type == X86_OP_REG and len(ops) == 2 and mn != 'cmp' and mn != 'test':
            lea_regs.pop(ins.reg_name(ops[0].reg), None)
        if mn == 'call':
            if ops and ops[0].type == X86_OP_IMM and ops[0].imm in c.ini_readers and len(pushed) >= 2 \
                    and pushed[-1][0] == 'imm' and pushed[-2][0] == 'field':
                key = c.cstr(pushed[-1][1])
                if key:
                    ini.append((key, pushed[-2][1]))
            pushed = []
            holders -= CLOBBERED
            for r in CLOBBERED:
                lea_regs.pop(r, None)
            continue
        if mn == 'push':
            if ops[0].type == X86_OP_IMM:
                pushed.append(('imm', ops[0].imm))
            elif ops[0].type == X86_OP_REG and ins.reg_name(ops[0].reg) in lea_regs:
                pushed.append(('field', lea_regs[ins.reg_name(ops[0].reg)]))
            else:
                pushed.append(('other', None))
            esp_shift += 4
            if ops[0].type == X86_OP_REG and ins.reg_name(ops[0].reg) in holders:
                slots.add(('esp', -esp_shift))
            continue
        if mn == 'pop':
            r = ins.reg_name(ops[0].reg) if ops[0].type == X86_OP_REG else None
            esp_shift -= 4
            if r:
                holders.discard(REG32.get(r, r))
            continue
        # How this moves between registers and frame slots.
        if len(ops) == 2 and ops[0].type == X86_OP_REG:
            dst = ins.reg_name(ops[0].reg)
            dst = REG32.get(dst, dst)
            src = ops[1]
            carried = False
            if mn == 'mov' and src.type == X86_OP_REG and ins.reg_name(src.reg) in holders:
                carried = True
            elif mn == 'mov' and src.type == X86_OP_MEM and not src.mem.index:
                b = ins.reg_name(src.mem.base) if src.mem.base else None
                if (b == 'ebp' and ('ebp', src.mem.disp) in slots) or \
                        (b == 'esp' and ('esp', src.mem.disp - esp_shift) in slots):
                    carried = True
            if carried:
                holders.add(dst)
            elif mn not in ('cmp', 'test'):
                holders.discard(dst)
            if mn == 'mov' and src.type == X86_OP_MEM and src.mem.base and not src.mem.index and \
                    ins.reg_name(src.mem.base) in ('ebp', 'esp') and src.mem.disp > 0 and not carried:
                args.add(dst)
            elif mn not in ('cmp', 'test'):
                args.discard(dst)
        elif len(ops) == 2 and ops[0].type == X86_OP_MEM and ops[1].type == X86_OP_REG and mn == 'mov':
            b = ins.reg_name(ops[0].mem.base) if ops[0].mem.base else None
            if ins.reg_name(ops[1].reg) in holders and not ops[0].mem.index:
                if b == 'ebp':
                    slots.add(('ebp', ops[0].mem.disp))
                elif b == 'esp':
                    slots.add(('esp', ops[0].mem.disp - esp_shift))
        elif len(ops) == 1 and ops[0].type == X86_OP_REG and mn in ('inc', 'dec', 'neg', 'not'):
            holders.discard(ins.reg_name(ops[0].reg))
        if mn in ('sub', 'add') and ops and ops[0].type == X86_OP_REG and ins.reg_name(ops[0].reg) == 'esp' \
                and ops[1].type == X86_OP_IMM:
            esp_shift += ops[1].imm if mn == 'sub' else -ops[1].imm
    return accesses, ini, foreign


def accessed_field(acc):
    """The one field an accessor touches: a single offset, or a run of offsets each starting where the last ended
    (a vector or struct copied whole, named by its first), or the one address it takes (`lea`). None otherwise."""
    spans = sorted({(off, width) for off, width, _, _ in acc})
    if not spans:
        return None
    if len({off for off, _ in spans}) == 1:
        return spans[0][0]
    for (o1, w1), (o2, _) in zip(spans, spans[1:]):
        if not w1 or o1 + w1 != o2:
            return None
    return spans[0][0]


def constructions(c):
    """Every object built with `new` in the exe: (the size pushed for the `operator new`, the classes whose
    constructors run on its result, base first). Derived constructors are inlined: a site calls the out-of-line
    base constructor on the new object, then stores each derived class's vtable at its +0 in turn. The new object
    is followed through registers from eax, as `this` is in fields(); a member object's vtable, stored at another
    address, isn't counted."""
    news = {a: (m[3:].split('@@')[0] if '@@S' in m else None)  # a class's own operator new names the class
            for a, m in c.names.items() if m.startswith('??2') and m.endswith('PAXI@Z')}
    vtables = {a: m[4:].split('@@')[0] for a, m in c.data_names.items() if m.startswith('??_7')}
    ctors = {a: m[3:].split('@@')[0] for a, m in c.names.items() if m.startswith('??0')}
    out = []
    for f in c.starts:
        size, chain, holders, last_push = None, None, set(), None
        for ins in c.body(f):
            ops = ins.operands
            mn = ins.mnemonic
            if mn == 'ret':
                break
            if mn == 'push' and ops and ops[0].type == X86_OP_IMM:
                last_push = ops[0].imm
            if mn == 'call' and ops and ops[0].type == X86_OP_IMM:
                t = ops[0].imm
                if t in news:
                    if chain:
                        out.append((size, chain))
                    size, chain, holders = last_push, [news[t]] if news[t] else [], {'eax'}
                    continue
                if chain is not None and t in ctors and 'ecx' in holders:
                    if not chain or chain[-1] != ctors[t]:
                        chain.append(ctors[t])
                    holders = (holders - CLOBBERED) | {'eax'}
                    continue
                holders -= CLOBBERED
                continue
            if chain is None or len(ops) != 2:
                continue
            if mn == 'mov' and ops[0].type == X86_OP_MEM and ops[1].type == X86_OP_IMM and ops[1].imm in vtables:
                b = ins.reg_name(ops[0].mem.base) if ops[0].mem.base else None
                if b in holders and ops[0].mem.disp == 0 and not ops[0].mem.index:
                    name = vtables[ops[1].imm]
                    if not chain or chain[-1] != name:
                        chain.append(name)
                continue
            if ops[0].type == X86_OP_REG:
                dst = REG32.get(ins.reg_name(ops[0].reg), ins.reg_name(ops[0].reg))
                if mn == 'mov' and ops[1].type == X86_OP_REG and ins.reg_name(ops[1].reg) in holders:
                    holders.add(dst)
                elif mn not in ('cmp', 'test'):
                    holders.discard(dst)
        if chain:
            out.append((size, chain))
    return out


def class_table(c, cls):
    """{offset: {'w': widths ('lea' for an address taken), 'r': reads, 'wr': writes, 'x87': x87 accesses,
    'by': methods, 'names': accessor names, 'keys': INI keys}} over the class's own methods."""
    table = defaultdict(lambda: {'w': set(), 'r': 0, 'wr': 0, 'x87': 0, 'by': set(), 'names': set(), 'keys': set()})
    methods = c.methods(cls)
    for a, m in methods:
        acc, ini, foreign = fields(c, a)
        for key, off in ini:
            table[off]['keys'].add(key)
        name = m.split('@')[0].lstrip('?')
        accessor = re.match(r'(get|set)([A-Z]\w*)$', name)
        if accessor and not foreign and not any(i.mnemonic == 'call' or (i.mnemonic == 'jmp' and i.operands[0].type != X86_OP_IMM)
                                for i in c.body(a)):
            at = accessed_field(acc)
            if at is not None:
                n = accessor.group(2)
                table[at]['names'].add(n[0].lower() + n[1:])
        for off, width, kind, x87 in acc:
            e = table[off]
            e['w'].add(width if kind != 'lea' else 'lea')
            e['r' if kind == 'r' else 'wr'] += kind != 'lea'
            e['x87'] += x87
            e['by'].add(name)
    return table, len(methods)


def known_sizes(c):
    """({class: size} for every class built with `new` of one size, {class: the sizes of the classes built on it})."""
    sizes = defaultdict(set)
    derived = defaultdict(set)
    built = constructions(c)
    for size, chain in built:
        if size:
            sizes[chain[-1]].add(size)
    # A new through a class's operator new builds it or a class derived from it: the smallest is its own size.
    known = {k: min(v) for k, v in sizes.items()}
    for size, chain in built:
        if size and chain[-1] in known:
            for base in chain[:-1]:
                derived[base].add((size, chain[-1]))
    return known, derived


C_TYPE = {1: 'char', 2: 'short', 4: 'int', 8: 'long long', 10: 'char'}


def field_decl(off, e, used):
    """(the C declaration, its size, the comment) of one field."""
    widths = sorted(w for w in e['w'] if w != 'lea')
    width = max(widths)
    if e['x87'] and width in (4, 8):
        ctype = 'float' if width == 4 else 'double'
    else:
        ctype = C_TYPE.get(width, 'char')
    names = sorted(e['names'], key=lambda n: (len(n), n))
    if len(names) > 2 and width == 1:
        name = f'flags_{off:02x}'
    elif names:
        name = names[0]
    elif e['keys']:
        k = re.sub(r'\W', '', sorted(e['keys'])[0])
        name = k[0].lower() + k[1:]
    else:
        name = f'field_{off:02x}'
    if name in used:
        name = f'{name}_{off:02x}'
    used.add(name)
    size = width
    decl = f'{ctype} {name}' if width != 10 else f'char {name}[10]'
    notes = [f'+{off:#05x}', f'{e["r"]} reads, {e["wr"]} writes']
    if len(widths) > 1:
        notes.append(f'also read as {", ".join(str(w) for w in widths[:-1])} bytes')
    if len(names) > 1:
        notes.append(('bits: ' if name.startswith('flags_') else 'accessors: ') + ', '.join(names))
    if e['keys']:
        notes.append('INI ' + ', '.join(f'"{k}"' for k in sorted(e['keys'])))
    if 'lea' in e['w']:
        notes.append('address taken')
    return decl, size, '; '.join(notes)


def write_header(c, chains):
    """C structs for the classes in the chains (`BaseObject>GameObject>...`, base first), each holding its base as
    its first member and its own fields at the offsets the exe's code uses."""
    sizes, derived = known_sizes(c)
    vtables = {m[4:].split('@@')[0] for m in c.data_names.values() if m.startswith('??_7')}
    tables = {}
    order = []
    parent = {}
    for chain in chains:
        names = chain.split('>')
        for k, cls in enumerate(names):
            if cls not in tables:
                tables[cls] = class_table(c, cls)[0]
                order.append(cls)
                parent[cls] = names[k - 1] if k else None
    children = defaultdict(list)
    for cls, p in parent.items():
        if p:
            children[p].append(cls)

    def below(cls):
        out = [cls]
        for ch in children[cls]:
            out += below(ch)
        return out
    start, end, how = {}, {}, {}
    for cls in order:
        start[cls] = end[parent[cls]] if parent[cls] else 0
        own = [o + max([w for w in e['w'] if w != 'lea'] or [0]) for o, e in tables[cls].items() if o >= start[cls]]
        if cls in sizes:
            end[cls], how[cls] = sizes[cls], 'from `new`'
        else:
            end[cls] = (max(own or [start[cls]]) + 3) & ~3
            how[cls] = 'inferred: the end of the last field its own methods use'
            if derived[cls]:
                small, which = min(derived[cls])
                how[cls] += f'; at most {small:#x}, the size of {which}'
    print('// Generated by tools/analysis/class_fields.py --header from MCX.EXE 2.99.7.2601\'s own code: the game classes\'')
    print('// fields at the offsets its methods read and write (docs/class-layouts.md). Names come from the exe\'s own')
    print('// accessors (getTonnage reads tonnage) and INI keys; field_XX where it gives none. Types are by width: int')
    print('// may be a pointer or unsigned, char may be a bool. Nothing here comes from MechCommander 2\'s source.')
    print('#pragma pack(push, 1)')
    for cls in order:
        merged = defaultdict(lambda: {'w': set(), 'r': 0, 'wr': 0, 'x87': 0, 'names': set(), 'keys': set()})
        for d in below(cls):
            for o, e in tables[d].items():
                if start[cls] <= o < end[cls]:  # a derived class's methods use its bases' fields too
                    m = merged[o]
                    m['w'] |= e['w']
                    m['r'] += e['r']
                    m['wr'] += e['wr']
                    m['x87'] += e['x87']
                    m['keys'] |= e['keys']
                    m['names'] |= e['names']
        print(f'\nstruct {cls} {{  // {end[cls]:#x} bytes, {how[cls]}')
        at = start[cls]
        used = set()
        if parent[cls]:
            print(f'  struct {parent[cls]} base;  // +0x000')
        elif cls in vtables:
            print(f'  void *vftable;  // +0x000; {cls}::vftable and its derived classes\'')
            at = 4
        for o in sorted(merged):
            if o < at and o == 0 and not parent[cls]:
                continue
            e = merged[o]
            if not [w for w in e['w'] if w != 'lea']:
                if e['keys']:
                    keys = ', '.join(f'"{k}"' for k in sorted(e['keys']))
                    print(f'  // +{o:#05x}: the INI value {keys} is read into it (its address passed; width not seen)')
                else:
                    print(f'  // +{o:#05x}: address taken here (an embedded object or array starts here)' +
                          (f': {", ".join(sorted(e["names"]))}' if e['names'] else ''))
                continue
            if o < at:
                print(f'  // +{o:#05x}: inside the field before, also read as {sorted(w for w in e["w"] if w != "lea")} bytes')
                continue
            if o > at:
                print(f'  char pad_{at:02x}[{o - at}];')
            decl, size, note = field_decl(o, e, used)
            if o + size > end[cls]:
                size = end[cls] - o
            print(f'  {decl};  // {note}')
            at = o + size
        if end[cls] > at:
            print(f'  char pad_{at:02x}[{end[cls] - at}];')
        print('};')
    print('\n#pragma pack(pop)')


def main():
    args = sys.argv[1:]
    exe = ROOT / 'game' / 'install' / 'MCX.EXE'
    if '--exe' in args:
        i = args.index('--exe')
        exe = Path(args[i + 1])
        del args[i:i + 2]
    if not args:
        raise SystemExit(__doc__)
    c = Code(exe)
    if args[0] == '--header':
        write_header(c, args[1:])
        return
    if args == ['--hierarchy']:
        print('| Class | Size | Built as (base first) | Sites |')
        print('|---|---|---|---|')
        seen = defaultdict(lambda: [set(), set(), 0])
        for size, chain in constructions(c):
            e = seen[chain[-1]]
            if size:
                e[0].add(size)
            e[1].add(' > '.join(chain))
            e[2] += 1
        for cls in sorted(seen):
            sz, chains, n = seen[cls]
            print(f'| {cls} | {", ".join(f"{s:#x}" for s in sorted(sz))} | {"; ".join(sorted(chains))} | {n} |')
        return
    built = constructions(c)
    for cls in args:
        table, n_methods = class_table(c, cls)
        sz = sorted({size for size, chain in built if chain and chain[-1] == cls and size})
        chains = sorted({' > '.join(chain) for size, chain in built if chain[-1] == cls})
        base = sorted({chain[chain.index(cls) - 1] for _, chain in built if cls in chain[1:]})
        print(f'## {cls}\n')
        print(f'- size: {", ".join(f"{s} ({s:#x})" for s in sz) or "no new of it found"}')
        print(f'- base, from the constructors\' order: {", ".join(base) or "none"}')
        print(f'- built as: {"; ".join(chains[:8]) or "never with new"}')
        print(f'- methods read: {n_methods}\n')
        print('| Offset | Width | Reads | Writes | Accessor name | INI key | Methods |')
        print('|---|---|---|---|---|---|---|')
        for off in sorted(table):
            e = table[off]
            widths = ', '.join(str(w) for w in sorted(e['w'], key=str)) + (' (x87)' if e['x87'] else '')
            by = sorted(e['by'])
            shown = ', '.join(by[:4]) + (f' (+{len(by) - 4})' if len(by) > 4 else '')
            print(f'| {off:#06x} | {widths} | {e["r"]} | {e["wr"]} | {", ".join(sorted(e["names"]))} | {", ".join(sorted(e["keys"]))} | {shown} |')
        print()


if __name__ == '__main__':
    main()
