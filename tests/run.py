"""python -I tests/run.py : builds and runs the tests that need no game (Visual C++), builds an empty mod for each version of the game and for all of them
(devkitA64), and looks at the files that come out. Must end with ALL OK."""
import glob
import hashlib
import os
import re
import struct
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, 'build_tools'))
import sdk  # noqa: E402

ON_PC = ['arm64_test', 'pose_test', 'base_test', 'botw_test', 'ui_test']

vc = sorted(glob.glob(r'C:\Program Files*\Microsoft Visual Studio\*\*\VC\Auxiliary\Build\vcvars64.bat'))
if not vc:
    sys.exit('no Visual C++ found')


def on_pc(name, tmp):                                      # builds and runs tests/<name>.cpp
    bat = os.path.join(tmp, name + '.bat')
    with open(bat, 'w') as f:
        f.write(f'@call "{vc[-1]}" >nul 2>nul\n@cl /nologo /std:c++20 /EHsc /O2 /W3 /wd4244 /utf-8 /DMOD_DEV=1 /FI"{HERE}\\pc.hpp" /I "{ROOT}\\src" "/I{ROOT}\\targets\\switch" "{HERE}\\{name}.cpp" /Fe:"{tmp}\\{name}.exe" /Fo:"{tmp}\\\\"\n')
    r = subprocess.run(['cmd', '/c', bat], capture_output=True, text=True, cwd=tmp)
    if r.returncode == 0:
        r = subprocess.run([os.path.join(tmp, name + '.exe')], capture_output=True, text=True)
    return f'-- {name}\n{r.stdout.strip()}{"" if r.returncode in (0, 1) else f" STOPPED with {r.returncode:#x}"}', r.returncode == 0


def numbers_ok():                                          # no place twice in a column: a sign of a slip of the pen
    with open(os.path.join(ROOT, 'targets', 'switch', 'game', 'addresses.hpp'), encoding='utf-8') as f:
        rows = re.findall(r'^inline constexpr Number (\w+)\{([^}]*)\};', f.read(), re.M)
    good = len(rows) > 100
    for column in range(4):
        seen = {}
        for name, values in rows:
            v = values.split(',')[column].strip()
            if v != 'kAbsent' and seen.setdefault(int(v, 16), name) != name:
                print(f'addresses.hpp: {name} and {seen[int(v, 16)]} are both {v} in column {column}')
                good = False
    print(f'numbers: {len(rows)} names, {"ok" if good else "WRONG"}')
    return good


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


def rights_ok(path):                                       # main.npdm: its two halves are where the head says, and it may map memory (0x74, 0x75)
    b = open(path, 'rb').read()
    aci, aci_size, acid, acid_size = struct.unpack_from('<4I', b, 0x70)
    good = b[:4] == b'META' and b[acid + 0x200:acid + 0x204] == b'ACID' and b[aci:aci + 4] == b'ACI0'
    good = good and aci + aci_size == len(b) and acid + acid_size == aci and struct.unpack_from('<Q', b, aci + 0x10)[0] == 0x01007EF00011E000
    kernel, size = struct.unpack_from('<2I', b, aci + 0x30)
    words = struct.unpack_from(f'<{size // 4}I', b, aci + kernel)
    calls = {(w >> 29) * 24 + n for w in words if w & 0x1F == 0xF for n in range(24) if w >> 5 >> n & 1}
    return good and {0x01, 0x29, 0x74, 0x75} <= calls


def empty_mod(tmp, versions):
    out = os.path.join(tmp, 'out' + '_'.join(versions))
    if not sdk.build(out, 'Empty', [os.path.join(tmp, 'empty')], versions=versions):
        return False
    good = module_ok(os.path.join(out, 'exefs', 'subsdk9')) and rights_ok(os.path.join(out, 'exefs', 'main.npdm'))
    if not good:
        print(f'{versions}: subsdk9 or main.npdm is WRONG')
    return good


with tempfile.TemporaryDirectory() as tmp:
    os.makedirs(os.path.join(tmp, 'empty'))
    with open(os.path.join(tmp, 'empty', 'main.cpp'), 'w') as f:
        f.write('#include "base/log.hpp"\nvoid ModMain() { base::Log("started"); }\n')
    with ThreadPoolExecutor(4) as pc, ThreadPoolExecutor(2) as console:
        tests = [pc.submit(on_pc, name, tmp) for name in ON_PC]
        builds = [console.submit(empty_mod, tmp, v) for v in [sdk.VERSIONS, *((v,) for v in sdk.VERSIONS)]]
    print('\n'.join(t.result()[0] for t in tests))
    ok = all([t.result()[1] for t in tests] + [b.result() for b in builds])
ok = numbers_ok() and ok
ok = ok and sdk.release_name('Randomizer', '1.1.1') == 'Randomizer-1.1.1-SWITCH-1.9.0-EMU'
ok = ok and sdk.release_name('Randomizer', '1.2.0', versions=sdk.VERSIONS) == 'Randomizer-1.2.0-SWITCH-EMU'
print('ALL OK' if ok else 'FAILED')
sys.exit(not ok)
