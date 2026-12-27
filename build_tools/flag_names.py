"""python flag_names.py <romfs of your own dump of the game> [flag names.bin]     for ui::Inspector: copy the file to the SD card

The game only knows its flags by the CRC32 of their names. The names are in the RomFS: Pack/Bootup.pack, GameData/gamedata.ssarc.
The file is made of the game's own data: it is only for you, don't pass it on.
"""
import os
import struct
import sys
import zlib


def yaz0(b):
    if b[:4] != b'Yaz0':
        return b
    size, out, at = struct.unpack_from('>I', b, 4)[0], bytearray(), 16
    while len(out) < size:
        code = b[at]
        at += 1
        for bit in range(7, -1, -1):
            if len(out) >= size:
                break
            if code >> bit & 1:
                out.append(b[at])
                at += 1
                continue
            back, n = ((b[at] & 15) << 8 | b[at + 1]) + 1, b[at] >> 4
            at += 2
            if n == 0:
                n = b[at] + 16
                at += 1
            for _ in range(n + 2):
                out.append(out[-back])
    return bytes(out)


def sarc(b):                                           # the files in an archive: name -> content
    if b[:4] != b'SARC':
        raise ValueError('not an archive')
    data, count = struct.unpack_from('<I', b, 12)[0], struct.unpack_from('<H', b, 0x1a)[0]
    texts = 0x20 + 16 * count + 8
    files = {}
    for i in range(count):
        _, name, start, end = struct.unpack_from('<4I', b, 0x20 + 16 * i)
        at = texts + 4 * (name & 0xffff)
        files[b[at:b.index(b'\0', at)].decode()] = b[data + start:data + end]
    return files


def names_in(b):                                       # a BYML file: every text in it is in one list
    if b[:2] != b'YB':
        raise ValueError('not a BYML file')
    table = struct.unpack_from('<I', b, 8)[0]
    if not table:
        return []
    count = struct.unpack_from('<I', b, table)[0] >> 8
    return [b[table + a:b.index(b'\0', table + a)] for a in struct.unpack_from(f'<{count}I', b, table + 4)]


def pack(names):
    by_number = sorted((zlib.crc32(n), n) for n in set(names) if n)
    where, places, texts = 4 + 8 * len(by_number), [], []
    for number, name in by_number:
        places.append(struct.pack('<II', number, where))
        texts.append(name + b'\0')
        where += len(name) + 1
    return struct.pack('<I', len(by_number)) + b''.join(places) + b''.join(texts)


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    with open(os.path.join(sys.argv[1], 'Pack', 'Bootup.pack'), 'rb') as f:
        flags = sarc(yaz0(sarc(f.read())['GameData/gamedata.ssarc']))
    names = {n for file in flags.values() for n in names_in(file)}
    to = sys.argv[2] if len(sys.argv) > 2 else 'flag names.bin'
    with open(to, 'wb') as f:
        f.write(pack(names))
    print(f'{to}: {len(names)} names, {os.path.getsize(to)} bytes')


if __name__ == '__main__':
    main()
