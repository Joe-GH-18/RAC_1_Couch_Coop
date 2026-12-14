#!/usr/bin/env python3
"""Writes assets/rope.glb: one segment of the rope between the players (US-22).

A cylinder of radius 1 from z = 0 to z = 1, eight sides, open ends, white: the mod scales it to the
rope's thickness and a segment's length with prop_pose's matrix and colours it with the tint.
Run again only to change the shape: python3 tools/make_rope_glb.py
"""
import json
import math
import struct
from pathlib import Path

SIDES = 8
positions, normals, indices = [], [], []
for i in range(SIDES + 1):   # the seam's two columns of vertices share a place, not a normal index
    a = 2 * math.pi * i / SIDES
    x, y = math.cos(a), math.sin(a)
    for z in (0.0, 1.0):
        positions.append((x, y, z))
        normals.append((x, y, 0.0))
for i in range(SIDES):
    b, t, b2, t2 = 2 * i, 2 * i + 1, 2 * i + 2, 2 * i + 3
    indices += [b, b2, t2, b, t2, t]

pos_bytes = b"".join(struct.pack("<3f", *p) for p in positions)
nrm_bytes = b"".join(struct.pack("<3f", *n) for n in normals)
idx_bytes = b"".join(struct.pack("<H", i) for i in indices)
idx_bytes += b"\0" * (-len(idx_bytes) % 4)
binary = pos_bytes + nrm_bytes + idx_bytes

gltf = {
    "asset": {"version": "2.0", "generator": "rac1-splitscreen tools/make_rope_glb.py"},
    "scene": 0,
    "scenes": [{"nodes": [0]}],
    "nodes": [{"mesh": 0, "name": "rope"}],
    "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1}, "indices": 2, "material": 0}]}],
    "materials": [{"name": "rope", "pbrMetallicRoughness": {"baseColorFactor": [1, 1, 1, 1], "metallicFactor": 0,
                                                            "roughnessFactor": 1}, "doubleSided": True}],
    "buffers": [{"byteLength": len(binary)}],
    "bufferViews": [
        {"buffer": 0, "byteOffset": 0, "byteLength": len(pos_bytes), "target": 34962},
        {"buffer": 0, "byteOffset": len(pos_bytes), "byteLength": len(nrm_bytes), "target": 34962},
        {"buffer": 0, "byteOffset": len(pos_bytes) + len(nrm_bytes), "byteLength": len(indices) * 2, "target": 34963},
    ],
    "accessors": [
        {"bufferView": 0, "componentType": 5126, "count": len(positions), "type": "VEC3",
         "min": [-1, -1, 0], "max": [1, 1, 1]},
        {"bufferView": 1, "componentType": 5126, "count": len(normals), "type": "VEC3"},
        {"bufferView": 2, "componentType": 5123, "count": len(indices), "type": "SCALAR"},
    ],
}
text = json.dumps(gltf, separators=(",", ":")).encode()
text += b" " * (-len(text) % 4)
body = struct.pack("<II", len(text), 0x4E4F534A) + text + struct.pack("<II", len(binary), 0x004E4942) + binary
out = Path(__file__).resolve().parent.parent / "assets" / "rope.glb"
out.write_bytes(struct.pack("<III", 0x46546C67, 2, 12 + len(body)) + body)
print(f"{out}: {12 + len(body)} bytes")
