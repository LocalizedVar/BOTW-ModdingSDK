"""Builds a mod for the Wii U version in Cemu: a graphic pack. sdk.build(..., target='wiiu') comes here.

A graphic pack's patch is a text with instructions. Ours has the whole mod in it as numbers, and a short start: it takes memory for the mod's
variables, puts the real addresses into the code (only Cemu knows where it lies), and calls the mod. Then the game starts as usual.

Needs zig, only for its compiler and linker:  py -3.12 -m pip install --target build_tools/zig ziglang==0.17.1
"""
import glob
import os
import re
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
BASE = os.path.join(ROOT, 'targets', 'wiiu', 'base')
MACHINE = ['--target=powerpc-linux-musleabihf', '-mcpu=750']
CODE = ['-std=c++20', '-O2', '-g0', '-fvisibility=hidden', '-ffunction-sections', '-fdata-sections', '-fno-exceptions', '-fno-rtti',
        '-fno-threadsafe-statics', '-fno-asynchronous-unwind-tables', '-fno-unwind-tables', '-fno-math-errno', '-fno-strict-aliasing', '-fno-builtin',
        '-fno-pic', '-fno-stack-protector', '-fno-sanitize=all', '-Wall', '-Wextra', '-Wno-unused-parameter', '-Wno-missing-braces',
        '-Wno-invalid-offsetof', '-Wno-atomic-alignment', '-Wno-unused-but-set-variable', '-DCONSOLE_BUILD=1', '-DWIIU_BUILD=1']
CHECKSUM = 0x6267BFD0                                  # of the game's program, 1.5.0 in every region
TITLES = '00050000101C9300,00050000101C9400,00050000101C9500'
VARIABLES = 0x40000000                                 # where the linker puts what has no content yet: memory of its own, not in the patch
ADDR32, LO, HI, HA = 1, 4, 5, 6                        # how an address stands in the code (ELF for PowerPC)
NEAR = (10, 11, 26)                                    # from one place of ours to another: no matter where all of it is


def zig():
    for path in (os.environ.get('ZIG'), *glob.glob(os.path.join(HERE, 'zig', 'ziglang', 'zig*'))):
        if path and os.path.isfile(path):
            return path
    try:
        import ziglang
        return os.path.join(os.path.dirname(ziglang.__file__), 'zig.exe' if os.name == 'nt' else 'zig')
    except ImportError:
        sys.exit('no zig: py -3.12 -m pip install --target build_tools/zig ziglang==0.17.1')


def environment():                                     # its cache beside it, not in the user's folders
    cache = os.path.join(HERE, 'zig', 'cache')
    return {**os.environ, 'ZIG_GLOBAL_CACHE_DIR': cache, 'ZIG_LOCAL_CACHE_DIR': cache}


def run(args):
    return subprocess.run([zig(), *args], capture_output=True, text=True, env=environment())


def compile_file(path, flags, obj):
    """Compiles a file to `obj`. Without what Cemu gets wrong.

    Cemu 2.6 translates the instruction that ends every atomic change, stwcx. rS, rA, rB, so that rA is another one afterwards: rA + rB. All that
    the function then reads and writes through rA goes astray, and only once Cemu has translated it, some calls later. With 0 as rA all is well.
    """
    command = [zig(), 'c++', *MACHINE, *(CODE if not path.endswith('.S') else []), *flags]
    r = run([*command[1:], '-c', path, '-o', obj])
    if r.returncode or path.endswith('.S'):
        return r
    with open(obj, 'rb') as f:
        code = f.read()
    if not any(goes_wrong(w) for w, in struct.iter_unpack('>I', code[:len(code) & ~3])):
        return r
    text = obj + '.s'
    again = run([*command[1:], '-S', path, '-o', text])
    if again.returncode:
        return again
    with open(text, encoding='utf-8') as f:
        lines = f.read()
    with open(text, 'w', encoding='utf-8', newline='\n') as f:
        f.write(re.sub(r'(?m)^\s*stwcx\.\s+r?(\d+),\s*r?([1-9]\d*),\s*r?(\d+)', r'\tadd \3, \2, \3\n\tstwcx. \1, 0, \3\n\tsubf \3, \2, \3', lines))
    again = run(['cc', *MACHINE, '-c', text, '-o', obj])
    return again if again.returncode else r


def goes_wrong(word):
    return word & 0xFC0007FF == 0x7C00012D and word >> 16 & 31 != 0


def system_functions():
    """The functions in cafe.hpp: name -> library"""
    out, library = {}, None
    with open(os.path.join(BASE, 'cafe.hpp'), encoding='utf-8') as f:
        for line in f:
            if m := re.match(r'// library: (\w+)', line):
                library = m[1]
            elif library and (m := re.match(r'[\w:][\w:*& ]*?\b(\w+)\(', line)):
                out[m[1]] = library
    return out


class Elf:                                             # 32 bits, big-endian
    def __init__(self, data):
        self.data = data
        assert data[:6] == b'\x7fELF\1\2', 'not a big-endian ELF file of 32 bits'
        at, = struct.unpack_from('>I', data, 0x20)
        size, count, names = struct.unpack_from('>HHH', data, 0x2E)
        # name, kind, flags, address, place in the file, size, link, info, alignment, size of one
        self.sections = [struct.unpack_from('>10I', data, at + i * size) for i in range(count)]
        self.names = self.sections[names]

    def text(self, table, at):
        start = table[4] + at
        return self.data[start:self.data.index(b'\0', start)].decode()

    def content(self, s):
        return self.data[s[4]:s[4] + s[5]]

    def symbols(self):
        """(name, address, section) of all"""
        for s in self.sections:
            if s[1] == 2:
                for at in range(0, s[5], 16):
                    name, value, _, _, _, section = struct.unpack_from('>IIIBBH', self.data, s[4] + at)
                    yield self.text(self.sections[s[6]], name), value, section

    def relocations(self):
        """(place, kind, address) of all in what gets loaded"""
        for s in self.sections:
            if s[1] == 4 and self.sections[s[7]][2] & 2:
                table = self.sections[s[6]]
                for at in range(0, s[5], 12):
                    place, info, add = struct.unpack_from('>IIi', self.data, s[4] + at)
                    value, = struct.unpack_from('>I', self.data, table[4] + (info >> 8) * 16 + 4)
                    yield place, info & 0xFF, (value + add) & 0xFFFFFFFF


SCRIPT = '''SECTIONS {
    . = 0;
    .imports : { *(.imports) }
    .text : { KEEP(*(.text.stubs)) *(.text .text.*) }
    . = ALIGN(256);
    .rodata : { *(.rodata .rodata.* .sdata2 .sdata2.*) }
    . = ALIGN(8);
    .init_array : { g_ConstructorsBegin = .; KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*))) KEEP(*(.init_array)) g_ConstructorsEnd = .; }
    .data : { *(.data .data.* .sdata .sdata.*) }
    . = 0x40000000;
    .bss : { *(.bss .bss.* .sbss .sbss.* COMMON) }
    /DISCARD/ : { *(.comment) *(.eh_frame*) *(.gnu*) *(.note*) }
}
'''

START = '''_start:
stwu r1, -0x60(r1)
mflr r0
stw r0, 0x64(r1)
stw r3, 0x10(r1)
stw r4, 0x14(r1)
stw r5, 0x18(r1)
stw r6, 0x1C(r1)
stw r7, 0x20(r1)
stw r8, 0x24(r1)
stw r9, 0x28(r1)
stw r10, 0x2C(r1)
stw r31, 0x30(r1)
stw r30, 0x34(r1)
li r3, 1
bl import.coreinit.MEMGetBaseHeapHandle
lis r4, {size_high}
ori r4, r4, {size_low}
li r5, 0x1000
bl import.coreinit.MEMAllocFromExpHeapEx
mr. r30, r3
beq _leave
lis r5, {size_high}
ori r5, r5, {size_low}
rlwinm r5, r5, 30, 2, 31
mtctr r5
addi r6, r3, -4
li r0, 0
_clear:
stwu r0, 4(r6)
bdnz _clear
lis r31, _image@ha
addi r31, r31, _image@l
lis r4, _table@ha
addi r4, r4, _table@l
lis r5, _tableEnd@ha
addi r5, r5, _tableEnd@l
_next:
cmplw r4, r5
bge _done
lwz r6, 0(r4)
lwz r7, 4(r4)
addi r4, r4, 8
rlwinm r8, r6, 4, 28, 31
rlwinm r6, r6, 0, 4, 31
add r6, r6, r31
rlwinm. r9, r7, 0, 1, 1
rlwinm r7, r7, 0, 2, 31
bne _variable
add r7, r7, r31
b _kind
_variable:
add r7, r7, r30
_kind:
cmpwi r8, 0
beq _whole
cmpwi r8, 1
beq _half
cmpwi r8, 2
beq _high
addis r7, r7, 1
addi r7, r7, -0x8000
_high:
rlwinm r7, r7, 16, 16, 31
_half:
sth r7, 0(r6)
b _next
_whole:
stw r7, 0(r6)
b _next
_done:
mr r3, r31
lis r4, {image_high}
ori r4, r4, {image_low}
bl import.coreinit.DCFlushRange
mr r3, r31
lis r4, {image_high}
ori r4, r4, {image_low}
bl import.coreinit.ICInvalidateRange
bl _image+0x{module_start:X}
_leave:
lwz r3, 0x10(r1)
lwz r4, 0x14(r1)
lwz r5, 0x18(r1)
lwz r6, 0x1C(r1)
lwz r7, 0x20(r1)
lwz r8, 0x24(r1)
lwz r9, 0x28(r1)
lwz r10, 0x2C(r1)
lwz r31, 0x30(r1)
lwz r30, 0x34(r1)
lwz r0, 0x64(r1)
mtlr r0
addi r1, r1, 0x60
lis r12, _game@ha
addi r12, r12, _game@l
mtctr r12
bctr
0x{after:08X} = _game:
0x{start:08X} = ba _start'''               # replaces mflr r0, which the lines before it have done


def link(out, objects):
    """The mod as one file. None if that fails."""
    known, want, have = system_functions(), set(), set()
    for path in objects:
        with open(path, 'rb') as f:
            for name, _, section in Elf(f.read()).symbols():
                if name:
                    (have if section else want).add(name)
    imports = sorted(n for n in want - have if n in known)
    stubs = os.path.join(out, 'obj', 'imports.S')
    with open(stubs, 'w') as f:
        f.write('.section .imports, "ax"\n' + ''.join(f'.globl {n}\n{n}: .long 0\n' for n in imports))
    script = os.path.join(out, 'obj', 'mod.ld')
    with open(script, 'w') as f:
        f.write(SCRIPT)
    r = run(['cc', *MACHINE, '-c', stubs, '-o', stubs + '.o'])
    if r.returncode:
        print(r.stderr)
        return None
    elf = os.path.join(out, 'mod.elf')
    r = run(['ld.lld', '-O0', '--gc-sections', '--emit-relocs', '-T', script, '-e', 'ModuleStart', '-Map=' + os.path.join(out, 'mod.map'), '-o', elf,
             *objects, stubs + '.o'])
    if r.stderr:
        print(r.stderr)
    if r.returncode:
        return None
    with open(elf, 'rb') as f:
        return Elf(f.read()), {n: known[n] for n in imports}


def numbers_as_text(numbers):                          # many in a line: the time Cemu takes grows with the square of the lines
    return ['.int ' + ','.join(f'0x{n:X}' for n in numbers[i:i + 128]) for i in range(0, len(numbers), 128)]


def patch(elf, imports):
    """The text of the patch, and how many bytes the mod takes: in it, and for its variables"""
    where = {name: value for name, value, section in elf.symbols() if name and section}
    loaded = [s for s in elf.sections if s[2] & 2 and s[5]]
    image = bytearray((max(s[3] + s[5] for s in loaded if s[3] < VARIABLES) + 3) & ~3)
    for s in loaded:
        if s[1] != 8:                                  # those without content are the variables
            assert s[3] + s[5] <= len(image), 'something with content is among the variables'
            image[s[3]:s[3] + s[5]] = elf.content(s)
        if s[2] & 4:
            assert not any(goes_wrong(w) for w, in struct.iter_unpack('>I', elf.content(s)[:s[5] & ~3])), 'an atomic change that Cemu gets wrong'
    variables = max([s[3] + s[5] - VARIABLES for s in loaded if s[3] >= VARIABLES] + [4])
    variables = (variables + 0xFFF) & ~0xFFF
    table = []
    for place, kind, value in elf.relocations():
        if kind in NEAR:
            continue
        kinds = {ADDR32: 0, LO: 1, HI: 2, HA: 3}
        assert kind in kinds, f'an address of an unknown kind: {kind}'
        now, = struct.unpack_from('>I' if kind == ADDR32 else '>H', image, place)
        assert now == {ADDR32: value, LO: value & 0xFFFF, HI: value >> 16, HA: (value + 0x8000) >> 16 & 0xFFFF}[kind], f'the address at {place:x} is wrong'
        assert value < len(image) + 1 or VARIABLES <= value <= VARIABLES + variables, f'{value:x} is outside'
        table += [place | kinds[kind] << 28, value]
    calls = {where[n]: f'b import.{library}.{n}' for n, library in imports.items() if n in where}
    with open(os.path.join(ROOT, 'targets', 'wiiu', 'game', 'addresses.hpp'), encoding='utf-8') as f:
        start = int(re.search(r'Number Start\{(0x[0-9a-f]+)\}', f.read())[1], 16)
    half = lambda v: {'high': v >> 16, 'low': v & 0xFFFF}
    numbers = {f'{name}_{k}': v for name, n in (('size', variables), ('image', len(image))) for k, v in half(n).items()}
    lines = ['[Mod]', f'moduleMatches = 0x{CHECKSUM:08X}', '.origin = codecave', '_image:']
    at = 0
    for call in [*sorted(calls), len(image)]:
        lines += numbers_as_text(struct.unpack_from(f'>{(call - at) // 4}I', image, at))
        lines += [calls[call]] if call in calls else []
        at = call + 4
    lines += ['_table:', *numbers_as_text(table), '_tableEnd:']
    lines += START.format(**numbers, module_start=where['ModuleStart'], start=start, after=start + 4).split('\n')
    return '\n'.join(lines) + '\n', len(image), variables


def finish(out, name, objects):
    """Makes out/cemu/<name> from the compiled files. True if all went well."""
    done = link(out, objects)
    if not done:
        return False
    text, size, variables = patch(*done)
    folder = os.path.join(out, 'cemu', name)
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, 'patch_mod.asm'), 'w', newline='\n') as f:
        f.write(text)
    with open(os.path.join(folder, 'rules.txt'), 'w', newline='\n') as f:
        f.write(f'[Definition]\ntitleIds = {TITLES}\nname = {name}\npath = "The Legend of Zelda: Breath of the Wild/Mods/{name}"\n'
                'description = A mod for version 1.5.0 (V208). Only one of these can run at a time, and not together with Extended Memory.\n'
                'version = 6\ndefault = 1\n'
                # 128 MB more than usual; targets/wiiu/base/game_module.cpp gives them to the game.
                '[RAM]\nmapping0 = 0x10000000-0x58000000\n')
    print(f'{name}: graphic pack, {size} bytes and {variables >> 10} KB of memory')
    return True
