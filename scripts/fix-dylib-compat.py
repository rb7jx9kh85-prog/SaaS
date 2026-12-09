#!/usr/bin/env python3
"""Lower the compatibility_version of every LC_LOAD_DYLIB in a thin 32-bit Mach-O to 1.0.0.

ld64 copies the compatibility version from the SDK's .tbd stubs (iOS 10.3 SDK: CoreGraphics 64.0.0,
Foundation 300.0.0, CoreFoundation 150.0.0). dyld refuses to launch a binary whose required
compatibility version is above the current version of the installed library, and the current versions
of iPhone OS 3 libraries are not all known here. 1.0.0 is the lowest real version, so the check always
passes; it changes nothing else (symbols are still resolved by name). The file size is unchanged; the
code signature must be regenerated afterwards (ldid -S), which scripts/package-deb.sh does.

Usage: fix-dylib-compat.py BINARY...
"""
import struct
import sys

MH_MAGIC = 0xFEEDFACE
LC_LOAD_DYLIB = 0x0C
LC_LOAD_WEAK_DYLIB = 0x80000018
V1_0_0 = 0x00010000


def patch(path):
    with open(path, 'rb') as f:
        data = bytearray(f.read())
    magic, _cpu, _sub, _ftype, ncmds, _size, _flags = struct.unpack_from('<7I', data, 0)
    if magic != MH_MAGIC:
        raise SystemExit('%s: not a thin little-endian 32-bit Mach-O' % path)
    off = 28
    changed = 0
    for _ in range(ncmds):
        cmd, cmdsize = struct.unpack_from('<II', data, off)
        if cmd in (LC_LOAD_DYLIB, LC_LOAD_WEAK_DYLIB):
            name_off, _ts, cur, compat = struct.unpack_from('<IIII', data, off + 8)
            name = bytes(data[off + name_off:off + cmdsize]).split(b'\0', 1)[0].decode()
            if compat > V1_0_0:
                struct.pack_into('<I', data, off + 20, V1_0_0)
                changed += 1
                print('  %s: compatibility %d.%d.%d -> 1.0.0' % (name, compat >> 16, (compat >> 8) & 0xFF, compat & 0xFF))
        off += cmdsize
    with open(path, 'wb') as f:
        f.write(data)
    print('%s: %d load command(s) patched' % (path, changed))


if __name__ == '__main__':
    for p in sys.argv[1:]:
        patch(p)
