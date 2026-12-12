# -*- coding: utf-8 -*-
# pip install Pillow
"""Append the shoulder controls to the editable hyw project, retaining its history."""

import json
import sys
from hashlib import sha256
from io import BytesIO
from pathlib import Path
from uuid import UUID, uuid5
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile, ZipInfo

from PIL import Image


def digest(data: str | bytes) -> str:
    """Hash either a serialized node or a UTF-8 content address."""
    return sha256(data.encode() if isinstance(data, str) else data).hexdigest()


def encode(data: dict) -> bytes:
    """Serialize stable PSD2Live document nodes."""
    return json.dumps(data, ensure_ascii=False, separators=(",", ":"), allow_nan=False).encode()


def layer_mesh(template: dict, layer: dict, mesh_id: str, param: str | None) -> dict:
    """Use one undeformed quad per raster. Only the highlight opacity varies."""
    x, y = layer["left"], layer["top"]
    right, bottom = x + layer["width"], y + layer["height"]
    corners = [x, y, right, y, right, bottom, x, bottom]
    bounds = [x, y, right, bottom]
    channels = {}
    if param:
        channels["OPACITY"] = {
            "axes": [{"id": param, "keys": [0.0, 1.0]}],
            "cells": [[[0], 0.0], [[1], 1.0]],
        }
    return dict(
        template, id=mesh_id, name=layer["name"], source=layer["id"], layer_id=layer["id"],
        source_bounds=bounds, neutral_bounds=bounds, positions=corners, canvas_uvs=corners,
        triangles=[0, 2, 1, 0, 3, 2], channels=channels,
        geometry={"axes": [], "cells": [[[], [0.0] * 8]]},
    )


def read_layer(art: Path, spec: dict, base: dict, files: dict) -> dict:
    """Store the PNG under its PSD2Live raster address and place it on the canvas."""
    path = art / spec["file"]
    png = path.read_bytes()
    with Image.open(BytesIO(png)) as image:
        width, height = image.size
        blob = digest(image.convert("RGBA").tobytes())
    files[f"assets/{digest(blob)}-{width}x{height}.png"] = png
    x, y, w, h = (spec[key] for key in ("x", "y", "w", "h"))
    if min(w, h) <= 0:
        raise ValueError(f"Invalid bounds for {path}")
    layer = dict(
        base, id="import:" + digest("hyw-v4/" + path.name)[:12], name=path.stem,
        left=round(x), top=round(y), width=round(w), height=round(h),
        rasterWidth=width, rasterHeight=height, rgbaBlob=blob,
    )
    layer.pop("transform", None)
    return layer


def replace_controls(doc: dict, files: dict, art: Path) -> None:
    """Replace the last input group only, keeping earlier character edits intact."""
    specs = json.loads((art / "layers.json").read_text(encoding="utf-8"))
    layers = doc["source"]["layers"]
    journal = doc["journal"]["entries"]
    layout = doc["layout"]["layout"]
    materials = doc["materials"]["materials"]["items"]
    overrides = doc["layers"]["layerOverrides"]
    visibility = doc["layers"]["layerVisibility"]
    orders = doc["settings"]["settings"]["drawOrderOverrides"]
    links = layout["layerMaterials"]
    pending = set(layout["generation"]["pendingLayerIds"])

    # The published hyw revision ends with the styled keys and three head range edits.
    first = journal[264]["$payload"]
    mesh = json.loads(files[f"document/nodes/payload/{first}.json"])["value"]
    base = layers[-29]
    if mesh["layer_id"] != base["id"] or mesh["name"] != "idle-Q" or len(journal) != 367:
        raise ValueError("This script expects the original public/hyw project revision")
    kind = overrides[base["id"]]
    material = next(item for item in materials if item["id"] == links[base["id"]])
    removed = {layer["id"] for layer in layers[-29:]}
    old_materials = {links[key] for key in removed}
    materials[:] = [item for item in materials if item["id"] not in old_materials]
    for mapping in (links, orders, visibility, overrides):
        for key in removed:
            mapping.pop(key, None)
    pending -= removed
    del layers[-29:]
    del journal[264:364]

    params = {edit["id"] for entry in journal for edit in entry.get("edits", [])
              if edit.get("kind") == "parameter" and edit["id"].startswith("ParamKey")}
    for suffix in ("Tab", "R", "F"):
        param = "ParamKey" + suffix
        params.add(param)
        journal.append({"op": "structure", "edits": [{
            "action": "create", "kind": "parameter", "id": param, "name": "Key " + suffix,
            "min": 0.0, "max": 1.0, "default": 0.0, "parameter_kind": "NORMAL", "repeat": False,
        }]})
    if len(specs) != 17 or sorted(s["param"] for s in specs if s["param"]) != sorted(params):
        raise ValueError("Expected two base layers and one highlight per input")

    for index, spec in enumerate(specs, start=43):
        layer = read_layer(art, spec, base, files)
        layers.append(layer)
        key = layer["id"]
        pending.add(key)
        visibility[key] = True
        overrides[key] = kind
        orders[key] = 970.0 if spec["param"] else 960.0
        links[key] = "mat_" + digest(key)[:12]
        materials.append(dict(
            material, id=links[key], name=layer["name"], origin="Imported images#" + key,
            rasterWidth=layer["rasterWidth"], rasterHeight=layer["rasterHeight"],
            rgbaBlob=layer["rgbaBlob"], placement=[layer[k] for k in ("left", "top", "width", "height")],
        ))
        journal.append(layer_mesh(mesh, layer, f"ArtMeshImage_{index}", spec["param"]))
    layout["generation"]["pendingLayerIds"] = sorted(pending)
    for order, layer in enumerate(reversed(layers)):
        layer["order"] = order


def build(art: Path, files: dict) -> None:
    """Append a history node and update the archive inventory."""
    manifest = json.loads(files.pop("manifest.json"))
    head = json.loads(files["history/HEAD.json"])
    parent = json.loads(files[f"history/nodes/{digest(head['headNodeId'])}.json"])
    rev = json.loads(files[f"history/revisions/{digest(parent['revisionId'])}.json"])
    changed = ("source", "layers", "layout", "materials", "settings", "journal")
    nodes = {key: json.loads(files[f"document/nodes/{key}/{rev['nodes'][key]}.json"])
             for key in changed}
    replace_controls({key: value["value"] for key, value in nodes.items()}, files, art)
    entries = nodes["journal"]["value"]["entries"]
    rev["payloads"] = list(dict.fromkeys(e["$payload"] for e in entries if "$payload" in e))
    for key, node in nodes.items():
        content = encode(node)
        rev["nodes"][key] = digest(content)
        files[f"document/nodes/{key}/{digest(content)}.json"] = content
    revision = "revision-" + digest(encode(rev))
    files[f"history/revisions/{digest(revision)}.json"] = encode(rev)
    node_id = "history-" + str(uuid5(UUID(manifest["projectId"]), revision))
    files[f"history/nodes/{digest(node_id)}.json"] = encode(dict(
        parent, id=node_id, parentId=parent["id"], revisionId=revision, snapshotHash=revision,
        summary="Shoulder keyboard and mouse (15 inputs)", createdAt="2026-12-12T08:00:00Z",
    ))
    head["headNodeId"] = node_id
    head["nodeOrder"].append(node_id)
    files["history/HEAD.json"] = encode(head)
    files.pop("thumbnail.png", None)
    manifest["files"] = {key: digest(files[key]) for key in sorted(files)}
    files["manifest.json"] = encode(manifest)


def main() -> int:
    """Write a new self-contained project without touching the original."""
    project = Path(__file__).resolve().parent
    original = project.parents[1] / "hyw" / "project" / "hyw.psd2live"
    output = project / "hyw.psd2live"
    with ZipFile(original) as archive:
        files = {name: archive.read(name) for name in archive.namelist()}
    build(project.parent / "art", files)
    with ZipFile(output, "w") as archive:
        for name in sorted(files, key=lambda key: (key == "manifest.json", key)):
            method = ZIP_STORED if name.endswith((".png", ".cmo3")) else ZIP_DEFLATED
            archive.writestr(ZipInfo(name), files[name], compress_type=method)
    return 0


if __name__ == "__main__":
    sys.exit(main())
