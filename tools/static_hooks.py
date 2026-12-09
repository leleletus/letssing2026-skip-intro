#!/usr/bin/env python3
"""Static hooks for hosts whose code is read-only once loaded (peanuts-native on Android).

exlaunch installs its hooks at run time by writing into main. peanuts rewrites main and keeps it read-only, so this
build does it beforehand, the way code mods with their own module do (Luminescent Platinum): an exefs patch puts a
branch to each hook's Callback at the start of the hooked function, and the module carries each hook's trampoline.

  gen   SRC_DIR EXEFS_DIR OUT.s       every X::InstallAtOffset(Y) in SRC_DIR/*.cpp: a trampoline that runs the function's
                                      first instruction (checked: it does not depend on where it runs and leaves x16/x17
                                      alone) and jumps to its second one; the main module's base by a relocation
  ips   SRC_DIR EXEFS_DIR ELF OUT_DIR the patch for main (OUT_DIR/<build id>.ips32): at each hooked offset a branch to the
                                      Callback's address in ELF, at the distance between main and subsdk9 on the console

The console's loader places a process's modules one right after the other (rtld, main, subsdk0..subsdk9, sdk), each
rounded up to a page (peanuts' dm/tools/xmod.py), so subsdk9 starts at the sum of the sizes of main and of the
subsdk0..8 the game has. peanuts aims both kinds of cross-module reference again at its own layout (xmod rows).
"""
import os
import re
import struct
import subprocess
import sys

PAGE = 0x1000
NM = os.path.join(os.environ.get('DEVKITPRO', '/opt/devkitpro'), 'devkitA64/bin/aarch64-none-elf-nm')


def nso_header(path):
    head = open(path, 'rb').read(0x100)
    if head[:4] != b'NSO0':
        sys.exit(f'{path}: not an NSO')
    segs = [struct.unpack_from('<III', head, 0x10 + i * 0x10) for i in range(3)]   # file offset, memory offset, size
    bss = struct.unpack_from('<I', head, 0x3c)[0]
    end = max(segs[0][1] + segs[0][2], segs[1][1] + segs[1][2], segs[2][1] + segs[2][2] + bss)
    flags = struct.unpack_from('<I', head, 0xC)[0]
    sizes = struct.unpack_from('<III', head, 0x60)   # compressed sizes
    return {'head': head, 'segs': segs, 'flags': flags, 'csizes': sizes, 'size': (end + PAGE - 1) & ~(PAGE - 1),
            'build_id': head[0x40:0x60]}


def text_bytes(path, h):
    """main's text segment, decompressed"""
    fo, mo, size = h['segs'][0]
    data = open(path, 'rb')
    data.seek(fo)
    raw = data.read(h['csizes'][0])
    if h['flags'] & 1:
        import lz4.block
        return lz4.block.decompress(raw, uncompressed_size=size)
    return raw


def subsdk9_distance(exefs):
    """offset of subsdk9 from main on the console"""
    at = 0
    for m in ['main'] + [f'subsdk{i}' for i in range(9)]:
        p = os.path.join(exefs, m)
        if os.path.exists(p):
            at += nso_header(p)['size']
    return at


def constants(src):
    """name -> value of every `Name = 0x...` in the sources (offsets namespaces)"""
    out = {}
    for f in sorted(os.listdir(src)):
        if f.endswith(('.cpp', '.hpp')):
            for name, val in re.findall(r'\b(\w+)\s*=\s*(0x[0-9A-Fa-f]+)\b', open(os.path.join(src, f)).read()):
                out.setdefault(name, set()).add(int(val, 16))
    return out


def hooks(src):
    """[(hook name, offset)] of every X::InstallAtOffset(Y) outside #ifdef blocks that the static build leaves out"""
    consts = constants(src)
    out = []
    for f in sorted(os.listdir(src)):
        if not f.endswith('.cpp'):
            continue
        skip = []   # stack of booleans: inside a block the static build compiles out
        for line in open(os.path.join(src, f)):
            s = line.strip()
            m = re.match(r'#\s*if(n?)def\s+(\w+)', s)
            if m:
                # debug blocks (#ifdef COMPANION_DEBUG ...) and runtime-only blocks (#ifndef EXL_STATIC_HOOKS) are out
                off = (m.group(1) == '' and m.group(2) != 'EXL_STATIC_HOOKS') or (m.group(1) == 'n' and m.group(2) == 'EXL_STATIC_HOOKS')
                skip.append(off)
                continue
            if re.match(r'#\s*if\b', s):
                skip.append(False)
                continue
            if re.match(r'#\s*else\b', s) and skip:
                skip[-1] = not skip[-1]
                continue
            if re.match(r'#\s*endif\b', s) and skip:
                skip.pop()
                continue
            if any(skip):
                continue
            for name, arg in re.findall(r'\b(\w+)::InstallAtOffset\(\s*([\w:]+)\s*\)', line):
                if arg.startswith('0x'):
                    val = int(arg, 16)
                else:
                    vals = consts.get(arg.split('::')[-1])
                    if not vals or len(vals) != 1:
                        sys.exit(f'{f}: {name}: offset {arg} not found or ambiguous')
                    val = next(iter(vals))
                out.append((name, val))
    names = [n for n, _ in out]
    dup = {n for n in names if names.count(n) > 1}
    if dup:
        sys.exit(f'hooks installed twice: {sorted(dup)}')
    return out


def movable(insn):
    """why an instruction cannot run from the trampoline, or None"""
    if (insn & 0x7C000000) == 0x14000000: return 'b/bl'
    if (insn & 0x1F000000) == 0x10000000: return 'adr/adrp'
    if (insn & 0x3B000000) == 0x18000000: return 'ldr literal'
    if (insn & 0x7E000000) in (0x34000000, 0x36000000): return 'cbz/tbz'
    if (insn & 0xFF000010) == 0x54000000: return 'b.cond'
    if (insn & 0xFE000000) == 0xD6000000: return 'br/ret'
    if (insn & 0x1F000000) == 0x11000000: fields = (0, 5)            # add/sub immediate: Rd, Rn
    elif (insn & 0x3A000000) == 0x28000000: fields = (0, 5, 10)      # load/store pair: Rt, Rn, Rt2
    elif (insn & 0x3B000000) == 0x39000000: fields = (0, 5)          # load/store, unsigned offset: Rt, Rn
    elif (insn & 0x3B200C00) in (0x38000000, 0x38000400, 0x38000C00): fields = (0, 5)   # unscaled, post- and pre-index
    else: fields = (0, 5, 10, 16)                                     # anything else: every register field
    for shift in fields:
        if (insn >> shift) & 0x1F in (16, 17):
            return 'may use x16/x17'
    return None


def gen(src, exefs, out):
    main = os.path.join(exefs, 'main')
    h = nso_header(main)
    text = text_bytes(main, h)
    dist = subsdk9_distance(exefs)
    lines = ['// Generated by tools/static_hooks.py: do not edit. Build ID ' + h['build_id'][:16].hex().upper(),
             '    .hidden __module_start', '']
    table = []
    for i, (name, off) in enumerate(hooks(src)):
        insn = struct.unpack_from('<I', text, off)[0]
        why = movable(insn)
        if why:
            sys.exit(f'{name} (main+0x{off:x}): first instruction 0x{insn:08x} cannot move ({why})')
        back = off + 4
        if back >= 1 << 32:
            sys.exit(f'{name}: offset too large')
        lines += [f'    .section .text.exl_static.{name}, "ax", %progbits', '    .balign 4',
                  f'exl_static_tramp_{name}:   // main+0x{off:x}',
                  f'    .inst 0x{insn:08x}',
                  '    adrp x16, exl_static_main_ptr',
                  '    ldr x16, [x16, #:lo12:exl_static_main_ptr]',
                  f'    movz x17, #0x{back & 0xffff:x}',
                  f'    movk x17, #0x{back >> 16:x}, lsl #16',
                  '    add x16, x16, x17',
                  '    br x16', '']
        table.append((name, off))
    lines += ['    .section .data.exl_static, "aw", %progbits', '    .balign 8',
              '    .global exl_static_main_ptr', '    .hidden exl_static_main_ptr', 'exl_static_main_ptr:',
              f'    .quad __module_start - 0x{dist:x}   // main, at the console distance from subsdk9', '',
              '    .global exl_static_hook_count', '    .hidden exl_static_hook_count', 'exl_static_hook_count:', f'    .quad {len(table)}',
              '    .global exl_static_hooks', '    .hidden exl_static_hooks', 'exl_static_hooks:']
    for name, off in table:
        lines += [f'    .quad 0x{off:x}', f'    .quad exl_static_tramp_{name}']
    open(out, 'w').write('\n'.join(lines) + '\n')
    print(f'static_hooks: {len(table)} trampolines, subsdk9 at main+0x{dist:x}: {", ".join(n for n, _ in table)}')


def ips(src, exefs, elf, outdir):
    main = os.path.join(exefs, 'main')
    h = nso_header(main)
    text = text_bytes(main, h)
    dist = subsdk9_distance(exefs)
    syms = subprocess.run([NM, '-C', elf], check=True, capture_output=True, text=True).stdout.splitlines()
    records = []
    for name, off in hooks(src):
        found = [l for l in syms if re.search(rf'(^|::| ){name}::Callback\(', l) and l.split()[1] in 'tTwW']
        if len(found) != 1:
            sys.exit(f'{name}: Callback symbol found {len(found)} times in {elf}')
        cb = int(found[0].split()[0], 16)
        delta = dist + cb - off
        if not -(1 << 27) <= delta < (1 << 27):
            sys.exit(f'{name}: branch of {delta:#x} bytes out of range')
        insn = 0x14000000 | ((delta >> 2) & 0x3FFFFFF)
        records.append((off + 0x100, struct.pack('<I', insn)))   # IPS offsets count the NSO header
        print(f'  {name:24s} main+0x{off:x} -> subsdk9+0x{cb:x}  (was 0x{struct.unpack_from("<I", text, off)[0]:08x})')
    data = b'IPS32' + b''.join(struct.pack('>IH', o, len(d)) + d for o, d in records) + b'EEOF'
    os.makedirs(outdir, exist_ok=True)
    bid = h['build_id'].rstrip(b'\0')
    if len(bid) < 16: bid = h['build_id'][:16]
    path = os.path.join(outdir, bid.hex().upper() + '.ips')
    open(path, 'wb').write(data)
    print(f'static_hooks: {len(records)} branches in {path}')


if __name__ == '__main__':
    if len(sys.argv) == 5 and sys.argv[1] == 'gen':
        gen(*sys.argv[2:])
    elif len(sys.argv) == 6 and sys.argv[1] == 'ips':
        ips(*sys.argv[2:])
    else:
        sys.exit(__doc__)
