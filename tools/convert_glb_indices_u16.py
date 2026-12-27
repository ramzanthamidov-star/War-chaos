#!/usr/bin/env python3
"""Losslessly convert small GLB index buffers from uint32 to uint16.

raylib otherwise logs a conversion warning every time one of the scan-derived
tank models loads. All meshes shipped by War Chaos have fewer than 65,536
vertices, so the conversion is exact and does not alter geometry.
"""
import glob
import json
import os
import struct
import sys


def convert(path):
    data = open(path, "rb").read()
    magic, version, _total = struct.unpack_from("<III", data, 0)
    if magic != 0x46546C67 or version != 2:
        raise ValueError(f"{path}: not a GLB2 file")
    json_len, json_type = struct.unpack_from("<II", data, 12)
    tree = json.loads(data[20:20 + json_len])
    bin_start = 20 + json_len
    bin_len, bin_type = struct.unpack_from("<II", data, bin_start)
    if bin_type != 0x004E4942:
        raise ValueError(f"{path}: second GLB chunk is not BIN")
    old_bin = data[bin_start + 8:bin_start + 8 + bin_len]

    index_accessors = {
        primitive["indices"]
        for mesh in tree.get("meshes", [])
        for primitive in mesh.get("primitives", [])
        if "indices" in primitive
    }
    u32_accessors = {
        i for i in index_accessors
        if tree["accessors"][i]["componentType"] == 5125
    }
    if not u32_accessors:
        return False

    index_views = {tree["accessors"][i]["bufferView"] for i in u32_accessors}
    new_bin = bytearray()
    ordered = sorted(range(len(tree["bufferViews"])), key=lambda i: tree["bufferViews"][i].get("byteOffset", 0))
    for view_index in ordered:
        view = tree["bufferViews"][view_index]
        old_offset = view.get("byteOffset", 0)
        payload = old_bin[old_offset:old_offset + view["byteLength"]]
        if view_index in index_views:
            matching = [tree["accessors"][i] for i in u32_accessors if tree["accessors"][i]["bufferView"] == view_index]
            if len(matching) != 1:
                raise ValueError(f"{path}: shared index bufferView {view_index}")
            accessor = matching[0]
            byte_offset = accessor.get("byteOffset", 0)
            count = accessor["count"]
            if byte_offset != 0 or count*4 != len(payload):
                raise ValueError(f"{path}: interleaved or partial index bufferView {view_index}")
            values = struct.unpack("<" + "I"*count, payload)
            maximum = max(values) if values else 0
            if maximum > 65535:
                raise ValueError(f"{path}: index {maximum} does not fit uint16")
            payload = struct.pack("<" + "H"*count, *values)
            accessor["componentType"] = 5123
        while len(new_bin) % 4:
            new_bin.append(0)
        view["byteOffset"] = len(new_bin)
        while len(payload) % 4:
            payload += b"\0"
        view["byteLength"] = len(payload)
        new_bin.extend(payload)

    tree["buffers"][0]["byteLength"] = len(new_bin)
    json_payload = json.dumps(tree, separators=(",", ":")).encode("utf-8")
    while len(json_payload) % 4:
        json_payload += b" "
    bin_payload = bytes(new_bin)
    while len(bin_payload) % 4:
        bin_payload += b"\0"
    total = 12 + 8 + len(json_payload) + 8 + len(bin_payload)
    output = struct.pack("<III", 0x46546C67, 2, total)
    output += struct.pack("<II", len(json_payload), 0x4E4F534A) + json_payload
    output += struct.pack("<II", len(bin_payload), 0x004E4942) + bin_payload
    with open(path, "wb") as handle:
        handle.write(output)
    return True


def main():
    paths = sys.argv[1:] or sorted(glob.glob("assets/models/*.glb") + glob.glob("assets/models/buildings/*.glb"))
    converted = 0
    for path in paths:
        before = os.path.getsize(path)
        if convert(path):
            converted += 1
            print(f"{path}: {before} -> {os.path.getsize(path)} bytes")
    print(f"converted {converted} GLB files")


if __name__ == "__main__":
    main()
