#!/usr/bin/env python3
"""Offline converter: OBJ / glTF / GLB -> engine minimal mesh (``*.zcmesh``).

This is a tool-layer offline step. The engine itself never imports glTF/OBJ
importers; it consumes the baked ``.zcmesh`` payload produced here.

Output format ``.zcmesh`` (little-endian), 20-byte header:

    offset 0  : 8-byte magic ``b"ZCSRMESH"``
    offset 8  : u32 version (=1)
    offset 12 : u32 vertex_count
    offset 16 : u32 index_count
    offset 20 : vertex_count * 32 bytes: 8 float32
                px, py, pz, nx, ny, nz, u, v
                (same field order and 32-byte layout as the C struct
                ``zcsr_gl_3d_vertex`` in gl_render3d.h)
    then      : index_count * u32 indices

Supported input subset:

- OBJ (Wavefront text): ``v``, ``vt``, ``vn``, ``f`` (``v``, ``v/vt``,
  ``v//vn``, ``v/vt/vn``, negative relative indices, any polygon fan-triangulated).
  ``o``/``g``/``s``/``usemtl``/``mtllib``/comments are ignored. Missing
  normals are computed area-weighted; missing UVs are filled with 0. Source
  coordinate system and winding order are preserved unchanged.
- glTF 2.0 (JSON): external ``.bin`` buffers (relative path) and
  ``data:`` base64 buffers; default scene 0; node ``matrix`` or TRS
  (translation / rotation quaternion / scale); primitives in mode 4
  (triangles, default); attributes POSITION (required, FLOAT), NORMAL
  (optional), TEXCOORD_0 (optional); optional indices
  (5121 / 5123 / 5125); accessor byteOffset / byteStride / VEC3 / VEC2 /
  SCALAR. Multiple primitives are concatenated.
- GLB binary: 12-byte header + JSON chunk + BIN chunk (4-byte aligned).

Explicitly rejected (clear error):

- skins, animations, non-triangle primitive modes,
  ``KHR_draco_mesh_compression`` (Draco), POSITION accessor that is not
  FLOAT, dirty / unreadable data, empty meshes, out-of-range indices.
- Materials, textures and appearance are out of scope: the converter only
  carries geometry + normal + UV.

Coordinate systems are kept as authored: glTF's +Y up / right-handed space
is NOT converted to any other handedness here.
"""

from __future__ import annotations

import argparse
import base64
import json
import math
import struct
import sys
import zlib
from pathlib import Path
from typing import Any, Iterable

MAGIC = b"ZCSRMESH"
VERSION = 1
VERTEX_STRIDE = 32
HEADER_SIZE = 20

# glTF component types.
_GLTF_BYTE = 5120
_GLTF_UNSIGNED_BYTE = 5121
_GLTF_SHORT = 5122
_GLTF_UNSIGNED_SHORT = 5123
_GLTF_UNSIGNED_INT = 5125
_GLTF_FLOAT = 5126

_COMPONENT_SIZE = {
    _GLTF_BYTE: 1,
    _GLTF_UNSIGNED_BYTE: 1,
    _GLTF_SHORT: 2,
    _GLTF_UNSIGNED_SHORT: 2,
    _GLTF_UNSIGNED_INT: 4,
    _GLTF_FLOAT: 4,
}
_COMPONENT_FORMAT = {
    _GLTF_BYTE: "b",
    _GLTF_UNSIGNED_BYTE: "B",
    _GLTF_SHORT: "h",
    _GLTF_UNSIGNED_SHORT: "H",
    _GLTF_UNSIGNED_INT: "I",
    _GLTF_FLOAT: "f",
}
_TYPE_COUNT = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}

_GLB_MAGIC = 0x46546C67  # "glTF"
_GLB_CHUNK_JSON = 0x4E4F534A
_GLB_CHUNK_BIN = 0x004E4942


class MeshConvertError(ValueError):
    """Raised when an input cannot be converted to the supported subset."""


# ---------------------------------------------------------------------------
# Small math helpers (column-major 4x4, glTF convention)
# ---------------------------------------------------------------------------


def _mat_identity() -> list[float]:
    return [1.0, 0.0, 0.0, 0.0,
            0.0, 1.0, 0.0, 0.0,
            0.0, 0.0, 1.0, 0.0,
            0.0, 0.0, 0.0, 1.0]


def _mat_mul(a: list[float], b: list[float]) -> list[float]:
    """Column-major 4x4 product out = a * b."""
    out = [0.0] * 16
    for col in range(4):
        for row in range(4):
            acc = 0.0
            for k in range(4):
                acc += a[k * 4 + row] * b[col * 4 + k]
            out[col * 4 + row] = acc
    return out


def _mat_trs(
    translation: Iterable[float],
    rotation: Iterable[float],
    scale: Iterable[float],
) -> list[float]:
    """Compose T * R * S from glTF TRS (rotation = xyzw quaternion)."""
    tx, ty, tz = list(translation)
    qx, qy, qz, qw = list(rotation)
    sx, sy, sz = list(scale)
    norm = math.sqrt(qx * qx + qy * qy + qz * qz + qw * qw)
    if norm > 0.0:
        qx, qy, qz, qw = qx / norm, qy / norm, qz / norm, qw / norm
    # Rotation matrix, row-major basis rows.
    r00 = 1 - 2 * (qy * qy + qz * qz)
    r01 = 2 * (qx * qy - qz * qw)
    r02 = 2 * (qx * qz + qy * qw)
    r10 = 2 * (qx * qy + qz * qw)
    r11 = 1 - 2 * (qx * qx + qz * qz)
    r12 = 2 * (qy * qz - qx * qw)
    r20 = 2 * (qx * qz - qy * qw)
    r21 = 2 * (qy * qz + qx * qw)
    r22 = 1 - 2 * (qx * qx + qy * qy)
    # Column-major T*R*S.
    return [
        r00 * sx, r10 * sx, r20 * sx, 0.0,
        r01 * sy, r11 * sy, r21 * sy, 0.0,
        r02 * sz, r12 * sz, r22 * sz, 0.0,
        tx, ty, tz, 1.0,
    ]


def _mat_apply(m: list[float], p: list[float]) -> list[float]:
    x, y, z = p
    return [
        m[0] * x + m[4] * y + m[8] * z + m[12],
        m[1] * x + m[5] * y + m[9] * z + m[13],
        m[2] * x + m[6] * y + m[10] * z + m[14],
    ]


def _mat3_inverse_transpose(m: list[float]) -> list[list[float]]:
    """Inverse-transpose of the upper-left 3x3 (row-major output 3x3)."""
    a = [m[0], m[1], m[2],
         m[4], m[5], m[6],
         m[8], m[9], m[10]]
    det = (
        a[0] * (a[4] * a[8] - a[5] * a[7])
        - a[1] * (a[3] * a[8] - a[6] * a[7])
        + a[2] * (a[3] * a[7] - a[4] * a[6])
    )
    if abs(det) < 1e-12:
        # Singular transform: pass the direction through unchanged.
        return [[1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]]
    inv = [
        [(a[4] * a[8] - a[5] * a[7]) / det,
         (a[2] * a[7] - a[1] * a[8]) / det,
         (a[1] * a[5] - a[2] * a[4]) / det],
        [(a[5] * a[6] - a[3] * a[8]) / det,
         (a[0] * a[8] - a[2] * a[6]) / det,
         (a[2] * a[3] - a[0] * a[5]) / det],
        [(a[3] * a[7] - a[4] * a[6]) / det,
         (a[1] * a[6] - a[0] * a[7]) / det,
         (a[0] * a[4] - a[1] * a[3]) / det],
    ]
    # Transpose: rows of inv^T are columns of inv.
    return [
        [inv[0][0], inv[1][0], inv[2][0]],
        [inv[0][1], inv[1][1], inv[2][1]],
        [inv[0][2], inv[1][2], inv[2][2]],
    ]


def _normal_apply(m: list[float], n: list[float]) -> list[float]:
    it = _mat3_inverse_transpose(m)
    out = [
        it[0][0] * n[0] + it[0][1] * n[1] + it[0][2] * n[2],
        it[1][0] * n[0] + it[1][1] * n[1] + it[1][2] * n[2],
        it[2][0] * n[0] + it[2][1] * n[1] + it[2][2] * n[2],
    ]
    return _normalize(out)


def _normalize(v: list[float]) -> list[float]:
    length = math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])
    if length < 1e-12:
        return [0.0, 0.0, 1.0]
    return [v[0] / length, v[1] / length, v[2] / length]


def _cross(a: list[float], b: list[float]) -> list[float]:
    return [
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    ]


def _face_normal(a: list[float], b: list[float], c: list[float]) -> list[float]:
    return _cross([b[0] - a[0], b[1] - a[1], b[2] - a[2]],
                   [c[0] - a[0], c[1] - a[1], c[2] - a[2]])


# ---------------------------------------------------------------------------
# Mesh assembly / validation
# ---------------------------------------------------------------------------


def _area_weighted_normals(
    positions: list[list[float]], indices: list[int]
) -> list[list[float]]:
    """Per-vertex area-weighted normals for a triangle list."""
    normals = [[0.0, 0.0, 0.0] for _ in positions]
    for tri in range(0, len(indices) - 2, 3):
        ia, ib, ic = indices[tri], indices[tri + 1], indices[tri + 2]
        if ia == ib or ib == ic or ia == ic:
            continue
        n = _face_normal(positions[ia], positions[ib], positions[ic])
        # Cross product magnitude == 2 * triangle area; use it as weight.
        normals[ia] = [normals[ia][k] + n[k] for k in range(3)]
        normals[ib] = [normals[ib][k] + n[k] for k in range(3)]
        normals[ic] = [normals[ic][k] + n[k] for k in range(3)]
    return [_normalize(n) for n in normals]


def _validate(vertices: list[list[float]], indices: list[int]) -> None:
    if not vertices or not indices:
        raise MeshConvertError("mesh is empty: no vertices or no indices")
    if len(indices) % 3 != 0:
        raise MeshConvertError(
            f"index count {len(indices)} is not a multiple of 3"
        )
    for vi, vert in enumerate(vertices):
        if len(vert) != 8:
            raise MeshConvertError(f"vertex {vi} has {len(vert)} fields")
        for value in vert:
            if not math.isfinite(value):
                raise MeshConvertError(f"vertex {vi} has non-finite value {value}")
    for ii, index in enumerate(indices):
        if not isinstance(index, int) or index < 0 or index >= len(vertices):
            raise MeshConvertError(
                f"index {ii} = {index} out of range [0, {len(vertices)})"
            )


def write_zcmesh(vertices: list[list[float]], indices: list[int], path: Path) -> None:
    """Serialize vertices/indices to the ``.zcmesh`` binary format."""
    _validate(vertices, indices)
    out = bytearray()
    out += MAGIC
    out += struct.pack("<III", VERSION, len(vertices), len(indices))
    for vert in vertices:
        out += struct.pack("<8f", *vert)
    for index in indices:
        out += struct.pack("<I", index)
    Path(path).write_bytes(bytes(out))


# ---------------------------------------------------------------------------
# OBJ parser
# ---------------------------------------------------------------------------


def _parse_obj_index(token: str, count: int) -> int:
    """Resolve an OBJ face token; returns a 0-based index."""
    if token == "":
        return -1
    value = int(token)
    if value < 0:
        value += count
    else:
        value -= 1
    if value < 0 or value >= count:
        raise MeshConvertError(f"OBJ index {token} out of range (count {count})")
    return value


def parse_obj(path: Path) -> tuple[list[list[float]], list[int]]:
    positions: list[list[float]] = []
    uvs: list[list[float]] = []
    normals: list[list[float]] = []

    # key = (pos_idx, uv_idx, nrm_idx) -> output vertex index
    vertex_map: dict[tuple[int, int, int], int] = {}
    vertices: list[list[float]] = []
    face_entries: list[list[tuple[int, int, int]]] = []

    text = Path(path).read_text(encoding="utf-8", errors="replace")
    for line_no, raw in enumerate(text.splitlines(), start=1):
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split()
        tag, tokens = parts[0], parts[1:]
        try:
            if tag == "v":
                positions.append([float(tokens[0]), float(tokens[1]), float(tokens[2])])
            elif tag == "vt":
                u = float(tokens[0])
                v = float(tokens[1]) if len(tokens) > 1 else 0.0
                uvs.append([u, v])
            elif tag == "vn":
                normals.append([float(tokens[0]), float(tokens[1]), float(tokens[2])])
            elif tag == "f":
                entries: list[tuple[int, int, int]] = []
                for token in tokens:
                    chunks = token.split("/")
                    pos = _parse_obj_index(chunks[0], len(positions))
                    uv = -1
                    nrm = -1
                    if len(chunks) >= 2:
                        if chunks[1] != "":
                            uv = _parse_obj_index(chunks[1], len(uvs))
                    if len(chunks) >= 3:
                        if chunks[2] != "":
                            nrm = _parse_obj_index(chunks[2], len(normals))
                    entries.append((pos, uv, nrm))
                if len(entries) < 3:
                    raise MeshConvertError(
                        f"OBJ face at line {line_no} has fewer than 3 vertices"
                    )
                # Fan triangulation, winding preserved.
                for i in range(1, len(entries) - 1):
                    face_entries.append([entries[0], entries[i], entries[i + 1]])
            # o/g/s/usemtl/mtllib and anything else are ignored.
        except MeshConvertError:
            raise
        except (ValueError, IndexError) as exc:
            raise MeshConvertError(f"OBJ line {line_no}: {exc}") from exc

    if not positions:
        raise MeshConvertError(f"{path}: no vertex data in OBJ")

    has_normals = bool(normals)
    # Resolve fan triangles through the dedup map.
    output_positions: list[list[float]] = []
    output_indices: list[int] = []

    def ensure_vertex(key: tuple[int, int, int]) -> int:
        cached = vertex_map.get(key)
        if cached is not None:
            return cached
        pos_idx, uv_idx, nrm_idx = key
        u, v = (uvs[uv_idx] if uv_idx >= 0 else [0.0, 0.0])
        n = normals[nrm_idx] if nrm_idx >= 0 else [0.0, 0.0, 1.0]
        record = [positions[pos_idx][0], positions[pos_idx][1], positions[pos_idx][2],
                  n[0], n[1], n[2], u, v]
        index = len(vertices)
        vertices.append(record)
        output_positions.append(positions[pos_idx])
        vertex_map[key] = index
        return index

    for tri in face_entries:
        ids = [ensure_vertex(entry) for entry in tri]
        output_indices.extend(ids)

    if not output_indices:
        raise MeshConvertError(f"{path}: no triangles in OBJ")

    if not has_normals:
        computed = _area_weighted_normals(output_positions, output_indices)
        for record, n in zip(vertices, computed):
            record[3], record[4], record[5] = n[0], n[1], n[2]

    _validate(vertices, output_indices)
    return vertices, output_indices


# ---------------------------------------------------------------------------
# glTF / GLB parsing
# ---------------------------------------------------------------------------


def _decode_data_uri(uri: str) -> bytes:
    # data:[<mediatype>][;base64],<data>
    if "," not in uri:
        raise MeshConvertError("malformed data URI buffer")
    _, payload = uri.split(",", 1)
    if ";base64" in uri.split(",", 1)[0]:
        return base64.b64decode(payload)
    return payload.encode("utf-8")


def _load_gltf_buffers(
    doc: dict[str, Any], source: Path, embedded_bin: bytes | None
) -> list[bytes]:
    buffers: list[bytes] = []
    for index, buffer_def in enumerate(doc.get("buffers", [])):
        uri = buffer_def.get("uri")
        if uri is None:
            if embedded_bin is not None:
                buffers.append(embedded_bin)
            else:
                raise MeshConvertError(
                    f"glTF buffer {index} has no uri and no embedded BIN chunk"
                )
            continue
        if uri.startswith("data:"):
            buffers.append(_decode_data_uri(uri))
        else:
            bin_path = source.parent / uri
            if not bin_path.is_file():
                raise MeshConvertError(f"external buffer not found: {bin_path}")
            buffers.append(bin_path.read_bytes())
    return buffers


def _read_accessor(
    doc: dict[str, Any], buffers: list[bytes], accessor_index: int
) -> list[list[float]]:
    accessor = doc["accessors"][accessor_index]
    component = accessor["componentType"]
    type_name = accessor["type"]
    if component not in _COMPONENT_SIZE:
        raise MeshConvertError(f"unsupported componentType {component}")
    if type_name not in _TYPE_COUNT:
        raise MeshConvertError(f"unsupported accessor type {type_name}")
    count = int(accessor["count"])
    width = _TYPE_COUNT[type_name]
    fmt = _COMPONENT_FORMAT[component]
    comp_size = _COMPONENT_SIZE[component]

    if "bufferView" not in accessor:
        # Sparse/empty accessor: return zero slots (validated by caller).
        return [[0.0] * width for _ in range(count)]

    view = doc["bufferViews"][accessor["bufferView"]]
    buffer_data = buffers[view["buffer"]]
    stride = view.get("byteStride") or comp_size * width
    base = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
    row: list[list[float]] = []
    for i in range(count):
        offset = base + i * stride
        if offset + comp_size * width > len(buffer_data):
            raise MeshConvertError(
                f"accessor {accessor_index} row {i} overruns buffer"
            )
        values = list(struct.unpack_from(f"<{width}{fmt}", buffer_data, offset))
        if component == _GLTF_FLOAT:
            row.append([float(v) for v in values])
        else:
            # Integer accessors: normalize to plain numbers (indices / ids).
            row.append([float(v) for v in values])
    return row


def _read_indices(
    doc: dict[str, Any], buffers: list[bytes], primitive: dict[str, Any]
) -> list[int]:
    if "indices" not in primitive:
        return list(range(int(doc["accessors"][primitive["attributes"]["POSITION"]]["count"])))
    accessor = doc["accessors"][primitive["indices"]]
    component = accessor["componentType"]
    if component not in (_GLTF_UNSIGNED_BYTE, _GLTF_UNSIGNED_SHORT, _GLTF_UNSIGNED_INT):
        raise MeshConvertError(
            f"indices componentType {component} not supported "
            "(5121 / 5123 / 5125 expected)"
        )
    values = _read_accessor(doc, buffers, primitive["indices"])
    return [int(v[0]) for v in values]


def _check_extensions(doc: dict[str, Any], primitive: dict[str, Any]) -> None:
    used = doc.get("extensionsUsed", []) or []
    if "KHR_draco_mesh_compression" in used:
        raise MeshConvertError(
            "KHR_draco_mesh_compression (Draco) is not supported by the offline converter"
        )
    ext = primitive.get("extensions", {}) or {}
    if "KHR_draco_mesh_compression" in ext:
        raise MeshConvertError(
            "primitive uses KHR_draco_mesh_compression (Draco); unsupported"
        )


def _process_primitive(
    doc: dict[str, Any],
    buffers: list[bytes],
    primitive: dict[str, Any],
    world: list[float],
    out_vertices: list[list[float]],
    out_indices: list[int],
) -> None:
    _check_extensions(doc, primitive)

    mode = primitive.get("mode", 4)
    if mode != 4:
        raise MeshConvertError(
            f"primitive mode {mode} rejected: only triangles (mode 4) are supported"
        )

    attributes = primitive.get("attributes", {})
    if "POSITION" not in attributes:
        raise MeshConvertError("primitive has no POSITION attribute")

    pos_accessor = attributes["POSITION"]
    pos_doc = doc["accessors"][pos_accessor]
    if pos_doc["componentType"] != _GLTF_FLOAT:
        raise MeshConvertError(
            "POSITION accessor must be FLOAT (5126); "
            f"got componentType {pos_doc['componentType']}"
        )

    positions = _read_accessor(doc, buffers, pos_accessor)
    indices = _read_indices(doc, buffers, primitive)

    has_normal = "NORMAL" in attributes
    if has_normal:
        normals = _read_accessor(doc, buffers, attributes["NORMAL"])
    else:
        normals = None

    has_uv = "TEXCOORD_0" in attributes
    if has_uv:
        uvs = _read_accessor(doc, buffers, attributes["TEXCOORD_0"])
    else:
        uvs = None

    if not indices:
        raise MeshConvertError("primitive has no vertices")
    if max(indices) >= len(positions) or min(indices) < 0:
        raise MeshConvertError("primitive indices reference out-of-range vertices")

    # Apply node world transform to positions and normals.
    world_positions = [_mat_apply(world, p) for p in positions]
    if normals is not None:
        world_normals = [_normal_apply(world, n) for n in normals]
    else:
        world_normals = _area_weighted_normals(world_positions, indices)

    base = len(out_vertices)
    for i, p in enumerate(world_positions):
        n = world_normals[i]
        uv = uvs[i] if uvs is not None else [0.0, 0.0]
        out_vertices.append([
            p[0], p[1], p[2],
            n[0], n[1], n[2],
            float(uv[0]), float(uv[1]),
        ])
    out_indices.extend(base + i for i in indices)


def _node_local(node: dict[str, Any]) -> list[float]:
    if "matrix" in node:
        matrix = node["matrix"]
        if len(matrix) != 16:
            raise MeshConvertError("node matrix must have 16 floats")
        return [float(v) for v in matrix]
    translation = node.get("translation", [0.0, 0.0, 0.0])
    rotation = node.get("rotation", [0.0, 0.0, 0.0, 1.0])
    scale = node.get("scale", [1.0, 1.0, 1.0])
    return _mat_trs(translation, rotation, scale)


def _traverse(
    doc: dict[str, Any],
    buffers: list[bytes],
    node_index: int,
    world: list[float],
    out_vertices: list[list[float]],
    out_indices: list[int],
) -> None:
    node = doc["nodes"][node_index]
    if "skin" in node:
        raise MeshConvertError("skinned meshes (skins) are not supported")
    local = _node_local(node)
    node_world = _mat_mul(world, local)

    if "mesh" in node:
        mesh = doc["meshes"][node["mesh"]]
        for primitive in mesh.get("primitives", []):
            _process_primitive(doc, buffers, primitive, node_world,
                              out_vertices, out_indices)

    for child in node.get("children", []):
        _traverse(doc, buffers, child, node_world, out_vertices, out_indices)


def parse_gltf(doc: dict[str, Any], source: Path, embedded_bin: bytes | None) -> tuple[list[list[float]], list[int]]:
    if doc.get("animations"):
        raise MeshConvertError("animations are not supported by the offline converter")

    extensions_used = doc.get("extensionsUsed", []) or []
    if "KHR_draco_mesh_compression" in extensions_used:
        raise MeshConvertError(
            "KHR_draco_mesh_compression (Draco) is not supported by the offline converter"
        )

    buffers = _load_gltf_buffers(doc, source, embedded_bin)

    scene_index = doc.get("scene", 0)
    scenes = doc.get("scenes", [])
    if not scenes:
        raise MeshConvertError("glTF document has no scenes")
    scene = scenes[scene_index]

    vertices: list[list[float]] = []
    indices: list[int] = []
    for node_index in scene.get("nodes", []):
        _traverse(doc, buffers, node_index, _mat_identity(), vertices, indices)

    _validate(vertices, indices)
    return vertices, indices


def _read_glb(data: bytes) -> tuple[dict[str, Any], bytes | None]:
    if len(data) < 12:
        raise MeshConvertError("GLB file too small for header")
    magic, version, length = struct.unpack_from("<III", data, 0)
    if magic != _GLB_MAGIC:
        raise MeshConvertError(f"bad GLB magic {magic:#x}")
    if version != 2:
        raise MeshConvertError(f"unsupported GLB version {version}")
    if length > len(data):
        raise MeshConvertError(f"GLB length {length} exceeds file size {len(data)}")

    offset = 12
    json_doc: dict[str, Any] | None = None
    bin_chunk: bytes | None = None
    while offset < length:
        if offset + 8 > length:
            raise MeshConvertError("GLB chunk header truncated")
        chunk_length, chunk_type = struct.unpack_from("<II", data, offset)
        offset += 8
        if offset + chunk_length > length:
            raise MeshConvertError("GLB chunk data truncated")
        chunk_data = data[offset:offset + chunk_length]
        offset += chunk_length
        # Chunks are padded to 4-byte alignment.
        offset += (4 - (chunk_length % 4)) % 4
        if chunk_type == _GLB_CHUNK_JSON:
            try:
                json_doc = json.loads(chunk_data.decode("utf-8"))
            except json.JSONDecodeError as exc:
                raise MeshConvertError(f"GLB JSON chunk invalid: {exc}") from exc
        elif chunk_type == _GLB_CHUNK_BIN:
            bin_chunk = chunk_data
        # Unknown chunk types are skipped.

    if json_doc is None:
        raise MeshConvertError("GLB has no JSON chunk")
    return json_doc, bin_chunk


def parse_glb(path: Path) -> tuple[list[list[float]], list[int]]:
    data = Path(path).read_bytes()
    doc, bin_chunk = _read_glb(data)
    return parse_gltf(doc, path, bin_chunk)


# ---------------------------------------------------------------------------
# Public API
# ---------------------------------------------------------------------------


def load_mesh(path: Path | str) -> tuple[list[list[float]], list[int]]:
    """Parse an OBJ / glTF / GLB file and return ``(vertices, indices)``.

    ``vertices`` is a list of 8-float records
    ``[px, py, pz, nx, ny, nz, u, v]``; ``indices`` is a flat triangle list.
    """
    src = Path(path)
    if not src.is_file():
        raise MeshConvertError(f"input file not found: {src}")
    suffix = src.suffix.lower()
    try:
        if suffix == ".obj":
            return parse_obj(src)
        if suffix == ".gltf":
            doc = json.loads(src.read_text(encoding="utf-8"))
            return parse_gltf(doc, src, None)
        if suffix == ".glb":
            return parse_glb(src)
        raise MeshConvertError(
            f"unsupported input extension {suffix!r} (.obj / .gltf / .glb expected)"
        )
    except MeshConvertError:
        raise
    except (json.JSONDecodeError, UnicodeDecodeError, struct.error, OSError) as exc:
        raise MeshConvertError(f"{src}: cannot parse ({exc})") from exc


# ---------------------------------------------------------------------------
# Minimal offline preview (pure stdlib: struct + zlib PNG writer)
# ---------------------------------------------------------------------------


def _png_chunk(chunk_type: bytes, data: bytes) -> bytes:
    chunk = struct.pack("<I", len(data)) + chunk_type + data
    chunk += struct.pack("<I", zlib.crc32(chunk) & 0xFFFFFFFF)
    return chunk


def write_png_rgb(width: int, height: int, pixels: list[list[int]], path: Path) -> None:
    """Write an RGB PNG from a flat ``height * width`` row of R/G/B triples."""
    raw = bytearray()
    stride = width * 3
    for y in range(height):
        raw.append(0)  # filter: none
        row = pixels[y * width:(y + 1) * width]
        for pixel in row:
            raw += bytes((max(0, min(255, pixel[0])),
                          max(0, min(255, pixel[1])),
                          max(0, min(255, pixel[2]))))
    ihdr = struct.pack("<IIBBBBB", width, height, 8, 2, 0, 0, 0)
    png = b"\x89PNG\r\n\x1a\n"
    png += _png_chunk(b"IHDR", ihdr)
    png += _png_chunk(b"IDAT", zlib.compress(bytes(raw), 9))
    png += _png_chunk(b"IEND", b"")
    Path(path).write_bytes(png)


def _bounding_box(vertices: list[list[float]]) -> tuple[list[float], list[float]]:
    mins = [min(v[axis] for v in vertices) for axis in range(3)]
    maxs = [max(v[axis] for v in vertices) for axis in range(3)]
    return mins, maxs


def render_preview(
    vertices: list[list[float]],
    indices: list[int],
    path: Path | str,
    size: int = 256,
) -> None:
    """Software-rasterize a tiny Lambert preview PNG (pure stdlib).

    Camera auto-frames the bounding box along +Z looking at the center;
    z-buffer hidden-surface removal, directional light + ambient, dark background.
    """
    _validate(vertices, indices)
    size = max(16, int(size))
    width = height = size

    mins, maxs = _bounding_box(vertices)
    center = [(mins[axis] + maxs[axis]) * 0.5 for axis in range(3)]
    radius = max(maxs[axis] - mins[axis] for axis in range(3)) * 0.5
    if radius < 1e-9:
        radius = 1.0

    # Perspective camera on the +Z axis looking at the center.
    fov = math.radians(45.0)
    dist = radius / math.tan(fov / 2.0) * 1.25
    eye = [center[0], center[1], center[2] + dist]
    forward = _normalize([center[0] - eye[0], center[1] - eye[1], center[2] - eye[2]])
    right = _normalize(_cross(forward, [0.0, 1.0, 0.0]))
    up = _cross(right, forward)

    light = _normalize([0.35, 0.55, 0.75])
    ambient = 0.35
    background = (16, 16, 22)

    pixels = [list(background) for _ in range(width * height)]
    zbuf = [math.inf] * (width * height)
    tan_half = math.tan(fov / 2.0)

    def project(p: list[float]) -> tuple[float, float, float] | None:
        t = [p[axis] - eye[axis] for axis in range(3)]
        x = sum(t[k] * right[k] for k in range(3))
        y = sum(t[k] * up[k] for k in range(3))
        z = sum(t[k] * forward[k] for k in range(3))
        if z <= 1e-6:
            return None
        ndc_x = x / (z * tan_half)
        ndc_y = y / (z * tan_half)
        sx = (ndc_x * 0.5 + 0.5) * width
        sy = (0.5 - ndc_y) * height
        return sx, sy, z

    for tri in range(0, len(indices) - 2, 3):
        ia, ib, ic = indices[tri], indices[tri + 1], indices[tri + 2]
        pa = project(vertices[ia])
        pb = project(vertices[ib])
        pc = project(vertices[ic])
        if pa is None or pb is None or pc is None:
            continue
        (ax, ay, az), (bx, by, bz), (cx, cy, cz) = pa, pb, pc

        min_x = max(0, int(math.floor(min(ax, bx, cx))))
        max_x = min(width - 1, int(math.ceil(max(ax, bx, cx))))
        min_y = max(0, int(math.floor(min(ay, by, cy))))
        max_y = min(height - 1, int(math.ceil(max(ay, by, cy))))

        denom = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        if abs(denom) < 1e-12:
            continue

        va = vertices[ia]
        vb = vertices[ib]
        vc = vertices[ic]

        for py in range(min_y, max_y + 1):
            for px in range(min_x, max_x + 1):
                w0 = ((by - cy) * (px - cx) + (cx - bx) * (py - cy)) / denom
                w1 = ((cy - ay) * (px - cx) + (ax - cx) * (py - cy)) / denom
                w2 = 1.0 - w0 - w1
                if w0 < -1e-6 or w1 < -1e-6 or w2 < -1e-6:
                    continue
                z = w0 * az + w1 * bz + w2 * bz
                if z >= zbuf[py * width + px]:
                    continue
                # Interpolate normal.
                n = [
                    w0 * va[3] + w1 * vb[3] + w2 * vc[3],
                    w0 * va[4] + w1 * vb[4] + w2 * vc[4],
                    w0 * va[5] + w1 * vb[5] + w2 * vc[5],
                ]
                n = _normalize(n)
                diffuse = max(0.0, sum(n[k] * light[k] for k in range(3)))
                shade = ambient + (1.0 - ambient) * diffuse
                shade = max(0.0, min(1.0, shade))
                base = 190
                color = (
                    int(base * shade),
                    int(base * shade),
                    int(base * shade * 1.05),
                )
                zbuf[py * width + px] = z
                pixels[py * width + px] = list(color)

    write_png_rgb(width, height, pixels, Path(path))


# ---------------------------------------------------------------------------
# File-level entry points and CLI
# ---------------------------------------------------------------------------


def convert_file(
    src: Path | str,
    dst: Path | str,
    preview: Path | str | None = None,
    size: int = 256,
) -> dict[str, Any]:
    """Load, validate and bake one mesh; optionally write a preview PNG."""
    vertices, indices = load_mesh(src)
    write_zcmesh(vertices, indices, Path(dst))
    metadata: dict[str, Any] = {
        "source": str(src),
        "mesh": str(dst),
        "vertices": len(vertices),
        "indices": len(indices),
        "triangles": len(indices) // 3,
    }
    if preview is not None:
        render_preview(vertices, indices, Path(preview), size)
        metadata["preview"] = str(preview)
    return metadata


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Offline OBJ / glTF / GLB -> .zcmesh converter with a preview PNG."
    )
    parser.add_argument("input", type=Path, help="input .obj / .gltf / .glb")
    parser.add_argument("-o", "--output", type=Path, required=True,
                        help="output .zcmesh path")
    parser.add_argument("--preview", type=Path, default=None,
                        help="optional output preview PNG path")
    parser.add_argument("--size", type=int, default=256,
                        help="preview canvas size (square, default 256)")
    args = parser.parse_args(argv)

    try:
        vertices, indices = load_mesh(args.input)
        write_zcmesh(vertices, indices, args.output)
        metadata: dict[str, Any] = {
            "source": str(args.input),
            "mesh": str(args.output),
            "vertices": len(vertices),
            "indices": len(indices),
            "triangles": len(indices) // 3,
        }
        if args.preview is not None:
            # A preview failure must not discard the baked .zcmesh.
            try:
                render_preview(vertices, indices, args.preview, args.size)
                metadata["preview"] = str(args.preview)
            except Exception as exc:  # noqa: BLE001 - preview is best-effort
                print(f"warning: preview render failed: {exc}", file=sys.stderr)
    except MeshConvertError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1
    print(json.dumps(metadata, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
