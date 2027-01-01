"""Builds a mod on this SDK. A mod's own build script does:

    sys.path.insert(0, os.path.join(SDK, 'build_tools'))
    import sdk
    sdk.build(out='build/mod', name='Multiplayer', sources=['mod', 'client'], include=['.'], versions=sdk.VERSIONS)

Several small mods in one file, as only one subsdk9 can run:

    sdk.build_together(out='build/all', name='My mods', mods=[sdk.Mod('Hearts', ['hearts/src']), sdk.Mod('Clock', ['clock/src'])])

out/exefs then holds subsdk9: one build for all the versions of the game it is made for. Needs devkitA64 (only its compiler, linker and headers)
in C:/devkitPro or $DEVKITPRO_WIN.
"""
import hashlib
import os
import re
import subprocess
import sys
import zipfile
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import nso  # noqa: E402
import wiiu  # noqa: E402

TARGETS = {'switch': 'SWITCH', 'wiiu': 'WIIU'}         # folder in targets/: platform in a release's name
VERSIONS = ('1.9.0', '1.8.2', '1.8.1', '1.6.0', '1.0.0')       # of the game, all that the SDK has the numbers of (targets/switch/game/version.hpp)
WIIU_VERSIONS = ('1.5.0',)                            # the same for the Wii U (targets/wiiu/game/version.hpp)
DEFAULT = ('1.9.0',)                                  # what a mod is made for unless it says more: it may have numbers of its own
GCC = os.path.join(os.environ.get('DEVKITPRO_WIN', 'C:/devkitPro'), 'devkitA64', 'bin', 'aarch64-none-elf-g++')
MACHINE = ['-march=armv8-a+crc', '-mtune=cortex-a57', '-fPIC', '-mtp=tpidrro_el0']
CODE = ['-std=gnu++20', '-O2', '-g0', '-fvisibility=hidden', '-fvisibility-inlines-hidden', '-ffunction-sections', '-fdata-sections',
        '-fno-exceptions', '-fno-rtti', '-fno-threadsafe-statics', '-fno-asynchronous-unwind-tables', '-fno-unwind-tables',
        '-fno-math-errno', '-fno-strict-aliasing', '-fno-tree-loop-distribute-patterns', '-Wall', '-Wextra', '-Wno-unused-parameter',
        '-DCONSOLE_BUILD=1', '-DSWITCH_BUILD=1']
LINK = ['-shared', '-nostdlib', '-Wl,-Bsymbolic,-z,now,-z,text,-z,norelro,-z,max-page-size=4096,--gc-sections,--hash-style=both,'
        '-init=ModuleStart,--no-dynamic-linker,--no-warn-rwx-segments', '-T', os.path.join(HERE, 'module.ld'),
        '-Wl,--version-script=' + os.path.join(HERE, 'exports.txt')]


@dataclass
class Mod:                                             # one of several in a file. Each has a ModMain() of its own; they are called in this order
    name: str                                          # letters and digits
    sources: list
    include: tuple = ()
    defines: tuple = ()
    versions: tuple = VERSIONS                         # in others it isn't started


def files_in(folders, ends, out=None):                 # without what is in `out`: a build before this one made that
    return [os.path.join(d, f) for folder in folders for d, _, names in sorted(os.walk(folder)) for f in sorted(names)
            if f.endswith(ends) and not (out and (d + os.sep).startswith(out + os.sep))]


def sdk_files(target):                                 # src/ and what only this console has, as if it were one folder
    tops = [os.path.join(ROOT, 'src'), os.path.join(ROOT, 'targets', target)]
    return [path for _, path in sorted((os.path.relpath(path, top).split(os.sep), path) for top in tops for path in files_in([top], ('.cpp', '.S')))]


def build_id(out, name, sources, include=(), defines=(), target='switch', versions=DEFAULT):
    """Tells one build from the next, a test build (defines) from a normal one; the same sources always give the same."""
    seen = hashlib.sha256(repr((name, tuple(versions), tuple(defines))).encode())
    headers = ('.hpp', '.h', '.inc')
    files = files_in([os.path.join(ROOT, 'src'), *map(os.path.abspath, sources), os.path.join(ROOT, 'targets', target)], ('.cpp', '.S', *headers), out)
    files += [f for f in files_in(map(os.path.abspath, include), headers, out) if f not in files]
    tools = ('sdk.py', 'wiiu.py') if target == 'wiiu' else ('sdk.py', 'nso.py', 'module.ld', 'exports.txt')
    files += [os.path.join(HERE, f) for f in tools]        # the compiler's options are in the first
    for f in files:
        seen.update(os.path.basename(f).encode() + open(f, 'rb').read())
    return seen.hexdigest()[:8]


def build(out, name, sources, include=(), defines=(), target='switch', versions=None):
    """name: in front of the mod's lines in the log. sources: folders. versions: of the game; in others the mod does nothing. True if all went well.
    target='wiiu': makes out/cemu/<name>, a graphic pack for Cemu, instead of out/exefs."""
    return make(out, name, [Mod(name, sources, include, defines)], target, versions or (WIIU_VERSIONS if target == 'wiiu' else DEFAULT))


def shared_names(tools, objects):                      # what two mods both have, though each has its own: the linker would take one for both
    seen, both = {}, set()
    for name, paths in objects.items():
        r = subprocess.run([tools, '-C', '--defined-only', *paths], capture_output=True, text=True, check=True)
        for kind, what in re.findall(r'^[0-9a-f]+ (\w) (.+)$', r.stdout, re.M):
            ours = re.search(r'^(?:guard variable for |vtable for |\S+ )?(?:base|botw|ui|game|nn|std|__gnu_cxx)::|^operator (?:new|delete)', what)
            if kind in 'WVuTDBR' and not ours and seen.setdefault(what, name) != name:
                both.add(f'{what}: in {seen[what]} and in {name}')
    return sorted(both)


def build_together(out, name, mods, target='switch', versions=VERSIONS):
    """One subsdk9 with several mods in it. name: in front of their lines in the log. mods: a list of Mod. True if all went well."""
    names = [m.name for m in mods]
    if len(set(names)) != len(names) or any(not re.fullmatch(r'[A-Za-z]\w*', n) for n in names):
        raise ValueError('each mod needs a name of its own, of letters and digits')
    return make(out, name, mods, target, versions, True)


def make(out, name, mods, target, versions, together=False):
    its_versions = WIIU_VERSIONS if target == 'wiiu' else VERSIONS
    if unknown := {*versions, *(v for m in mods for v in m.versions if together)} - set(its_versions):
        raise ValueError(f'no numbers for version {", ".join(sorted(unknown))}')
    out = os.path.abspath(out)
    os.makedirs(os.path.join(out, 'obj'), exist_ok=True)
    os.makedirs(os.path.join(out, 'exefs'), exist_ok=True)
    # The old module: when this build fails nobody shall test or pack that one. And main.npdm, which the SDK made up to 1.0.0; why it doesn't: README.
    for old in ('subsdk9', 'main.npdm'):
        if os.path.exists(os.path.join(out, 'exefs', old)):
            os.remove(os.path.join(out, 'exefs', old))
    every = tuple(d for m in mods for d in m.defines)
    # A mod alone keeps the number it always had. Several: whatever is different about any of them makes another one.
    about = every if not together else (*every, *(f'{m.name} {" ".join(m.versions)}' for m in mods))
    number = build_id(out, name, [s for m in mods for s in m.sources], [i for m in mods for i in m.include], about, target, versions)
    names = [f'-DMOD_NAME="{name}"', f'-DMOD_MODULE="{re.sub("[^a-z0-9]", "_", name.lower())}"', f'-DBUILD_ID=0x{number}u',
             f'-DMOD_VERSIONS="{" ".join(versions)}"']
    ours = [a for p in (os.path.join(ROOT, 'src'), os.path.join(ROOT, 'targets', target)) for a in ('-I', p)]
    # The SDK itself is there once. Of several mods it only gets what is meant for it: their own defines may contradict each other.
    its = [d for d in dict.fromkeys(every) if not together or d.startswith('-DMOD_')]
    jobs = [(None, path, [*names, *its, *ours]) for path in sdk_files(target)]
    for m in mods:
        more = [f'-DModMain=ModMain_{m.name}'] if together else []
        flags = [*names, *m.defines, *more, *ours, *(a for i in m.include for a in ('-I', os.path.abspath(i)))]
        jobs += [(m.name, path, flags) for path in files_in(map(os.path.abspath, m.sources), ('.cpp', '.S'), out)]
    if together:                                       # the ModMain() the SDK calls
        starts = [f'    if (game::RunsOneOf("{" ".join(m.versions)}")) ModMain_{m.name}();\n' for m in mods]
        os.makedirs(os.path.join(out, 'obj'), exist_ok=True)
        path = os.path.join(out, 'obj', 'together.cpp')
        with open(path, 'w') as f:
            f.write('#include "game/version.hpp"\n' + ''.join(f'void ModMain_{m.name}();\n' for m in mods) + 'void ModMain() {\n' + ''.join(starts) + '}\n')
        jobs.append((None, path, [*names, *ours]))

    environment = wiiu.environment() if target == 'wiiu' else None

    def compile_one(job):
        i, (owner, path, flags) = job
        obj = os.path.join(out, 'obj', f'{i}_{os.path.basename(path)}.o')
        compiler = wiiu.compile_command(path) if target == 'wiiu' else [GCC, *MACHINE, *([] if path.endswith('.S') else CODE)]
        r = subprocess.run([*compiler, *flags, '-c', path, '-o', obj], capture_output=True, text=True, env=environment)
        return r.returncode, r.stderr, obj

    with ThreadPoolExecutor(os.cpu_count()) as ex:
        done = list(ex.map(compile_one, enumerate(jobs)))
    for _, text, _ in done:
        if text:
            print(text)
    if any(rc for rc, _, _ in done):
        return False
    if together:
        objects = {m.name: [obj for (owner, _, _), (_, _, obj) in zip(jobs, done) if owner == m.name] for m in mods}
        if both := shared_names(GCC.replace('g++', 'nm'), objects):
            print('These names are in more than one mod. Put them into a namespace of the mod, or an unnamed one:\n  ' + '\n  '.join(both[:20]))
            return False
    if target == 'wiiu':
        return wiiu.finish(out, name, [o for _, _, o in done])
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
    """[Project]-[Project version]-[Platform]-[BOTW version]-EMU; without the BOTW version if it is for several, and for the Wii U, which has one"""
    return '-'.join((project, version, TARGETS[target], *(versions if len(versions) == 1 and target == 'switch' else ()), runs_on))


def pack(out, folder, project, version, target='switch', versions=DEFAULT):
    """Puts out/exefs into a release zip next to it, as `folder`/exefs, or what is in out/cemu as `folder`. Returns its path."""
    path = os.path.join(os.path.abspath(out), release_name(project, version, target, versions=versions) + '.zip')
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as z:
        if target == 'wiiu':
            for f in files_in([os.path.join(out, 'cemu')], ('.asm', '.txt')):
                z.write(f, f'{folder}/{os.path.basename(f)}')
        else:
            z.write(os.path.join(out, 'exefs', 'subsdk9'), f'{folder}/exefs/subsdk9')
    return path
