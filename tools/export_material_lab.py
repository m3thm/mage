"""Generate the mage material lab as a standalone glTF for viewer comparisons."""
import base64
import json
import math
from pathlib import Path
import struct


def linear(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def main():
    positions, indices = [], []
    for y in range(33):
        t = math.pi * y / 32
        r = 0.0 if y in (0, 32) else math.sin(t)
        for x in range(65):
            p = math.tau * (x % 64) / 64
            positions.extend((r * math.cos(p), math.cos(t), r * math.sin(p)))
    for y in range(32):
        for x in range(64):
            a = y * 65 + x
            b = a + 65
            if y:
                indices.extend((a, a + 1, b))
            if y < 31:
                indices.extend((a + 1, b + 1, b))

    vertices = struct.pack(f"<{len(positions)}f", *positions)
    triangles = struct.pack(f"<{len(indices)}H", *indices)
    data = vertices + triangles
    uri = "data:application/octet-stream;base64," + base64.b64encode(data).decode("ascii")
    doc = {
        "asset": {"version": "2.0", "generator": "mage material lab"},
        "scene": 0, "scenes": [{"nodes": list(range(25))}],
        "buffers": [{"uri": uri, "byteLength": len(data)}],
        "bufferViews": [
            {"buffer": 0, "byteLength": len(vertices), "target": 34962},
            {"buffer": 0, "byteOffset": len(vertices), "byteLength": len(triangles),
             "target": 34963}],
        "accessors": [
            {"bufferView": 0, "componentType": 5126, "type": "VEC3",
             "count": len(positions) // 3, "min": [-1, -1, -1], "max": [1, 1, 1]},
            {"bufferView": 1, "componentType": 5123, "type": "SCALAR",
             "count": len(indices)}],
        "materials": [], "meshes": [], "nodes": []
    }
    color = [linear(c) for c in (0.86, 0.40, 0.18)] + [1.0]
    for row in range(5):
        for col, rough in enumerate((0.05, 0.25, 0.5, 0.75, 1.0)):
            i = row * 5 + col
            doc["materials"].append({"pbrMetallicRoughness": {
                "baseColorFactor": color, "metallicFactor": row * 0.25,
                "roughnessFactor": rough}})
            # On a unit sphere the normal is identical to the local position.
            doc["meshes"].append({"primitives": [{
                "attributes": {"POSITION": 0, "NORMAL": 0}, "indices": 1, "material": i}]})
            doc["nodes"].append({"mesh": i, "scale": [0.44] * 3,
                "translation": [(col - 2) * 1.05, 0.8 + (2 - row) * 1.05, -1.6]})

    out = Path("build-11-7") / "mage_material_lab.gltf"
    out.parent.mkdir(exist_ok=True)
    out.write_text(json.dumps(doc), encoding="utf-8")
    print(out)


if __name__ == "__main__":
    main()