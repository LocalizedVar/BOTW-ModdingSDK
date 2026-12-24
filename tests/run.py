"""python -I tests/run.py : builds and runs the test of moved instructions (Visual C++), and builds an empty mod (devkitA64). Must end with ALL OK."""
import glob
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, 'build_tools'))
import sdk  # noqa: E402

vc = sorted(glob.glob(r'C:\Program Files*\Microsoft Visual Studio\*\*\VC\Auxiliary\Build\vcvars64.bat'))
if not vc:
    sys.exit('no Visual C++ found')
with tempfile.TemporaryDirectory() as tmp:
    bat = os.path.join(tmp, 'build.bat')
    with open(bat, 'w') as f:
        f.write(f'@call "{vc[-1]}" >nul 2>nul\n@cl /nologo /std:c++20 /EHsc /O2 /W3 /wd4244 /I "{ROOT}\\src" "{HERE}\\arm64_test.cpp" /Fe:"{tmp}\\arm64_test.exe" /Fo:"{tmp}\\\\"\n')
    r = subprocess.run(['cmd', '/c', bat], capture_output=True, text=True, cwd=tmp)
    ok = r.returncode == 0
    if not ok:
        print(r.stdout)
    else:
        r = subprocess.run([os.path.join(tmp, 'arm64_test.exe')], capture_output=True, text=True)
        print(r.stdout.strip())
        ok = r.returncode == 0
    os.makedirs(os.path.join(tmp, 'empty'))
    with open(os.path.join(tmp, 'empty', 'main.cpp'), 'w') as f:
        f.write('#include "base/log.hpp"\nvoid ModMain() { base::Log("started"); }\n')
    ok = sdk.build(os.path.join(tmp, 'out'), 'Empty', [os.path.join(tmp, 'empty')]) and ok
ok = ok and sdk.release_name('Randomizer', '1.1.1') == 'Randomizer-1.1.1-SWITCH-1.9.0-EMU'
print('ALL OK' if ok else 'FAILED')
sys.exit(not ok)
