"""python -I build.py : builds build/exefs/subsdk9. Put the folder exefs into load/01007EF00011E000/<a name>/ of the emulator."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
# For a mod in a folder of its own, next to the SDK's: os.path.join(HERE, '..', 'BOTW-ModdingSDK')
SDK = os.path.join(HERE, '..')
sys.path.insert(0, os.path.join(SDK, 'build_tools'))
import sdk  # noqa: E402


def main():
    return 0 if sdk.build(os.path.join(HERE, 'build'), 'Example', [os.path.join(HERE, 'src')], versions=sdk.VERSIONS) else 1


if __name__ == '__main__':
    sys.exit(main())
