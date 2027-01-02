"""python -I tests/run.py : builds and runs the tests that need no game (Visual C++), builds an empty mod for each version of the game and for all of them
(devkitA64), and looks at the files that come out. Must end with ALL OK.
--pc: leaves out what needs devkitA64, for GitHub. It doesn't count as a test of the SDK."""
import contextlib
import glob
import hashlib
import io
import os
import re
import struct
import subprocess
import sys
import tempfile
import zipfile
import zlib
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, 'build_tools'))
import sdk  # noqa: E402
sys.path.insert(0, HERE)
import game  # noqa: E402

with open(os.path.join(ROOT, 'targets', 'switch', 'game', 'number.hpp'), encoding='utf-8') as numbers:
    COLUMNS = re.search(r'enum Column[^{]*{([^}]*)}', numbers.read())[1].count(',')       # without kNoColumn
PC_ONLY = '--pc' in sys.argv
ON_PC = ['arm64_test', 'ppc_test', 'pose_test', 'base_test', 'botw_test', 'calls_test', 'save_test', 'talk_test', 'ui_test', 'inspector_test']
CONSOLE_ONLY = ('base/hook.hpp', 'botw/proc.hpp', 'botw/table.hpp', 'botw/actors.hpp', 'botw/link_twin.hpp',
                'botw/puppet.hpp')                         # need the console's compiler
FOR_EACH_COLUMN = ['calls_test', 'save_test', 'talk_test']   # once for each version of the game

vc = sorted(glob.glob(r'C:\Program Files*\Microsoft Visual Studio\*\*\VC\Auxiliary\Build\vcvars64.bat'))
if not vc:
    sys.exit('no Visual C++ found')


def on_pc(name, tmp):                                      # builds and runs tests/<name>.cpp
    bat = os.path.join(tmp, name + '.bat')
    with open(bat, 'w') as f:
        f.write(f'@call "{vc[-1]}" >nul 2>nul\n@cl /nologo /std:c++20 /EHsc /O2 /W3 /wd4244 /utf-8 /DMOD_DEV=1 /FI"{HERE}\\pc.hpp" '
                f'/I "{ROOT}\\src" "/I{ROOT}\\targets\\switch" "{HERE}\\{name}.cpp" /Fe:"{tmp}\\{name}.exe" /Fo:"{tmp}\\\\"\n')
    r = subprocess.run(['cmd', '/c', bat], capture_output=True, text=True, cwd=tmp)
    if r.returncode == 0:
        runs = [[], *([str(column)] for column in range(1, COLUMNS))] if name in FOR_EACH_COLUMN else [[]]
        done = [subprocess.run([os.path.join(tmp, name + '.exe'), *args], capture_output=True, text=True) for args in runs]
        r = next((d for d in done if d.returncode), done[0])
        if r is not done[0]:
            name += f', column {done.index(r)}'
        elif len(runs) > 1:
            name += f', in {len(runs)} columns'
    return f'-- {name}\n{r.stdout.strip()}{"" if r.returncode in (0, 1) else f" STOPPED with {r.returncode:#x}"}', r.returncode == 0


def headers_ok(tmp):                                       # each alone, without pc.hpp: the tests of a mod include them on the PC, too
    at = os.path.join(tmp, 'each_header')
    os.makedirs(at)
    names = [f'{d}/{f}' for d in ('base', 'botw', 'ui') for f in sorted(os.listdir(os.path.join(ROOT, 'src', d))) if f.endswith('.hpp')]
    names = [n for n in names if n not in CONSOLE_ONLY]
    for n in names:
        with open(os.path.join(at, n.replace('/', '_')[:-4] + '.cpp'), 'w') as f:
            f.write(f'#include "{n}"\n')
    with open(os.path.join(at, 'all.bat'), 'w') as f:
        f.write(f'@call "{vc[-1]}" >nul 2>nul\n@cl /nologo /std:c++20 /EHsc /W3 /wd4244 /utf-8 /MP4 /Zs /I "{ROOT}\\src" "/I{ROOT}\\targets\\switch" *.cpp\n')
    r = subprocess.run(['cmd', '/c', os.path.join(at, 'all.bat')], capture_output=True, text=True, cwd=at)
    bad = sorted({line.strip() for line in r.stdout.splitlines() if ' error ' in line})
    return '\n'.join([*bad, f'{len(names)} headers on the PC: {"FAILED" if r.returncode else "ok"}']), r.returncode == 0


def numbers_ok():                                          # no place twice in a column: a sign of a slip of the pen
    with open(os.path.join(ROOT, 'targets', 'switch', 'game', 'addresses.hpp'), encoding='utf-8') as f:
        rows = re.findall(r'^inline constexpr Number (\w+)\{([^}]*)\};', f.read(), re.M)
    good = len(rows) > 100
    for column in range(COLUMNS):
        seen = {}
        for name, values in rows:
            v = values.split(',')[column].strip()
            if v != 'kAbsent' and seen.setdefault(int(v, 16), name) != name:
                print(f'addresses.hpp: {name} and {seen[int(v, 16)]} are both {v} in column {column}')
                good = False
    print(f'numbers: {len(rows)} names, {"ok" if good else "WRONG"}')
    return good


def lines_ok():                                            # one thing per line: none longer than 160
    long = []
    for top in ('src', 'targets', 'tests', 'build_tools', 'example'):
        for folder, _, names in os.walk(os.path.join(ROOT, top)):
            if os.path.join('build_tools', 'zig') in folder:   # not ours
                continue
            for name in names:
                if name.endswith(('.cpp', '.hpp', '.py')):
                    with open(os.path.join(folder, name), encoding='utf-8') as f:
                        long += [f'{name}:{n} is too long' for n, line in enumerate(f, 1) if len(line.rstrip('\n')) > 160]
    print('\n'.join(long) or 'length of lines: ok')
    return not long


def module_ok(path):                                       # subsdk9: three parts one after the other, on pages, with the right hashes
    b = open(path, 'rb').read()
    good, end, place = b[:4] == b'NSO0', 0x101, 0
    for i in range(3):
        at, to, size, _ = struct.unpack_from('<4I', b, 0x10 + 16 * i)
        packed, = struct.unpack_from('<I', b, 0x60 + 4 * i)
        good = good and at == end and packed == size and to % 0x1000 == 0 and to >= place
        good = good and hashlib.sha256(b[at:at + size]).digest() == b[0xA0 + 32 * i:0xC0 + 32 * i]
        end, place = at + size, to + size
    return good and end == len(b)


def empty_mod(tmp, versions):
    out = os.path.join(tmp, 'out' + '_'.join(versions))
    if not sdk.build(out, 'Empty', [os.path.join(tmp, 'empty')], versions=versions):
        return False
    good = module_ok(os.path.join(out, 'exefs', 'subsdk9')) and os.listdir(os.path.join(out, 'exefs')) == ['subsdk9']
    if not good:
        print(f'{versions}: subsdk9 is WRONG, or not alone in exefs')
    return good


def build_id_ok(tmp):                                      # a header from anywhere makes another number, the same sources the same one
    mod, headers = os.path.join(tmp, 'numbered'), os.path.join(tmp, 'headers')
    os.makedirs(mod)
    os.makedirs(os.path.join(headers, 'out'))

    def number(value, *defines, where=headers, name='value.hpp'):
        with open(os.path.join(where, name), 'w') as f:
            f.write(f'#define VALUE {value}\n')
        return sdk.build_id(os.path.join(headers, 'out'), 'Numbered', [mod], [headers], defines)
    one, two, again, test = number(1), number(2), number(1), number(1, '-DMOD_DEV=1')
    good = len({one, two, test}) == 3 and one == again == number(3, where=os.path.join(headers, 'out'))
    beside = [number(value, where=mod, name=name) for name in ('value.h', 'value.inc') for value in (1, 2)]
    good = good and len({one, *beside}) == 5
    print('build id: ' + ('ok' if good else 'WRONG'))
    return good


def old_module_ok(tmp):                                    # a build that fails leaves nothing that could be taken for its result
    mod, out = os.path.join(tmp, 'broken'), os.path.join(tmp, 'broken_out')
    os.makedirs(mod)
    os.makedirs(os.path.join(out, 'exefs'))
    for name in ('subsdk9', 'main.npdm'):
        open(os.path.join(out, 'exefs', name), 'w').close()
    with open(os.path.join(mod, 'main.S'), 'w') as f:
        f.write('.error "on purpose"\n')
    printed = io.StringIO()
    with contextlib.redirect_stdout(printed):
        built = sdk.build(out, 'Broken', [mod])
    good = not built and not os.listdir(os.path.join(out, 'exefs'))
    print('a failed build: ' + ('ok' if good else 'WRONG'))
    return good


def game_ok(tmp):                                          # tests/game.py takes care of someone's saves and settings
    user = os.path.join(tmp, 'eden', 'user')
    save = os.path.join(user, 'nand', 'user', 'save', '0', '1', f'{game.GAME_ID:016X}')
    config = os.path.join(user, 'config', 'qt-config.ini')
    os.makedirs(save)
    os.makedirs(os.path.dirname(config))

    def write(text):
        with open(os.path.join(save, 'game.sav'), 'w') as f:
            f.write(text)

    def is_there(text):
        with open(os.path.join(save, 'game.sav')) as f:
            return f.read() == text and os.listdir(os.path.dirname(save)) == [os.path.basename(save)]
    write('good')
    good = game.keep_saves(user) == [save]
    write('changed')
    game.put_back(user)
    good = good and is_there('good')
    game.keep_saves(user)
    write('changed')                                       # and the test was stopped here
    game.keep_saves(user)
    game.put_back(user)
    good = good and is_there('good')
    good = good and game.is_inside(save, user) and game.is_inside(user, user) and not game.is_inside(user + '2', user)
    good = good and not game.is_inside(os.path.join(user, '..', 'x'), user)
    with open(config, 'w') as f:
        f.write(f'speed_limit\\default=true\nspeed_limit=100\n1\\title_id=5\n1\\disabled\\size=0\n2\\title_id={game.GAME_ID}\n'
                '2\\disabled\\size=1\n2\\disabled\\1\\d=A mod\nnand_directory=C:/elsewhere\n')
    for _ in range(2):                                     # a second time changes nothing more
        game.choose(config, '1.8.2')
        with open(config) as f:
            lines = f.read().split('\n')
        off = [line.split('=')[1] for line in lines if re.match(r'2\\disabled\\\d+\\d=', line)]
        good = good and off == [f'Update@{u}' for v, u in game.UPDATES.items() if u and v != '1.8.2']
        good = good and '1\\disabled\\size=0' in lines and f'2\\disabled\\size={len(off)}' in lines and 'speed_limit=200' in lines
    try:
        game.user_folder(os.path.join(tmp, 'eden'))
        good = False
    except SystemExit:                                     # its nand folder is someone else's
        pass
    good = good and tuple(game.UPDATES) == sdk.VERSIONS
    print('tests/game.py: ' + ('ok' if good else 'WRONG'))
    return good


def two_mods(tmp):
    mods = []
    for name, value in (('First', 1), ('Second', 2)):
        folder = os.path.join(tmp, 'together', name)
        os.makedirs(folder)
        with open(os.path.join(folder, 'main.cpp'), 'w') as f:
            f.write(f'#include "base/log.hpp"\n#include "botw/world.hpp"\n#ifdef SHARED\ninline int Number() {{ static int n = {value}; return ++n; }}\n#else\n'
                    f'namespace {{ int Number() {{ return OWN; }} }}\n#endif\n'
                    'void ModMain() { botw::StartWorld(); base::Log("%d", Number()); }\n')
        mods.append(sdk.Mod(name, [folder], defines=(f'-DOWN={value}',), versions=sdk.VERSIONS[:value]))
    return mods


def together_ok(tmp):                                      # several mods in one file
    out = os.path.join(tmp, 'together_out')
    good = sdk.build_together(out, 'Both', two_mods(tmp)) and module_ok(os.path.join(out, 'exefs', 'subsdk9'))
    with open(os.path.join(out, 'obj', 'together.cpp')) as f:
        good = good and 'RunsOneOf("1.9.0")) ModMain_First()' in f.read()
    print('several mods in one file: ' + ('ok' if good else 'WRONG'))
    return good


def inside_ok(tmp):                                        # the output may be in the folder of the sources, every time
    folder = os.path.join(tmp, 'inside')
    os.makedirs(folder)
    with open(os.path.join(folder, 'main.cpp'), 'w') as f:
        f.write('void ModMain() {}\n')
    out = os.path.join(folder, 'build')
    made = []
    for _ in range(2):
        good = sdk.build_together(out, 'Inside', [sdk.Mod('Only', [folder])])
        made.append(good and open(os.path.join(out, 'exefs', 'subsdk9'), 'rb').read())
    good = made[0] and made[0] == made[1]
    print('a build inside its sources: ' + ('ok' if good else 'WRONG'))
    return good


def shared_name_ok(tmp):                                   # two that share a name by accident are refused
    out = os.path.join(tmp, 'shared_out')
    printed = io.StringIO()
    with contextlib.redirect_stdout(printed):
        shared = sdk.build_together(out, 'Both', [sdk.Mod(m.name, m.sources, defines=('-DSHARED',)) for m in two_mods(tmp)])
    good = not shared and 'Number()' in printed.getvalue() and not os.listdir(os.path.join(out, 'exefs'))
    print('two mods with the same name in them: ' + ('ok' if good else 'WRONG\n' + printed.getvalue()))
    return good


def flag_names_ok(tmp):                                    # the file for ui::Inspector
    import flag_names
    packed = b'Yaz0' + struct.pack('>I', 9) + bytes(8) + b'\xe0abc' + b'\x40\x02'           # abc, then six more from three back
    b = flag_names.pack([b'One', b'Two', b'', b'One'])
    count, *places = struct.unpack_from('<5I', b)
    names = [b[p:b.index(b'\0', p)] for p in places[1::2]]
    good = (flag_names.yaz0(packed) == b'abcabcabc' and count == 2 and places[0] < places[2] and [zlib.crc32(n) for n in names] == places[0::2])
    texts = b''.join(n + b'\0' for n in (b'IsGet', b'Clear'))
    byml = b'YB\x02\0' + struct.pack('<3I', 0, 16, 0) + struct.pack('<4I', 2 << 8 | 0xC2, 16, 22, 28) + texts
    two = [('GameData/a.bin', b'first'), ('b.bin', byml)]
    names, files, data = b'', b'', b''
    for name, content in two:
        files += struct.pack('<4I', 0, 1 << 24 | len(names) // 4, len(data), len(data) + len(content))
        names += name.encode() + bytes(4 - len(name) % 4)
        data += content
    start = 0x20 + len(files) + 8 + len(names)
    head = b'SARC' + struct.pack('<HHIII', 0x14, 0xFEFF, start + len(data), start, 0x100) + b'SFAT' + struct.pack('<HHI', 12, len(two), 101)
    archive = head + files + b'SFNT' + bytes(4) + names + data
    good = good and flag_names.sarc(archive) == dict(two) and flag_names.names_in(byml) == [b'IsGet', b'Clear']
    print('flag_names.py: ' + ('ok' if good else 'WRONG'))
    return good


def wiiu_ok(tmp):                                          # the same empty mod for the Wii U, and that both consoles' tables have the same names
    def names(target, file):
        with open(os.path.join(ROOT, 'targets', target, 'game', file), encoding='utf-8') as f:
            return set(re.findall(r'^inline constexpr Number (\w+)\{', f.read(), re.M))
    lost = [n for file in ('addresses.hpp', 'layout.hpp') for n in sorted(names('switch', file) - names('wiiu', file))]
    if lost:
        print('targets/wiiu/game: missing are ' + ', '.join(lost))
    if PC_ONLY:
        return not lost
    out = os.path.join(tmp, 'wiiu')
    good = sdk.build(out, 'Empty', [os.path.join(tmp, 'empty')], target='wiiu')
    pack = os.path.join(out, 'cemu', 'Empty')
    good = good and sorted(os.listdir(pack)) == ['patch_mod.asm', 'rules.txt']
    if good:
        with open(os.path.join(pack, 'patch_mod.asm')) as f:
            text = f.read()
        good = 'moduleMatches = 0x6267BFD0' in text and re.search(r'^0x03C70404 = ba _start$', text, re.M | re.I)
        with open(os.path.join(pack, 'rules.txt')) as f:
            good = good and '[RAM]\nmapping0 = 0x10000000-0x58000000\n' in f.read()       # up to where game_module.cpp asks for
    print('Wii U: ' + ('ok' if good else 'WRONG'))
    return bool(good) and not lost


def zip_ok(tmp):
    out = os.path.join(tmp, 'zip')
    os.makedirs(os.path.join(out, 'exefs'))
    for name in ('subsdk9', 'main.npdm'):                  # only the first belongs in it
        with open(os.path.join(out, 'exefs', name), 'w') as f:
            f.write(name)
    path = sdk.pack(out, 'A mod', 'Numbered', '1.0.0')
    with zipfile.ZipFile(path) as z:
        good = os.path.basename(path) == 'Numbered-1.0.0-SWITCH-1.9.0-EMU.zip' and z.namelist() == ['A mod/exefs/subsdk9']
    pack = os.path.join(out, 'cemu', 'Numbered')
    os.makedirs(pack)
    for name in ('patch_mod.asm', 'rules.txt', 'mod.elf'):  # the last doesn't belong in it
        with open(os.path.join(pack, name), 'w') as f:
            f.write(name)
    path = sdk.pack(out, 'A mod', 'Numbered', '1.0.0', 'wiiu')
    with zipfile.ZipFile(path) as z:
        good = good and os.path.basename(path) == 'Numbered-1.0.0-WIIU-EMU.zip' and z.namelist() == ['A mod/patch_mod.asm', 'A mod/rules.txt']
    print('zip: ' + ('ok' if good else 'WRONG'))
    return good


with tempfile.TemporaryDirectory() as tmp:
    os.makedirs(os.path.join(tmp, 'empty'))
    with open(os.path.join(tmp, 'empty', 'main.cpp'), 'w') as f:
        f.write('#include "base/log.hpp"\nvoid ModMain() { base::Log("started"); }\n')
    with ThreadPoolExecutor(4) as pc, ThreadPoolExecutor(2) as console:
        tests = [pc.submit(on_pc, name, tmp) for name in ON_PC] + [pc.submit(headers_ok, tmp)]
        builds = [] if PC_ONLY else [console.submit(empty_mod, tmp, v) for v in [sdk.VERSIONS, *((v,) for v in sdk.VERSIONS)]]
        builds += [console.submit(f, tmp) for f in (build_id_ok, zip_ok, flag_names_ok, wiiu_ok)]
        if not PC_ONLY:
            builds += [console.submit(f, tmp) for f in (together_ok, inside_ok)]
    print('\n'.join(t.result()[0] for t in tests))
    ok = all([t.result()[1] for t in tests] + [b.result() for b in builds])
ok = (PC_ONLY or subprocess.run([sys.executable, '-I', os.path.join(ROOT, 'example', 'build.py')]).returncode == 0) and ok
ok = numbers_ok() and ok
with tempfile.TemporaryDirectory() as folder:
    ok = (PC_ONLY or (old_module_ok(folder) and shared_name_ok(folder))) and ok
    ok = game_ok(folder) and ok
ok = lines_ok() and ok
ok = ok and sdk.release_name('Randomizer', '1.1.1') == 'Randomizer-1.1.1-SWITCH-1.9.0-EMU'
ok = ok and sdk.release_name('Randomizer', '1.2.0', versions=sdk.VERSIONS) == 'Randomizer-1.2.0-SWITCH-EMU'
print(('OK, without the builds' if PC_ONLY else 'ALL OK') if ok else 'FAILED')
sys.exit(not ok)
