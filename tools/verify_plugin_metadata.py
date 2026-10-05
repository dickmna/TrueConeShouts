"""Read PE exports and SKSE metadata without executing or loading the plugin."""
import json
from pathlib import Path
import struct
import sys

data = Path(sys.argv[1]).read_bytes()
u16 = lambda offset: struct.unpack_from("<H", data, offset)[0]
u32 = lambda offset: struct.unpack_from("<I", data, offset)[0]
pe = u32(0x3C)
assert data[pe:pe + 4] == b"PE\0\0", "Invalid PE header"
assert u16(pe + 4) == 0x8664, "Expected x64 DLL"
optional = pe + 24
assert u16(optional) == 0x20B, "Expected PE32+"
sections = optional + u16(pe + 20)

def file_offset(rva):
    for index in range(u16(pe + 6)):
        section = sections + 40 * index
        virtual_size, virtual_address, raw_size, raw_offset = struct.unpack_from("<IIII", data, section + 8)
        if virtual_address <= rva < virtual_address + max(virtual_size, raw_size):
            return raw_offset + rva - virtual_address
    raise ValueError(f"RVA has no section: {rva:x}")

def text(rva):
    offset = file_offset(rva)
    return data[offset:data.index(b"\0", offset)].decode("ascii")

export = file_offset(u32(optional + 112))
function_table = file_offset(u32(export + 28))
name_table = file_offset(u32(export + 32))
ordinal_table = file_offset(u32(export + 36))
exports = {}
for index in range(u32(export + 24)):
    name = text(u32(name_table + 4 * index))
    ordinal = u16(ordinal_table + 2 * index)
    exports[name] = u32(function_table + 4 * ordinal)
assert set(exports) == {"SKSEPlugin_Load", "SKSEPlugin_Version"}, exports
metadata = file_offset(exports["SKSEPlugin_Version"])

def version(value):
    return [value >> 24 & 0xFF, value >> 16 & 0xFF, value >> 4 & 0xFFF, value & 0xF]

def field_text(offset, length):
    return data[metadata + offset:metadata + offset + length].split(b"\0", 1)[0].decode("ascii")

result = {
    "data_version": u32(metadata),
    "plugin_version": version(u32(metadata + 4)),
    "name": field_text(8, 256),
    "author": field_text(0x108, 256),
    "independence_ex": u32(metadata + 0x304),
    "independence": u32(metadata + 0x308),
    "compatible_versions": [version(u32(metadata + 0x30C + index * 4)) for index in range(16) if u32(metadata + 0x30C + index * 4)],
    "minimum_skse": version(u32(metadata + 0x34C)),
}
assert result["data_version"] == 1
assert result["plugin_version"] == [1, 4, 1, 0]
assert result["name"] == "ConeShoutRuntimeVisuals"
assert result["independence_ex"] == 2, "Address Library format V5, with NoStructUse unset"
assert result["independence"] == 5, "AddressLibrary + StructsPost629 flags required"
assert result["compatible_versions"] == [[1, 7, 104, 0]]
assert result["minimum_skse"] == [2, 3, 1, 0]
print(json.dumps(result, indent=2))
