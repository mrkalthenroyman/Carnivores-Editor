"""Regression tests for Carnivores Blender Map Importer v0.2.5.

Run from repository root:
    python -m unittest discover -s tests -v

These tests use only the Python standard library and do not require Blender.
The AREA2 data integration test is skipped when the extraction files are absent.
"""
from __future__ import annotations

import importlib.util
import pathlib
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
IMPORTER_PATH = ROOT / "Carnivores_Blender_Map_Importer_v0_2_5.py"

_SPEC = importlib.util.spec_from_file_location("carnivores_importer_v025", IMPORTER_PATH)
if _SPEC is None or _SPEC.loader is None:
    raise RuntimeError("Could not load the v0.2.5 importer module.")
_IMPORTER = importlib.util.module_from_spec(_SPEC)
sys.modules[_SPEC.name] = _IMPORTER
_SPEC.loader.exec_module(_IMPORTER)

# Source-order UV coordinates normalized from TCMIN/TCMAX in
# Carnivores/RenderSoft.cpp: DrawTPlane() and DrawTPlaneClip().
# Key: (ReverseOn, texture_layer); layer 1 = SECONT FALSE / TMap1,
# layer 2 = SECONT TRUE / TMap2. Tuple order is scrp[0], scrp[1], scrp[2].
ENGINE_REFERENCE = {
    (False, 1): (
        ((0.0, 0.0), (1.0, 0.0), (1.0, 1.0)),
        ((0.0, 1.0), (0.0, 0.0), (1.0, 0.0)),
        ((1.0, 1.0), (0.0, 1.0), (0.0, 0.0)),
        ((1.0, 0.0), (1.0, 1.0), (0.0, 1.0)),
    ),
    (False, 2): (
        ((0.0, 0.0), (1.0, 1.0), (0.0, 1.0)),
        ((0.0, 1.0), (1.0, 0.0), (1.0, 1.0)),
        ((1.0, 1.0), (0.0, 0.0), (1.0, 0.0)),
        ((1.0, 0.0), (0.0, 1.0), (0.0, 0.0)),
    ),
    (True, 1): (
        ((0.0, 0.0), (1.0, 0.0), (0.0, 1.0)),
        ((0.0, 1.0), (0.0, 0.0), (1.0, 1.0)),
        ((1.0, 1.0), (0.0, 1.0), (1.0, 0.0)),
        ((1.0, 0.0), (1.0, 1.0), (0.0, 0.0)),
    ),
    (True, 2): (
        ((0.0, 1.0), (1.0, 0.0), (1.0, 1.0)),
        ((1.0, 1.0), (0.0, 0.0), (1.0, 0.0)),
        ((1.0, 0.0), (0.0, 1.0), (0.0, 0.0)),
        ((0.0, 0.0), (1.0, 1.0), (0.0, 1.0)),
    ),
}


class TestEngineUVParity(unittest.TestCase):
    def test_all_sixteen_renderer_cases_match(self) -> None:
        self.assertEqual(set(_IMPORTER.ENGINE_TRIANGLE_UVS), set(ENGINE_REFERENCE))
        for key, directions in ENGINE_REFERENCE.items():
            reverse, layer = key
            with self.subTest(reverse=reverse, layer=layer):
                for direction, expected in enumerate(directions):
                    with self.subTest(direction=direction):
                        self.assertEqual(
                            _IMPORTER.engine_triangle_uvs(reverse, layer, direction),
                            expected,
                        )

    def test_corrected_exception_is_explicit(self) -> None:
        self.assertEqual(
            _IMPORTER.engine_triangle_uvs(True, 1, 2),
            ((1.0, 1.0), (0.0, 1.0), (1.0, 0.0)),
        )

    def test_invalid_layer_and_direction_are_rejected(self) -> None:
        with self.assertRaises(ValueError):
            _IMPORTER.engine_triangle_uvs(False, 0, 0)
        with self.assertRaises(ValueError):
            _IMPORTER.engine_triangle_uvs(False, 1, 4)

    def test_engine_triangle_diagonals(self) -> None:
        self.assertEqual(
            _IMPORTER.cell_triangle_corners(False),
            ((0, 1, 2), (0, 2, 3)),
        )
        self.assertEqual(
            _IMPORTER.cell_triangle_corners(True),
            ((0, 1, 3), (3, 1, 2)),
        )


class TestAREA2Coverage(unittest.TestCase):
    def test_disputed_case_occurs_in_area2_tmap1(self) -> None:
        fmap_path = ROOT / "AREA2_FULL_EXTRACTION" / "01_MAP" / "layers_raw" / "FMap.bin"
        tmap1_path = ROOT / "AREA2_FULL_EXTRACTION" / "01_MAP" / "layers_raw" / "TMap1.bin"
        if not fmap_path.is_file() or not tmap1_path.is_file():
            self.skipTest("AREA2 raw layer files are not present in this checkout.")

        fmap = fmap_path.read_bytes()
        tmap1 = tmap1_path.read_bytes()
        self.assertEqual(len(fmap), 512 * 512)
        self.assertEqual(len(tmap1), 512 * 512)

        count = 0
        used_texture_indices = set()
        for y in range(511):
            row = y * 512
            for x in range(511):
                index = row + x
                flags = fmap[index]
                if (flags & 0x40) and (flags & 0x03) == 2:
                    count += 1
                    used_texture_indices.add(tmap1[index])

        # The engine renders cells only for x,y in [0, ctMapSize-2].
        self.assertEqual(count, 9238)
        self.assertEqual(len(used_texture_indices), 44)


if __name__ == "__main__":
    unittest.main()
