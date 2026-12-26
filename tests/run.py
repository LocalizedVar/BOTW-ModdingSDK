"""python -I tests/run.py : builds and runs the tests of moved instructions and of poses (Visual C++), and builds an empty mod for each version of the game and
for all of them (devkitA64). Must end with ALL OK."""
import glob
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, 'build_tools'))
import sdk  # noqa: E402

vc = sorted(glob.glob(r'C:\Program Files*\Microsoft Visual Studio\*\*\VC\Auxiliary\Build\vcvars64.bat'))
if not vc:
    sys.exit('no Visual C++ found')


def on_pc(name, tmp):                                      # builds and runs tests/<name>.cpp
    bat = os.path.join(tmp, name + '.bat')
    with open(bat, 'w') as f:
        f.write(f'@call "{vc[-1]}" >nul 2>nul\n@cl /nologo /std:c++20 /EHsc /O2 /W3 /wd4244 /I "{ROOT}\\src" "{HERE}\\{name}.cpp" /Fe:"{tmp}\\{name}.exe" /Fo:"{tmp}\\\\"\n')
    r = subprocess.run(['cmd', '/c', bat], capture_output=True, text=True, cwd=tmp)
    if r.returncode == 0:
        r = subprocess.run([os.path.join(tmp, name + '.exe')], capture_output=True, text=True)
    return r.stdout.strip(), r.returncode == 0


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


with tempfile.TemporaryDirectory() as tmp:
    with ThreadPoolExecutor(2) as ex:
        done = list(ex.map(lambda n: on_pc(n, tmp), ['arm64_test', 'pose_test']))
    print('\n'.join(text for text, _ in done))
    ok = all(good for _, good in done)
    os.makedirs(os.path.join(tmp, 'empty'))
    with open(os.path.join(tmp, 'empty', 'main.cpp'), 'w') as f:
        f.write('#include "base/log.hpp"\nvoid ModMain() { base::Log("started"); }\n')
    with ThreadPoolExecutor(3) as ex:
        ok = all(list(ex.map(lambda v: sdk.build(os.path.join(tmp, 'out' + '_'.join(v)), 'Empty', [os.path.join(tmp, 'empty')], versions=v),
                             [sdk.VERSIONS, *((v,) for v in sdk.VERSIONS)]))) and ok
ok = numbers_ok() and ok
ok = ok and sdk.release_name('Randomizer', '1.1.1') == 'Randomizer-1.1.1-SWITCH-1.9.0-EMU'
ok = ok and sdk.release_name('Randomizer', '1.2.0', versions=sdk.VERSIONS) == 'Randomizer-1.2.0-SWITCH-EMU'
print('ALL OK' if ok else 'FAILED')
sys.exit(not ok)
