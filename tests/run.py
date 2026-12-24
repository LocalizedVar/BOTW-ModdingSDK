"""python -I tests/run.py : builds and runs the tests of moved instructions and of poses (Visual C++), and builds an empty mod (devkitA64). Must end with ALL OK."""
import glob
import os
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


with tempfile.TemporaryDirectory() as tmp:
    with ThreadPoolExecutor(2) as ex:
        done = list(ex.map(lambda n: on_pc(n, tmp), ['arm64_test', 'pose_test']))
    print('\n'.join(text for text, _ in done))
    ok = all(good for _, good in done)
    os.makedirs(os.path.join(tmp, 'empty'))
    with open(os.path.join(tmp, 'empty', 'main.cpp'), 'w') as f:
        f.write('#include "base/log.hpp"\nvoid ModMain() { base::Log("started"); }\n')
    ok = sdk.build(os.path.join(tmp, 'out'), 'Empty', [os.path.join(tmp, 'empty')]) and ok
ok = ok and sdk.release_name('Randomizer', '1.1.1') == 'Randomizer-1.1.1-SWITCH-1.9.0-EMU'
print('ALL OK' if ok else 'FAILED')
sys.exit(not ok)
