"""Run once at the repo root with a folder containing diff.jpg, nor_gl.jpg, arm.jpg."""
import json
import struct
import sys
from pathlib import Path
from urllib.request import urlopen
from PIL import Image

ROOT = "https://raw.githubusercontent.com/KhronosGroup/glTF-Sample-Assets/6927e3f720516e33929f0361d564a2c075f4b3d2/Models/"
models = Path("assets/models")
maps = Path(sys.argv[1])


def fetch(model, name):
    if Path(name).name != name or ".." in name:
        raise ValueError(name)
    with urlopen(ROOT + model + "/glTF/" + name, timeout=120) as response:
        data = response.read()
    if data.startswith(b"version https://git-lfs") or not data:
        raise ValueError("Missing asset: " + name)
    return data


def pack(model, filename, vase=False):
    doc = json.loads(fetch(model, model + ".gltf"))
    buf = doc["buffers"][0]
    binary = bytearray(fetch(model, buf.pop("uri")))
    assert len(binary) == buf["byteLength"]
    if vase:
        assert [n["name"] for n in doc["nodes"][:2]] == ["Flowers1", "GlassAlpha"]
        assert [m["alphaMode"] for m in doc["materials"][:2]] == ["MASK", "BLEND"]
        doc["nodes"] = doc["nodes"][:2]
        doc["scenes"] = [{"nodes": [0, 1]}]
        doc["scene"] = 0
        for field, count in (("meshes", 2), ("materials", 2), ("textures", 3), ("images", 3)):
            doc[field] = doc[field][:count]
        doc.pop("extensionsUsed", None)
    for image in doc["images"]:
        name = image.pop("uri")
        payload = fetch(model, name)
        binary.extend(bytes(-len(binary) % 4))
        image["bufferView"] = len(doc["bufferViews"])
        image["mimeType"] = "image/png" if name.endswith(".png") else "image/jpeg"
        doc["bufferViews"].append({"buffer": 0, "byteOffset": len(binary),
                                   "byteLength": len(payload)})
        binary.extend(payload)
    buf["byteLength"] = len(binary)
    binary.extend(bytes(-len(binary) % 4))
    encoded = json.dumps(doc, separators=(",", ":")).encode()
    encoded += b" " * (-len(encoded) % 4)
    header = struct.pack("<4sII", b"glTF", 2, 28 + len(encoded) + len(binary))
    (models / filename).write_bytes(header + struct.pack("<I4s", len(encoded), b"JSON")
        + encoded + struct.pack("<I4s", len(binary), b"BIN\0") + binary)


def floor():
    dest = models / "floor"
    textures = dest / "textures"
    textures.mkdir(parents=True, exist_ok=True)
    base, normal, arm = [Image.open(maps / f).convert("RGB")
                         for f in ("diff.jpg", "nor_gl.jpg", "arm.jpg")]
    assert base.size == normal.size == arm.size and base.width in (1024, 2048)
    base.save(textures / "base.png")
    normal.save(textures / "normal.png")
    ao, rough, _ = arm.split()
    Image.merge("RGB", (ao, rough, Image.new("L", arm.size, 0))).save(textures / "orm.png")
    # XZ plane, +Y facing, UV V follows +Z. MikkTSpace supplies tangents.
    binary = struct.pack("<32f6H", -4,0,-4, -4,0,4, 4,0,4, 4,0,-4,
                         *([0,1,0]*4), 0,0, 0,6, 6,6, 6,0, 0,1,2, 0,2,3)
    (dest / "floor.bin").write_bytes(binary)
    doc = {
        "asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}],
        "nodes": [{"mesh": 0, "name": "Tile floor"}],
        "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1,
                   "TEXCOORD_0": 2}, "indices": 3, "material": 0}]}],
        "buffers": [{"uri": "floor.bin", "byteLength": len(binary)}],
        "bufferViews": [{"buffer": 0, "byteOffset": off, "byteLength": size}
                        for off, size in [(0,48),(48,48),(96,32),(128,12)]],
        "accessors": [{"bufferView": i, "componentType": 5123 if i == 3 else 5126,
                       "type": t, "count": 6 if i == 3 else 4}
                      for i,t in enumerate(["VEC3","VEC3","VEC2","SCALAR"])],
        "images": [{"uri": "textures/" + name + ".png"} for name in ("base","normal","orm")],
        "samplers": [{"wrapS": 10497, "wrapT": 10497}],
        "textures": [{"sampler": 0, "source": i} for i in range(3)],
        "materials": [{"normalTexture": {"index": 1}, "occlusionTexture": {"index": 2},
                       "pbrMetallicRoughness": {"baseColorTexture": {"index": 0},
                       "metallicRoughnessTexture": {"index": 2}, "metallicFactor": 0.0}}]
    }
    doc["accessors"][0].update(min=[-4,0,-4], max=[4,0,4])
    (dest / "floor.gltf").write_text(json.dumps(doc, indent=2), encoding="utf-8")


floor()
pack("SciFiHelmet", "SciFiHelmet.glb")
pack("GlassVaseFlowers", "GlassVaseFlowers_single.glb", True)