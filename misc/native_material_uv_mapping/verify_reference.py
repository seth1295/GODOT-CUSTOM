"""Reference-only checks; does not execute or validate the engine."""
import argparse
import hashlib
import json
import math
import struct
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument("glb", type=Path)
args = parser.parse_args()
with args.glb.open("rb") as f:
    digest = hashlib.file_digest(f, "sha256").hexdigest()
    assert digest == "3313f2c105dc35c95b19ed43378e53c2f288ed82cf4431f62da1239a37342972"
    f.seek(0)
    magic, version, length = struct.unpack("<4sII", f.read(12))
    assert magic == b"glTF" and version == 2
    chunk_length, kind = struct.unpack("<II", f.read(8))
    assert kind == 0x4E4F534A
    gltf = json.loads(f.read(chunk_length))
material_index, material = next((i, m) for i, m in enumerate(gltf["materials"]) if m.get("name") == "Landing asphalt with painted markings.002")
pbr = material["pbrMetallicRoughness"]
def coord(t):
    return t.get("extensions", {}).get("KHR_texture_transform", {}).get("texCoord", t.get("texCoord", 0))
assert coord(pbr["baseColorTexture"]) == 0
assert coord(pbr["metallicRoughnessTexture"]) == 1
assert coord(material["normalTexture"]) == 1
primitives = [p for m in gltf["meshes"] for p in m["primitives"] if p.get("material") == material_index]
assert primitives and all({"TEXCOORD_0", "TEXCOORD_1", "TANGENT"} <= p["attributes"].keys() for p in primitives)
print("PASS reference asset identity, independent authored channels, mesh UV/tangent attributes")
assert coord({"texCoord": 0, "extensions": {"KHR_texture_transform": {"texCoord": 1}}}) == 1
assert coord({}) == 0
print("PASS reference glTF override and omitted-channel semantics")
def transform(uv, scale, offset, angle):
    c, s = math.cos(angle), math.sin(angle)
    x, y = uv[0]*scale[0], uv[1]*scale[1]
    return c*x-s*y+offset[0], s*x+c*y+offset[1]
assert all(math.isclose(x,y,abs_tol=1e-9) for x,y in zip(transform((1,2),(2,3),(0.25,0.5),math.pi/2),(-5.75,2.5)))
assert transform((1,2),(-2,3),(0,0),0) == (-2,6)
print("PASS reference scale/rotate/translate and mirrored mapping")
assert struct.calcsize("<6f2I") == 32
assert 6*struct.calcsize("<6f2I") == 192
print("PASS reference RT record layout (32 bytes, 192-byte prefix)")
