"""Builds a mod on this SDK. A mod's own build script does:

    sys.path.insert(0, os.path.join(SDK, 'build_tools'))
    import sdk
    sdk.build(out='build/mod', name='Multiplayer', sources=['mod', 'client'], include=['.'], versions=sdk.VERSIONS)

out/exefs then holds subsdk9: one build for all the versions of the game it is made for. Needs devkitA64 (only its compiler, linker and headers)
in C:/devkitPro or $DEVKITPRO_WIN.
"""
import hashlib
import os
import subprocess
import sys
import zipfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import nso  # noqa: E402

TARGETS = {'switch': 'SWITCH'}                        # folder in targets/: platform in a release's name
VERSIONS = ('1.9.0', '1.8.2', '1.8.1', '1.6.0', '1.0.0')       # of the game, all that the SDK has the numbers of (targets/switch/game/version.hpp)
DEFAULT = ('1.9.0',)                                  # what a mod is made for unless it says more: it may have numbers of its own
GCC = os.path.join(os.environ.get('DEVKITPRO_WIN', 'C:/devkitPro'), 'devkitA64', 'bin', 'aarch64-none-elf-g++')
MACHINE = ['-march=armv8-a+crc', '-mtune=cortex-a57', '-fPIC', '-mtp=tpidrro_el0']
CODE = ['-std=gnu++20', '-O2', '-g0', '-fvisibility=hidden', '-fvisibility-inlines-hidden', '-ffunction-sections', '-fdata-sections',
        '-fno-exceptions', '-fno-rtti', '-fno-threadsafe-statics', '-fno-asynchronous-unwind-tables', '-fno-unwind-tables',
        '-fno-math-errno', '-fno-strict-aliasing', '-fno-tree-loop-distribute-patterns', '-Wall', '-Wextra', '-Wno-unused-parameter',
        '-DSWITCH_BUILD=1']
LINK = ['-shared', '-nostdlib', '-Wl,-Bsymbolic,-z,now,-z,text,-z,norelro,-z,max-page-size=4096,--gc-sections,--hash-style=both,'
        '-init=ModuleStart,--no-dynamic-linker,--no-warn-rwx-segments', '-T', os.path.join(HERE, 'module.ld'),
        '-Wl,--version-script=' + os.path.join(HERE, 'exports.txt')]


def files_in(folders, ends):
    return [os.path.join(d, f) for folder in folders for d, _, names in sorted(os.walk(folder)) for f in sorted(names) if f.endswith(ends)]


def build_id(out, name, sources, include=(), defines=(), target='switch', versions=DEFAULT):
    """Tells one build from the next, a test build (defines) from a normal one; the same sources always give the same."""
    seen = hashlib.sha256(repr((name, tuple(versions), tuple(defines))).encode())
    headers = ('.hpp', '.h', '.inc')
    files = files_in([os.path.join(ROOT, 'src'), *map(os.path.abspath, sources), os.path.join(ROOT, 'targets', target)], ('.cpp', '.S', *headers))
    files += [f for f in files_in(map(os.path.abspath, include), headers) if not f.startswith(out + os.sep) and f not in files]
    files += [os.path.join(HERE, f) for f in ('sdk.py', 'nso.py', 'module.ld', 'exports.txt')]       # the compiler's options are in the first
    for f in files:
        seen.update(os.path.basename(f).encode() + open(f, 'rb').read())
    return seen.hexdigest()[:8]


def build(out, name, sources, include=(), defines=(), target='switch', versions=DEFAULT):
    """name: in front of the mod's lines in the log. sources: folders. versions: of the game; in others the mod does nothing. True if all went well."""
    if unknown := set(versions) - set(VERSIONS):
        raise ValueError(f'no numbers for version {", ".join(sorted(unknown))}')
    out = os.path.abspath(out)
    os.makedirs(os.path.join(out, 'obj'), exist_ok=True)
    os.makedirs(os.path.join(out, 'exefs'), exist_ok=True)
    # The old module: when this build fails nobody shall test or pack that one. And main.npdm, which the SDK made up to 1.0.0; why it doesn't: README.
    for old in ('subsdk9', 'main.npdm'):
        if os.path.exists(os.path.join(out, 'exefs', old)):
            os.remove(os.path.join(out, 'exefs', old))
    folders = [os.path.join(ROOT, 'src'), *map(os.path.abspath, sources)]
    number = build_id(out, name, sources, include, defines, target, versions)
    names = [f'-DMOD_NAME="{name}"', f'-DMOD_MODULE="{name.lower()}"', f'-DBUILD_ID=0x{number}u',
             f'-DMOD_VERSIONS="{" ".join(versions)}"', *defines]
    paths = [a for p in (os.path.join(ROOT, 'src'), os.path.join(ROOT, 'targets', target), *map(os.path.abspath, include)) for a in ('-I', p)]

    def compile_one(job):
        i, path = job
        obj = os.path.join(out, 'obj', f'{i}_{os.path.basename(path)}.o')
        r = subprocess.run([GCC, *MACHINE, *([] if path.endswith('.S') else CODE), *names, *paths, '-c', path, '-o', obj], capture_output=True, text=True)
        return r.returncode, r.stderr, obj

    with ThreadPoolExecutor(os.cpu_count()) as ex:
        done = list(ex.map(compile_one, enumerate(files_in(folders, ('.cpp', '.S')))))
    for _, text, _ in done:
        if text:
            print(text)
    if any(rc for rc, _, _ in done):
        return False
    elf = os.path.join(out, 'mod.elf')
    r = subprocess.run([GCC, *LINK, *[o for _, _, o in done], '-lgcc', '-Wl,-Map=' + os.path.join(out, 'mod.map'), '-o', elf], capture_output=True, text=True)
    if r.stderr:
        print(r.stderr)
    if r.returncode:
        return False
    module = nso.make(open(elf, 'rb').read())
    open(os.path.join(out, 'exefs', 'subsdk9'), 'wb').write(module)
    print(f'{name}: subsdk9 {len(module)} bytes')
    return True


def release_name(project, version, target='switch', runs_on='EMU', versions=DEFAULT):
    """[Project]-[Project version]-[Platform]-[BOTW version]-EMU; without the BOTW version if it is for several"""
    return '-'.join((project, version, TARGETS[target], *(versions if len(versions) == 1 else ()), runs_on))


def pack(out, folder, project, version, target='switch', versions=DEFAULT):
    """Puts out/exefs into a release zip next to it, as `folder`/exefs. Returns its path."""
    path = os.path.join(os.path.abspath(out), release_name(project, version, target, versions=versions) + '.zip')
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as z:
        z.write(os.path.join(out, 'exefs', 'subsdk9'), f'{folder}/exefs/subsdk9')
    return path
