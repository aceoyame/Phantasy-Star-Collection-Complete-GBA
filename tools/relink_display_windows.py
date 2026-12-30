#!/usr/bin/env python3
"""Expose the existing R26 collection entry points for a frontend-only relink.

The input is the already released, unstripped Windows core from the private
desktop package. This updates only its PE export metadata, never game code,
read-only data, existing export addresses, or the ROM. It intentionally refuses
any other core. Full source builds do not need this helper.
"""
import argparse
import hashlib
from pathlib import Path
import struct

EXPECTED = "6bead191e675c1e17e69571100eb5c23994dd60b7e40e9e48a87db2d7c0176ee"
FUNCTIONS = ("collection_rom_layout_ok", "collection_start", "collection_end",
             "collection_leave_game", "collection_run_frame", "collection_running_game")
DATA = ("save_memory",)

def align(n, a):
    return ((n + a - 1) // a) * a

def extend(raw, dll_name):
    if hashlib.sha256(raw).hexdigest() != EXPECTED:
        raise ValueError("not the exact released R26 Windows core")
    b = bytearray(raw)
    u16 = lambda p: struct.unpack_from("<H", b, p)[0]
    u32 = lambda p: struct.unpack_from("<I", b, p)[0]
    def put(p, value): struct.pack_into("<I", b, p, value)
    pe = u32(0x3c)
    assert b[pe:pe+4] == b"PE\0\0" and u16(pe+4) == 0x8664
    count = u16(pe+6)
    symtab, nsym, optsize = u32(pe+12), u32(pe+16), u16(pe+20)
    opt, stable = pe+24, pe+24+optsize
    assert u16(opt) == 0x20b and u32(opt+108) >= 16
    assert not u32(opt+112+8*4) and not u32(opt+112+8*4+4)
    sections = [struct.unpack_from("<8sIIIIIIHHI", b, stable+i*40) for i in range(count)]
    def off(rva):
        for _, vs, va, size, ptr, *_ in sections:
            if ptr and va <= rva < va+size:
                return ptr+rva-va
        raise ValueError(f"unmapped RVA {rva:x}")
    def cstr(p):
        end = b.index(0, p)
        return bytes(b[p:end]).decode("ascii")
    strings = symtab+18*nsym
    assert strings+u32(strings) <= len(b)
    targets = set(FUNCTIONS+DATA)
    found = {}
    i = 0
    while i < nsym:
        p = symtab+i*18
        value, section, typ, storage, aux = struct.unpack_from("<IhHBB", b, p+8)
        if section > 0 and storage == 2:
            if b[p:p+4] == b"\0"*4:
                name = cstr(strings+u32(p+4))
            else:
                name = bytes(b[p:p+8]).split(b"\0",1)[0].decode("ascii")
            if name in targets:
                assert name not in found
                sec = sections[section-1]
                assert value < sec[1]
                assert sec[0].rstrip(b"\0") == (b".bss" if name in DATA else b".text")
                found[name] = sec[2]+value
        i += 1+aux
    assert set(found) == targets

    er, es = u32(opt+112), u32(opt+116)
    ed = off(er)
    flags, timestamp, major, minor, dllname, base, nf, nn, fa, na, oa = struct.unpack_from("<IIHHIIIIIII", b, ed)
    funcs = list(struct.unpack_from(f"<{nf}I", b, off(fa)))
    # This exact core uses no forwarded exports.
    assert not any(er <= x < er+es for x in funcs)
    names = {}
    for i in range(nn):
        name = cstr(off(u32(off(na)+4*i)))
        ordinal = u16(off(oa)+2*i)
        assert name not in names and ordinal < nf
        names[name] = ordinal
    assert not (set(names) & targets)
    original = {k: funcs[v] for k,v in names.items()}
    for name in sorted(found):
        names[name] = len(funcs)
        funcs.append(found[name])
    assert all(funcs[names[k]] == addr for k,addr in original.items())

    # Append a read-only section. Do not move any old section or symbol table.
    sa, pa = u32(opt+32), u32(opt+36)
    rva = align(max(va+max(vs,size) for _,vs,va,size,*_ in sections), sa)
    assert rva >= u32(opt+56)
    secpos = stable+count*40
    assert secpos+40 <= u32(opt+60) and not any(b[secpos:secpos+40])
    data = bytearray(40)
    def append(fmt, *values):
        p = rva+len(data)
        data.extend(struct.pack(fmt,*values))
        return p
    def string(s):
        p = rva+len(data)
        data.extend(s.encode("ascii")+b"\0")
        return p
    fe = append(f"<{len(funcs)}I", *funcs)
    ordered = sorted(names)
    ne = rva+len(data); data.extend(b"\0"*4*len(ordered))
    oe = append(f"<{len(ordered)}H", *(names[k] for k in ordered))
    dn = string(dll_name)
    for i,k in enumerate(ordered):
        struct.pack_into("<I", data, ne-rva+4*i, string(k))
    struct.pack_into("<IIHHIIIIIII", data, 0, flags,timestamp,major,minor,dn,base,len(funcs),len(ordered),fe,ne,oe)
    rawoff, rawsize = align(len(b),pa), align(len(data),pa)
    b.extend(b"\0"*(rawoff-len(b)))
    b.extend(data); b.extend(b"\0"*(rawsize-len(data)))
    struct.pack_into("<8sIIIIIIHHI", b, secpos,b".pscexp\0",len(data),rva,rawsize,rawoff,0,0,0,0,0x40000040)
    struct.pack_into("<H",b,pe+6,count+1)
    put(opt+8,u32(opt+8)+rawsize)
    put(opt+56,align(rva+len(data),sa))
    put(opt+64,0) # checksum is optional for ordinary user-mode DLLs
    put(opt+112,rva); put(opt+116,len(data))
    # Every byte of all preexisting raw sections must be unchanged.
    for _,vs,va,size,ptr,*_ in sections:
        if ptr and size:
            assert b[ptr:ptr+size] == raw[ptr:ptr+size]
    return bytes(b), original, found

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("core", type=Path)
    p.add_argument("output", type=Path)
    p.add_argument("definition", type=Path)
    args=p.parse_args()
    if args.core.resolve() == args.output.resolve():
        p.error("use a new output path")
    result, old, new = extend(args.core.read_bytes(), args.output.name)
    args.output.write_bytes(result)
    args.definition.write_text("LIBRARY "+args.output.name+"\nEXPORTS\n"+
                               "".join("  "+n+"\n" for n in FUNCTIONS)+
                               "".join("  "+n+" DATA\n" for n in DATA))
    print(f"Preserved {len(old)} existing exports and all original section bytes; added {len(new)} frontend exports")

if __name__ == "__main__":
    main()
