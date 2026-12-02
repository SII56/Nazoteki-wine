#!/usr/bin/env python3
"""pe_imports.py - inspect and rename PE import DLL names in place.

Works on macOS / Linux / Windows: pure stdlib, no Wine required.
Only same-length renames are allowed, so no RVA/offset shifts.
"""
import argparse
import shutil
import struct
import sys


def read(path):
    with open(path, "rb") as f:
        return bytearray(f.read())


def pe_info(d):
    if d[:2] != b"MZ":
        raise ValueError("not a PE file (missing MZ)")
    e = struct.unpack_from("<I", d, 0x3C)[0]
    if d[e:e + 4] != b"PE\0\0":
        raise ValueError("missing PE signature")
    machine = struct.unpack_from("<H", d, e + 4)[0]
    nsec = struct.unpack_from("<H", d, e + 6)[0]
    opt_sz = struct.unpack_from("<H", d, e + 20)[0]
    opt = e + 24
    magic = struct.unpack_from("<H", d, opt)[0]
    pe32plus = (magic == 0x20B)
    dd_off = opt + (112 if pe32plus else 96)
    imp_rva, imp_size = struct.unpack_from("<II", d, dd_off + 8)
    sec_off = opt + opt_sz
    secs = []
    for i in range(nsec):
        b = d[sec_off + i * 40: sec_off + (i + 1) * 40]
        vsize, va, rsize, rptr = struct.unpack_from("<IIII", b, 8)
        secs.append((va, vsize, rptr, rsize))
    return dict(pe32plus=pe32plus, machine=machine, imp_rva=imp_rva,
                imp_size=imp_size, secs=secs)


def rva_to_off(info, rva):
    for va, vsize, rptr, rsize in info["secs"]:
        if va <= rva < va + max(vsize, rsize):
            return rptr + (rva - va)
    return None


def iter_imports(d, info):
    off = rva_to_off(info, info["imp_rva"])
    if off is None:
        return
    while off + 20 <= len(d):
        ilt, ts, fc, name_rva, iat = struct.unpack_from("<IIIII", d, off)
        if name_rva == 0:
            break
        no = rva_to_off(info, name_rva)
        if no is None:
            break
        end = d.index(b"\0", no)
        yield d[no:end].decode("latin1"), no
        off += 20


def cmd_list(args):
    d = read(args.pe)
    info = pe_info(d)
    arch = "PE32+" if info["pe32plus"] else "PE32"
    print("file: %s (%s)" % (args.pe, arch))
    print("imports:")
    for name, off in iter_imports(d, info):
        print("  %-24s @0x%X" % (name, off))


def cmd_rename(args):
    old, new = args.old, args.new
    if len(old) != len(new):
        print("error: length mismatch (%d vs %d). Only same-length renames are safe."
              % (len(old), len(new)))
        return 2
    d = read(args.pe)
    info = pe_info(d)
    hits = [(n, o) for n, o in iter_imports(d, info) if n.lower() == old.lower()]
    if not hits:
        print("error: %s not found in import table" % old)
        return 1
    if args.dry_run:
        for _, o in hits:
            print("[dry-run] would patch %s -> %s @0x%X" % (old, new, o))
        return 0
    if not args.no_backup:
        bak = args.pe + ".bak"
        shutil.copy2(args.pe, bak)
        print("[ok] backup: %s" % bak)
    for _, o in hits:
        d[o:o + len(old)] = new.encode("latin1")
        print("[ok] patched @0x%X: %s -> %s" % (o, old, new))
    with open(args.pe, "wb") as f:
        f.write(d)
    print("[!] remember to rename the proxy DLL itself to %s" % new)
    return 0


def main():
    ap = argparse.ArgumentParser(description="inspect / rename PE import DLL names")
    sub = ap.add_subparsers(dest="cmd", required=True)

    p = sub.add_parser("list", help="list imported DLLs")
    p.add_argument("pe")
    p.set_defaults(func=cmd_list)

    p = sub.add_parser("rename", help="rename an imported DLL (same length only)")
    p.add_argument("pe")
    p.add_argument("old")
    p.add_argument("new")
    p.add_argument("--dry-run", action="store_true")
    p.add_argument("--no-backup", action="store_true")
    p.set_defaults(func=cmd_rename)

    args = ap.parse_args()
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
