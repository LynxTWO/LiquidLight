"""Compare every RCDATA field in a built screen saver to the source tree.

Works on Windows with Python 3.10+. The loader opens the binary as data.
"""
import argparse
import ctypes as c
from ctypes import wintypes as w
import hashlib
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]


def check(binary):
    rc = (ROOT / 'src/fields.rc').read_text(encoding='utf-8')
    packets = re.findall(r'^\s*(\d+)\s+RCDATA\s+"([^"]+)"', rc, flags=re.M)
    expected = {103, 106, 107}
    expected.update(1000 + n for n in range(1, 91))
    expected.update(2000 + n for n in range(1, 91))
    expected.update(3000 + n for n in [22, *range(31, 44)])
    if len(packets) != len(expected) or {int(n) for n, _ in packets} != expected:
        raise ValueError('Unexpected material resource IDs')
    dll = c.WinDLL('kernel32', use_last_error=True)

    def api(name, result, *args):
        fn = getattr(dll, name)
        fn.restype, fn.argtypes = result, args
        return fn

    load = api('LoadLibraryExW', w.HMODULE, w.LPCWSTR, w.HANDLE, w.DWORD)
    release = api('FreeLibrary', w.BOOL, w.HMODULE)
    find = api('FindResourceW', w.HRSRC, w.HMODULE, c.c_void_p, c.c_void_p)
    size = api('SizeofResource', w.DWORD, w.HMODULE, w.HRSRC)
    read = api('LoadResource', w.HGLOBAL, w.HMODULE, w.HRSRC)
    lock = api('LockResource', c.c_void_p, w.HGLOBAL)

    handle = load(str(binary.resolve(strict=True)), None, 2)  # LOAD_LIBRARY_AS_DATAFILE
    if not handle:
        raise c.WinError(c.get_last_error())
    total = 0
    names = set()
    try:
        for key, name in packets:
            path = (ROOT / name).resolve(strict=True)
            if not path.is_relative_to(ROOT / 'src') or path in names:
                raise ValueError(f'Unexpected material path {name}')
            names.add(path)
            res = find(handle, int(key), 10)  # RT_RCDATA
            n = size(handle, res) if res else 0
            data = read(handle, res) if n else None
            ptr = lock(data) if data else None
            if not ptr or n != path.stat().st_size:
                raise ValueError(f'Invalid resource {name}')
            if hashlib.sha256(c.string_at(ptr, n)).digest() != hashlib.sha256(path.read_bytes()).digest():
                raise ValueError(f'Content mismatch for {name}')
            total += n
    finally:
        release(handle)
    if names != set((ROOT / 'src/materials').glob('*.llf')) | set((ROOT / 'src').glob('*.bin')):
        raise ValueError('Unexpected or missing material files in source tree')
    print(f'Verified {len(names)} material resources, {total:,} bytes.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('saver', nargs='?', type=Path, default=ROOT / 'LiquidLight.scr')
    check(parser.parse_args().saver)
