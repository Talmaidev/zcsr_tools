"""Unit tests for zcsr_asset_pipeline.mesh_convert.

Pure stdlib (unittest + struct + zlib + json + base64). Fixtures are generated
inside the system temporary directory; nothing is written into the repository.
"""

from __future__ import annotations

import base64
import json
import math
import os
import struct
import tempfile
import zlib
import unittest
from pathlib import Path

from zcsr_asset_pipeline.mesh_convert import (
    HEADER_SIZE,
    MAGIC,
    MeshConvertError,
    convert_file,
    load_mesh,
    parse_glb,
    render_preview,
    write_zcmesh,
)


def _near(a: float, b: float, tol: float = 1e-5) -> bool:
    return abs(a - b) <= tol


# ---------------------------------------------------------------------------
# OBJ fixtures
# ---------------------------------------------------------------------------


def _write_obj(tmp: Path, name: str, body: str) -> Path:
    path = tmp / name
    path.write_text(body, encoding="utf-8")
    return path


class ObjTests(unittest.TestCase):
    def test_quad_fan_triangulation(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            tmp = Path(td)
            src = _write_obj(tmp, "quad.obj", "\n".join([
                "v 0 0 0",
                "v 1 0 0",
                "v 1 1 0",
                "v 0 1 0",
                "f 1 2 3 4",
            ]))
            verts, indices = load_mesh(src)
        self.assertEqual(len(verts), 4)
        self.assertEqual(len(indices), 6)
        self.assertEqual(indices, [0, 1, 2, 0, 2, 3])
        for v in verts:
            self.assertEqual(len(v), 8)
            self.assertTrue(all(math.isfinite(x) for x in v))

    def test_polygon_pentagon(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            tmp = Path(td)
            src = _write_obj(tmp, "pent.obj", "\n".join([
                "v 0 0 0", "v 1 0 0", "v 1.5 1 0", "v 0.5 2 0", "v -0.5 1 0",
                "f 1 2 3 4 5",
            ]))
            verts, indices = load_mesh(src)
        self.assertEqual(len(verts), 5)
        # Pentagon fan: 3 triangles -> 9 indices.
        self.assertEqual(len(indices), 9)
        self.assertEqual(indices, [0, 1, 2, 0, 2, 3, 0, 3, 4])

    def test_negative_relative_indices(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            tmp = Path(td)
            src = _write_obj(tmp, "neg.obj", "\n".join([
                "v 0 0 0",
                "v 1 0 0",
                "v 0 1 0",
                "f -3 -2 -1",
            ]))
            verts, indices = load_mesh(src)
        self.assertEqual(indices, [0, 1, 2])
        self.assertEqual(verts[0][:3], [0.0, 0.0, 0.0])
        self.assertEqual(verts[1][:3], [1.0, 0.0, 0.0])
        self.assertEqual(verts[2][:3], [0.0, 1.0, 0.0])

    def test_missing_normals_are_computed(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            tmp = Path(td)
            src = _write_obj(tmp, "nonorm.obj", "\n".join([
                "v 0 0 0", "v 1 0 0", "v 0 1 0",
                "f 1 2 3",
            ]))
            verts, indices = load_mesh(src)
        self.assertEqual(len(indices), 3)
        for v in verts:
            n = v[3:6]
            length = math.sqrt(sum(x * x for x in n))
            self.assertAlmostEqual(length, 1.0, places=5)
            # Flat triangle in z=0: normal along +Z (winding preserved).
            self.assertTrue(abs(n[2]) > 0.99)

    def test_vn_vt_dedup_and_attributes(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            tmp = Path(td)
            # Two triangles sharing position 1 but with distinct UVs/normals;
            # the (pos, uv, nrm) tuple map must expand the shared position.
            src = _write_obj(tmp, "uv.obj", "\n".join([
                "v 0 0 0", "v 1 0 0", "v 0 1 0", "v 1 1 0",
                "vt 0 0", "vt 1 1",
                "vn 0 0 1",
                "f 1/1/1 2/1/1 3/1/1",
                "f 2/2/1 4/2/1 3/2/1",
            ]))
            verts, indices = load_mesh(src)
        self.assertEqual(len(indices), 6)
        # Shared position 1 appears once per distinct UV tuple.
        uvs = {tuple(round(x, 6) for x in v[6:8]) for v in verts}
        self.assertIn((0.0, 0.0), uvs)
        self.assertIn((1.0, 1.0), uvs)
        for v in verts:
            self.assertEqual(v[3:6], [0.0, 0.0, 1.0])


# ---------------------------------------------------------------------------
# glTF / GLB fixtures
# ---------------------------------------------------------------------------


def _vec3_bytes(vectors: list[list[float]]) -> bytes:
    return b"".join(struct.pack("<3f", *v) for v in vectors)


def _vec2_bytes(vectors: list[list[float]]) -> bytes:
    return b"".join(struct.pack("<2f", *v) for v in vectors)


def _scalar_u32_bytes(indices: list[int]) -> bytes:
    return b"".join(struct.pack("<I", i) for i in indices)


_RECORD_SIZE = {"VEC3": 12, "VEC2": 8, "SCALAR": 4}


def _build_gltf_doc(
    positions: list[list[float]],
    indices: list[int] | None,
    normals: list[list[float]] | None = None,
    uvs: list[list[float]] | None = None,
    node: dict | None = None,
) -> tuple[dict, bytes]:
    """Build a minimal glTF doc + one concatenated binary buffer."""
    accessors: list[dict] = []
    views: list[dict] = []
    blob = bytearray()

    def add_view(data: bytes, type_name: str, component: int) -> int:
        nonlocal blob
        offset = len(blob)
        blob += data
        view_index = len(views)
        views.append({"buffer": 0, "byteOffset": offset, "byteLength": len(data)})
        accessors.append({
            "bufferView": view_index,
            "componentType": component,
            "count": len(data) // _RECORD_SIZE[type_name],
            "type": type_name,
            "byteOffset": 0,
        })
        return len(accessors) - 1

    pos_accessor = add_view(_vec3_bytes(positions), "VEC3", 5126)
    normal_accessor = None
    uv_accessor = None
    if normals is not None:
        normal_accessor = add_view(_vec3_bytes(normals), "VEC3", 5126)
    if uvs is not None:
        uv_accessor = add_view(_vec2_bytes(uvs), "VEC2", 5126)
    index_accessor = None
    if indices is not None:
        index_accessor = add_view(_scalar_u32_bytes(indices), "SCALAR", 5125)

    attributes: dict[str, int] = {"POSITION": pos_accessor}
    if normal_accessor is not None:
        attributes["NORMAL"] = normal_accessor
    if uv_accessor is not None:
        attributes["TEXCOORD_0"] = uv_accessor

    primitive: dict = {"attributes": attributes, "mode": 4}
    if index_accessor is not None:
        primitive["indices"] = index_accessor

    node_def = node or {"mesh": 0}
    doc = {
        "scene": 0,
        "scenes": [{"nodes": [0]}],
        "nodes": [node_def],
        "meshes": [{"primitives": [primitive]}],
        "accessors": accessors,
        "bufferViews": views,
        "buffers": [{"byteLength": len(blob)}],
    }
    return doc, bytes(blob)


class GltfExternalBinTests(unittest.TestCase):
    def test_indexed_external_bin(self) -> None:
        positions = [[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0]]
        normals = [[0.0, 0.0, 1.0]] * 3
        uvs = [[0.0, 0.0], [1.0, 0.0], [0.0, 1.0]]
        indices = [0, 1, 2]
        doc, blob = _build_gltf_doc(positions, indices, normals, uvs)
        doc["buffers"][0]["uri"] = "data.bin"

        with tempfile.TemporaryDirectory() as td:
            tmp = Path(td)
            (tmp / "data.bin").write_bytes(blob)
            src = tmp / "scene.gltf"
            src.write_text(json.dumps(doc), encoding="utf-8")
            verts, out_indices = load_mesh(src)

        self.assertEqual(len(verts), 3)
        self.assertEqual(out_indices, [0, 1, 2])
        for v, p, n, uv in zip(verts, positions, normals, uvs):
            self.assertEqual(v[:3], p)
            self.assertEqual(v[3:6], n)
            self.assertEqual(v[6:8], uv)

    def test_no_indices_sequential(self) -> None:
        positions = [[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0]]
        doc, blob = _build_gltf_doc(positions, None)
        doc["buffers"][0]["uri"] = "data.bin"

        with tempfile.TemporaryDirectory() as td:
            tmp = Path(td)
            (tmp / "data.bin").write_bytes(blob)
            src = tmp / "scene.gltf"
            src.write_text(json.dumps(doc), encoding="utf-8")
            verts, out_indices = load_mesh(src)

        self.assertEqual(len(verts), 3)
        self.assertEqual(out_indices, [0, 1, 2])
        # Missing normals are computed.
        for v in verts:
            self.assertAlmostEqual(math.sqrt(sum(x * x for x in v[3:6])), 1.0, places=5)


class GltfBase64Tests(unittest.TestCase):
    def test_embedded_base64_buffer(self) -> None:
        positions = [[0.0, 0.0, 0.0], [2.0, 0.0, 0.0], [0.0, 2.0, 0.0]]
        doc, blob = _build_gltf_doc(positions, [0, 1, 2])
        b64 = base64.b64encode(blob).decode("ascii")
        doc["buffers"][0]["uri"] = "data:application/octet-stream;base64," + b64

        with tempfile.TemporaryDirectory() as td:
            tmp = Path(td)
            src = tmp / "scene.gltf"
            src.write_text(json.dumps(doc), encoding="utf-8")
            verts, out_indices = load_mesh(src)

        self.assertEqual(len(verts), 3)
        self.assertEqual(out_indices, [0, 1, 2])
        self.assertEqual(verts[1][:3], [2.0, 0.0, 0.0])


class GltfTransformTests(unittest.TestCase):
    def test_trs_translation_scale(self) -> None:
        positions = [[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0]]
        normals = [[0.0, 0.0, 1.0]] * 3
        node = {
            "translation": [2.0, 3.0, 4.0],
            "rotation": [0.0, 0.0, 0.0, 1.0],
            "scale": [2.0, 1.0, 1.0],
            "mesh": 0,
        }
        doc, blob = _build_gltf_doc(positions, [0, 1, 2], normals, node=node)
        doc["buffers"][0]["uri"] = "data.bin"

        with tempfile.TemporaryDirectory() as td:
            tmp = Path(td)
            (tmp / "data.bin").write_bytes(blob)
            src = tmp / "scene.gltf"
            src.write_text(json.dumps(doc), encoding="utf-8")
            verts, _ = load_mesh(src)

        expected = [[2.0, 3.0, 4.0], [4.0, 3.0, 4.0], [2.0, 4.0, 4.0]]
        for v, want in zip(verts, expected):
            self.assertTrue(all(_near(a, b) for a, b in zip(v[:3], want)), (v, want))
        # Unchanged Z normal under this TRS.
        for v in verts:
            self.assertTrue(_near(v[5], 1.0))

    def test_matrix_nonuniform_scale_normal(self) -> None:
        positions = [[1.0, 1.0, 0.0], [2.0, 1.0, 0.0], [1.0, 2.0, 0.0]]
        # Normal (1,1,0) normalized; non-uniform scale diag(2,1,1).
        n0 = 1.0 / math.sqrt(2.0)
        normals = [[n0, n0, 0.0]] * 3
        # Column-major matrix: scale diag(2,1,1).
        matrix = [2.0, 0.0, 0.0, 0.0,
                  0.0, 1.0, 0.0, 0.0,
                  0.0, 0.0, 1.0, 0.0,
                  0.0, 0.0, 0.0, 1.0]
        node = {"matrix": matrix, "mesh": 0}
        doc, blob = _build_gltf_doc(positions, [0, 1, 2], normals, node=node)
        doc["buffers"][0]["uri"] = "data.bin"

        with tempfile.TemporaryDirectory() as td:
            tmp = Path(td)
            (tmp / "data.bin").write_bytes(blob)
            src = tmp / "scene.gltf"
            src.write_text(json.dumps(doc), encoding="utf-8")
            verts, _ = load_mesh(src)

        v = verts[0]
        self.assertTrue(_near(v[0], 2.0))
        self.assertTrue(_near(v[1], 1.0))
        # M^-T = diag(1/2,1,1): normal x halved, then renormalized.
        nx, ny, nz = v[3:6]
        self.assertTrue(_near(nz, 0.0))
        self.assertLess(nx / ny, 0.6)  # 0.5 : 1 ratio after normalization
        self.assertAlmostEqual(math.sqrt(nx * nx + ny * ny + nz * nz), 1.0, places=5)


class GlbTests(unittest.TestCase):
    def _build_glb(self, doc: dict, blob: bytes) -> bytes:
        json_bytes = json.dumps(doc).encode("utf-8")
        json_pad = b" " * ((4 - len(json_bytes) % 4) % 4)
        bin_pad = b" " * ((4 - len(blob) % 4) % 4)
        total = 12 + 8 + len(json_bytes) + len(json_pad) + 8 + len(blob) + len(bin_pad)
        out = struct.pack("<III", 0x46546C67, 2, total)
        out += struct.pack("<II", len(json_bytes), 0x4E4F534A)
        out += json_bytes + json_pad
        out += struct.pack("<II", len(blob), 0x004E4942)
        out += blob + bin_pad
        return out

    def test_glb_roundtrip(self) -> None:
        positions = [[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0]]
        doc, blob = _build_gltf_doc(positions, [0, 1, 2])
        glb = self._build_glb(doc, blob)

        with tempfile.TemporaryDirectory() as td:
            tmp = Path(td)
            src = tmp / "scene.glb"
            src.write_bytes(glb)
            verts, indices = load_mesh(src)

        self.assertEqual(len(verts), 3)
        self.assertEqual(indices, [0, 1, 2])
        self.assertEqual(verts[1][:3], [1.0, 0.0, 0.0])


# ---------------------------------------------------------------------------
# Binary format tests
# ---------------------------------------------------------------------------


class ZcmeshFormatTests(unittest.TestCase):
    def test_header_and_32_byte_layout(self) -> None:
        verts = [
            [0.1, 0.2, 0.3, 0.0, 0.0, 1.0, 0.4, 0.5],
            [1.1, 1.2, 1.3, 0.0, 0.0, 1.0, 0.6, 0.7],
            [2.1, 2.2, 2.3, 0.0, 0.0, 1.0, 0.8, 0.9],
        ]
        indices = [0, 1, 2]
        with tempfile.TemporaryDirectory() as td:
            dst = Path(td) / "out.zcmesh"
            write_zcmesh(verts, indices, dst)
            data = dst.read_bytes()

        self.assertEqual(len(data), HEADER_SIZE + len(verts) * 32 + len(indices) * 4)
        magic, version, vc, ic = struct.unpack_from("<8sIII", data, 0)
        self.assertEqual(magic, MAGIC)
        self.assertEqual(version, 1)
        self.assertEqual(vc, 3)
        self.assertEqual(ic, 3)

        for i, v in enumerate(verts):
            record = struct.unpack_from("<8f", data, HEADER_SIZE + i * 32)
            for got, want in zip(record, v):
                self.assertAlmostEqual(got, want, places=5)
        back = struct.unpack_from("<3I", data, HEADER_SIZE + vc * 32)
        self.assertEqual(list(back), indices)

    def test_index_bounds_and_triangle_count(self) -> None:
        verts = [[0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0]] * 3
        indices = [0, 1, 2]
        with tempfile.TemporaryDirectory() as td:
            dst = Path(td) / "out.zcmesh"
            write_zcmesh(verts, indices, dst)  # should not raise

    def test_empty_mesh_rejected(self) -> None:
        with self.assertRaises(MeshConvertError):
            write_zcmesh([], [], Path(tempfile.gettempdir()) / "empty.zcmesh")

    def test_non_finite_rejected(self) -> None:
        verts = [[float("inf"), 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0]]
        with self.assertRaises(MeshConvertError):
            write_zcmesh(verts, [0], Path(tempfile.gettempdir()) / "inf.zcmesh")

    def test_index_out_of_range_rejected(self) -> None:
        verts = [[0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0]]
        with self.assertRaises(MeshConvertError):
            write_zcmesh(verts, [5], Path(tempfile.gettempdir()) / "oor.zcmesh")


# ---------------------------------------------------------------------------
# Error / rejection tests
# ---------------------------------------------------------------------------


class RejectionTests(unittest.TestCase):
    def test_dirty_obj_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            src = Path(td) / "dirty.obj"
            src.write_bytes(b"\x00\x01\x02 not an obj \xff\xfe garbage")
            with self.assertRaises(MeshConvertError):
                load_mesh(src)

    def test_non_triangle_mode_rejected(self) -> None:
        positions = [[0.0, 0.0, 0.0], [1.0, 0.0, 0.0]]
        doc, blob = _build_gltf_doc(positions, None)
        doc["meshes"][0]["primitives"][0]["mode"] = 1  # points
        doc["buffers"][0]["uri"] = "data.bin"
        with tempfile.TemporaryDirectory() as td:
            tmp = Path(td)
            (tmp / "data.bin").write_bytes(blob)
            src = tmp / "scene.gltf"
            src.write_text(json.dumps(doc), encoding="utf-8")
            with self.assertRaises(MeshConvertError):
                load_mesh(src)

    def test_draco_extension_rejected(self) -> None:
        positions = [[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0]]
        doc, blob = _build_gltf_doc(positions, [0, 1, 2])
        doc["extensionsUsed"] = ["KHR_draco_mesh_compression"]
        doc["buffers"][0]["uri"] = "data.bin"
        with tempfile.TemporaryDirectory() as td:
            tmp = Path(td)
            (tmp / "data.bin").write_bytes(blob)
            src = tmp / "scene.gltf"
            src.write_text(json.dumps(doc), encoding="utf-8")
            with self.assertRaises(MeshConvertError):
                load_mesh(src)

    def test_skin_rejected(self) -> None:
        positions = [[0.0, 0.0, 0.0], [1.0, 0.0, 0.0], [0.0, 1.0, 0.0]]
        doc, blob = _build_gltf_doc(positions, [0, 1, 2])
        doc["nodes"][0]["skin"] = 0
        doc["skins"] = [{"joints": [0]}]
        doc["buffers"][0]["uri"] = "data.bin"
        with tempfile.TemporaryDirectory() as td:
            tmp = Path(td)
            (tmp / "data.bin").write_bytes(blob)
            src = tmp / "scene.gltf"
            src.write_text(json.dumps(doc), encoding="utf-8")
            with self.assertRaises(MeshConvertError):
                load_mesh(src)

    def test_position_non_float_rejected(self) -> None:
        positions = [[0.0, 0.0, 0.0], [1.0, 0.0, 0.0]]
        doc, blob = _build_gltf_doc(positions, None)
        doc["accessors"][0]["componentType"] = 5123  # unsigned short
        doc["buffers"][0]["uri"] = "data.bin"
        with tempfile.TemporaryDirectory() as td:
            tmp = Path(td)
            (tmp / "data.bin").write_bytes(blob)
            src = tmp / "scene.gltf"
            src.write_text(json.dumps(doc), encoding="utf-8")
            with self.assertRaises(MeshConvertError):
                load_mesh(src)

    def test_unsupported_extension_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            src = Path(td) / "scene.xyz"
            src.write_text("hello", encoding="utf-8")
            with self.assertRaises(MeshConvertError):
                load_mesh(src)


# ---------------------------------------------------------------------------
# Preview tests
# ---------------------------------------------------------------------------


class PreviewTests(unittest.TestCase):
    def _read_png(self, path: Path) -> tuple[int, int, list[bytes]]:
        data = path.read_bytes()
        self.assertEqual(data[:8], b"\x89PNG\r\n\x1a\n")
        pos = 8
        width = height = 0
        idat = b""
        while pos < len(data):
            length, chunk_type = struct.unpack_from("<I4s", data, pos)
            pos += 8
            chunk = data[pos:pos + length]
            if chunk_type == b"IHDR":
                width, height = struct.unpack_from("<II", chunk, 0)
            elif chunk_type == b"IDAT":
                idat += chunk
            pos += length + 4
        raw = zlib.decompress(idat)
        stride = width * 3
        rows = []
        for y in range(height):
            rows.append(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        return width, height, rows

    def test_preview_png_valid_and_lit(self) -> None:
        verts = [
            [-1.0, -1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0],
            [1.0, -1.0, 0.0, 0.0, 0.0, 1.0, 1.0, 0.0],
            [0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.5, 1.0],
        ]
        indices = [0, 1, 2]
        with tempfile.TemporaryDirectory() as td:
            png = Path(td) / "preview.png"
            render_preview(verts, indices, png, size=128)
            width, height, rows = self._read_png(png)

        self.assertEqual((width, height), (128, 128))
        lit = 0
        for row in rows:
            for x in range(width):
                r, g, b = row[x * 3:x * 3 + 3]
                if (r, g, b) != (16, 16, 22):
                    lit += 1
        self.assertGreater(lit, 100)

    def test_convert_file_with_preview(self) -> None:
        with tempfile.TemporaryDirectory() as td:
            tmp = Path(td)
            src = tmp / "m.obj"
            src.write_text("\n".join([
                "v 0 0 0", "v 1 0 0", "v 0 1 0", "f 1 2 3",
            ]), encoding="utf-8")
            mesh = tmp / "m.zcmesh"
            png = tmp / "m.png"
            meta = convert_file(src, mesh, preview=png, size=64)
            self.assertTrue(mesh.is_file())
            self.assertTrue(png.is_file())
            self.assertEqual(meta["triangles"], 1)


if __name__ == "__main__":
    unittest.main()
