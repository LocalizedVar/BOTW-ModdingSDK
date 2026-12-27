"""python -I tests/game.py <folder of an emulator> <the game's file> [versions ...] [--keep] [--from=<step>]     about two minutes for each version

Builds tests/game, a mod that goes through the SDK by itself, and runs it in Eden in each version of the game. Must end with ALL OK.
The folder has to be a copy of Eden with a `user` folder of its own, with a save in it and the updates installed: the test loads that save, moves Link
and opens chests, and puts the save back afterwards. It also deletes all mods of the game there, lets it run twice as fast and switches updates off and on;
that stays so. Pictures of what only an eye can judge, and the logs, go to build/game. --keep: doesn't build again.
--from=14: leaves out the steps from 2 to 13, while working on one. It doesn't count as a test of the SDK.
"""
import ctypes
import ctypes.wintypes as wintypes
import glob
import os
import re
import shutil
import struct
import subprocess
import sys
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(ROOT, 'build', 'game')
sys.path.insert(0, os.path.join(ROOT, 'build_tools'))
import sdk  # noqa: E402

GAME_ID = 0x01007EF00011E000
UPDATES = {'1.9.0': 1114112, '1.8.2': 1048576, '1.8.1': 983040, '1.6.0': 786432, '1.0.0': 0}
CRASH = 'Emulated program broke execution'
LONGEST = 300                                              # seconds for one version


def user_folder(eden):                                     # stops if the copy still leads to someone's own Eden
    user = os.path.join(eden, 'user')
    config = os.path.join(user, 'config', 'qt-config.ini')
    text = open(config, encoding='utf-8', errors='surrogateescape').read()
    inside = os.path.normcase(os.path.abspath(user))
    for name in ('nand', 'sdmc', 'load', 'dump'):
        m = re.search(rf'(?m)^{name}_directory=(.*)$', text)
        if m and not is_inside(m[1], inside):
            sys.exit(f'{config}: {name}_directory leads to {m[1]}, not into the copy')
    return user, config


def is_inside(path, folder):
    path, folder = (os.path.normcase(os.path.realpath(p)) for p in (path, folder))
    return path == folder or path.startswith(folder.rstrip(os.sep) + os.sep)


def keep_saves(user):                                      # beside each save: the test changes it. Returns the saves
    found = os.path.join(user, 'nand', 'user', 'save', '*', '*', f'{GAME_ID:016X}')
    put_back(user)                                         # a run before was stopped midway: its saves are the good ones
    for s in glob.glob(found):
        shutil.rmtree(s + '.half', ignore_errors=True)
        shutil.copytree(s, s + '.half')
        os.rename(s + '.half', s + '.before')              # so one that is called like this is whole
    return glob.glob(found)


def put_back(user):
    for good in glob.glob(os.path.join(user, 'nand', 'user', 'save', '*', '*', f'{GAME_ID:016X}.before')):
        shutil.rmtree(good[:-len('.before')], ignore_errors=True)
        os.rename(good, good[:-len('.before')])


def choose(config, version):                               # switches off all updates but one
    lines = open(config, encoding='utf-8', errors='surrogateescape', newline='').read().split('\r\n' if b'\r\n' in open(config, 'rb').read() else '\n')
    # Twice as fast: the test counts the game's frames, not the time.
    lines = [re.sub(r'^(speed_limit)(\\default)?=.*', lambda m: f'{m[1]}\\default=false' if m[2] else f'{m[1]}=200', l) for l in lines]
    n = next(l.split('\\')[0] for l in lines if re.fullmatch(rf'\d+\\title_id={GAME_ID}', l))
    lines = [l for l in lines if not l.startswith(n + '\\disabled\\')]
    off = [f'Update@{u}' for v, u in UPDATES.items() if u and v != version]
    new = [f'{n}\\disabled\\size={len(off)}']
    for i, name in enumerate(off, 1):
        new += [f'{n}\\disabled\\{i}\\d\\default=false', f'{n}\\disabled\\{i}\\d={name}']
    at = next(i for i, l in enumerate(lines) if l == f'{n}\\title_id={GAME_ID}') + 1
    lines[at:at] = new
    open(config, 'w', encoding='utf-8', errors='surrogateescape', newline='').write('\n'.join(lines))


def picture(pid, path):                                    # of the biggest window of a program, also if it is behind others
    user, gdi = ctypes.windll.user32, ctypes.windll.gdi32
    for f in (user.GetWindowDC, gdi.CreateCompatibleDC, gdi.CreateCompatibleBitmap):
        f.restype = ctypes.c_void_p
    windows = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def look(window, _):
        owner, r = wintypes.DWORD(), wintypes.RECT()
        user.GetWindowThreadProcessId(wintypes.HWND(window), ctypes.byref(owner))
        if owner.value == pid and user.IsWindowVisible(wintypes.HWND(window)):
            user.GetWindowRect(wintypes.HWND(window), ctypes.byref(r))
            windows.append(((r.right - r.left) * (r.bottom - r.top), window, r.right - r.left, r.bottom - r.top))
        return True
    user.EnumWindows(look, 0)
    if not windows:
        return
    _, window, w, h = max(windows)
    dc = user.GetWindowDC(wintypes.HWND(window))
    memory = gdi.CreateCompatibleDC(ctypes.c_void_p(dc))
    bitmap = gdi.CreateCompatibleBitmap(ctypes.c_void_p(dc), w, h)
    gdi.SelectObject(ctypes.c_void_p(memory), ctypes.c_void_p(bitmap))
    user.PrintWindow(wintypes.HWND(window), ctypes.c_void_p(memory), 2)
    pixels = ctypes.create_string_buffer(w * h * 4)
    gdi.GetDIBits(ctypes.c_void_p(memory), ctypes.c_void_p(bitmap), 0, h, pixels, struct.pack('<IiiHHIIiiII', 40, w, -h, 1, 32, 0, 0, 0, 0, 0, 0), 0)
    gdi.DeleteObject(ctypes.c_void_p(bitmap))
    gdi.DeleteDC(ctypes.c_void_p(memory))
    user.ReleaseDC(wintypes.HWND(window), ctypes.c_void_p(dc))
    raw = bytearray(pixels.raw)
    raw[0::4], raw[2::4], raw[3::4] = raw[2::4], raw[0::4], b'\xff' * (w * h)
    rows = b''.join(b'\0' + raw[y * w * 4:(y + 1) * w * 4] for y in range(h))
    chunk = lambda kind, data: struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) +
                chunk(b'IDAT', zlib.compress(rows, 3)) + chunk(b'IEND', b''))


def run(eden, game, version):
    user, config = user_folder(eden)
    choose(config, version)
    if not keep_saves(user):                               # the game saves by itself: every run begins with the same
        sys.exit(f'{user} has no save of the game')
    mods = os.path.join(user, 'load', f'{GAME_ID:016X}')
    shutil.rmtree(mods, ignore_errors=True)
    shutil.copytree(os.path.join(OUT, 'exefs'), os.path.join(mods, 'SDK Test', 'exefs'))
    shutil.copy(os.path.join(HERE, 'game', 'chests.txt'), os.path.join(user, 'sdmc'))
    log = os.path.join(user, 'log', 'eden_log.txt')
    if os.path.exists(log):
        os.remove(log)
    quiet = subprocess.STARTUPINFO(dwFlags=subprocess.STARTF_USESHOWWINDOW, wShowWindow=4)       # shown, but not in front
    program = subprocess.Popen([os.path.join(eden, 'eden.exe'), '-g', game], cwd=eden, startupinfo=quiet)
    seen, end, text = 0, time.time() + LONGEST, ''
    try:
        while time.time() < end and program.poll() is None and 'TEST done' not in text and CRASH not in text:
            time.sleep(0.5)
            if os.path.exists(log):
                text = open(log, encoding='utf-8', errors='replace').read()
            looks = re.findall(r'LOOK (\w+(?: \w+)?)', text)
            for what in looks[seen:]:
                picture(program.pid, os.path.join(OUT, f'{version} {what}.png'))
            seen = len(looks)
        stopped = program.poll()
        if stopped is None and 'TEST done' not in text:
            picture(program.pid, os.path.join(OUT, f'{version} not finished.png'))
    finally:
        if program.poll() is None:                         # only ever the one started here
            program.kill()
            program.wait()
        put_back(user)
    shutil.copy(log, os.path.join(OUT, f'{version}.log'))
    if CRASH in text and version == '1.0.0' and ('drawing is ready' not in text or 'CreateThread' in text):       # the game can't start a thread
        print(f'-- {version}: Eden stopped while starting, once more')
        return None
    lines = [m[1] for m in re.finditer(r'\[SDKTest\] (?!FILL)(.*)', text)]
    good = sum(l.startswith('TEST ok') for l in lines)
    bad = [l for l in lines if l.startswith('TEST FAIL')]
    wrong = sorted(set(re.findall(r'Unmapped \w+.*', text)))[:5]
    print(f'-- {version}: {good} ok, {len(bad)} failed' + ('' if 'TEST done' in text else ', NOT FINISHED') +
          ('' if stopped is None else ', the emulator ended by itself') + (', THE GAME CRASHED' if CRASH in text else ''))
    print('\n'.join('   ' + l for l in (lines if bad or 'TEST done' not in text else []) + wrong))
    return 'TEST done' in text and not bad and not wrong


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    first = [a[7:] for a in sys.argv[1:] if a.startswith('--from=')]
    defines = ['-DMOD_DEV=1', *(f'-DFIRST_STEP={int(n)}' for n in first)]
    if len(args) < 2:
        sys.exit(__doc__)
    if '--keep' not in sys.argv and not sdk.build(OUT, 'SDKTest', [os.path.join(HERE, 'game')], defines=defines, versions=sdk.VERSIONS):
        sys.exit('NOT BUILT')
    ok = []
    for v in args[2:] or sdk.VERSIONS:
        good = None
        for _ in range(8):                                 # 1.0.0 often stops while starting, also without a mod: README
            good = run(os.path.abspath(args[0]), args[1], v)
            if good is not None:
                break
        ok.append(bool(good))
    print('FAILED' if not all(ok) else f'ok from step {first[0]} on' if first else 'ALL OK')
    return not all(ok)


if __name__ == '__main__':
    sys.exit(main())
