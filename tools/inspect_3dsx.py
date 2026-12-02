#!/usr/bin/env python3
"""Structural sanity check of the built 3DSX (not an emulator/runtime test)."""
from pathlib import Path
import hashlib
import struct
import sys

path = Path(sys.argv[1] if len(sys.argv)>1 else "PocketAgent.3dsx")
data = path.read_bytes()
magic, header_size, reloc_size, version, flags, code, rodata, full_data, bss = struct.unpack_from("<4sHH6I", data)
assert magic==b"3DSX" and header_size>=32 and reloc_size>=8
assert code>0 and rodata>0 and full_data>=bss
assert len(data)>=header_size+3*reloc_size+code+rodata+full_data-bss
print(f"3DSX valid header: {header_size} bytes, relocation header {reloc_size}, version {version}, flags {flags}")
print(f"code={code}, rodata={rodata}, data={full_data}, bss={bss}, file={len(data)} bytes")
if header_size>=44:
    smdh_offset, smdh_size, romfs_offset=struct.unpack_from("<III", data,32)
    assert smdh_size==0x36C0 and data[smdh_offset:smdh_offset+4]==b"SMDH"
    assert smdh_offset+smdh_size<=len(data)
    # 3dsxtool embeds a raw level-3 RomFS; it has no NCCH IVFC wrapper.
    assert 0<romfs_offset<len(data)
    rom = struct.unpack_from("<10I",data,romfs_offset)
    assert rom[0]==40
    for offset,length in ((rom[1],rom[2]),(rom[3],rom[4]),(rom[5],rom[6]),(rom[7],rom[8])):
        assert romfs_offset+offset+length<=len(data)
    root_dir=struct.unpack_from("<6I",data,romfs_offset+rom[3])
    file=root_dir[3]
    found=set()
    while file!=0xFFFFFFFF:
        assert file<rom[8]
        pos=romfs_offset+rom[7]+file
        parent,sibling,offset,length,next_hash,name_length=struct.unpack_from("<IIQQII",data,pos)
        name=data[pos+32:pos+32+name_length].decode("utf-16-le")
        start=romfs_offset+rom[9]+offset
        assert start+length<=len(data) and name in {"font.paf","cacert.pem"} and name not in found
        source=path.parent/"romfs"/name
        assert data[start:start+length]==source.read_bytes()
        print(f"embedded {name} verified byte-for-byte ({length} bytes)")
        found.add(name);file=sibling
    assert found=={"font.paf","cacert.pem"}
    print(f"embedded SMDH and raw RomFS verified (RomFS offset {romfs_offset})")
else:
    raise AssertionError("Expected embedded SMDH and RomFS")
print("sha256:",hashlib.sha256(data).hexdigest())
