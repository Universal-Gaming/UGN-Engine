"""Packaging guards only; real engine/export execution happens in Windows CI."""

import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import ugn_windows_exports as exports


COMMIT = "0123456789abcdef0123456789abcdef01234567"
VERSION = "2.0.stable.ugn-preview.012345678"


class TemplateIdentityTests(unittest.TestCase):
    def test_compiled_configuration_retains_patch_and_precision(self):
        self.assertEqual(exports.template_version(VERSION, COMMIT), "2.0.stable")
        self.assertEqual(exports.template_version("2.1.3.beta.double.ugn-preview.012345678\n", COMMIT), "2.1.3.beta.double")

    def test_different_commit_or_upstream_binary_is_rejected(self):
        for version in ("2.0.stable.ugn-preview.aaaaaaaaa", "2.0.stable.official.012345678", "../../2.0.stable.ugn-preview.012345678"):
            with self.subTest(version=version), self.assertRaises(RuntimeError):
                exports.template_version(version, COMMIT)

    def test_component_rejects_tampered_or_mixed_build_files(self):
        with tempfile.TemporaryDirectory() as temp:
            directory = Path(temp)
            payload = directory / "windows_debug_x86_64.exe"
            payload.write_bytes(b"manifest integrity fixture, not an executable")
            manifest = {
                "source_commit": COMMIT, "target": "template_debug", "version_output": VERSION,
                "files": {payload.name: exports.digest(payload)},
            }
            (directory / "component-info.json").write_text(json.dumps(manifest), encoding="utf-8")
            exports.verify_component(directory, COMMIT, "template_debug")
            with self.assertRaisesRegex(RuntimeError, "another source revision"):
                exports.verify_component(directory, "f" * 40, "template_debug")
            with self.assertRaisesRegex(RuntimeError, "wrong build target"):
                exports.verify_component(directory, COMMIT, "template_release")
            payload.write_bytes(b"changed bytes")
            with self.assertRaisesRegex(RuntimeError, "checksum mismatch"):
                exports.verify_component(directory, COMMIT, "template_debug")

    def test_unmanifested_runtime_file_is_rejected(self):
        with tempfile.TemporaryDirectory() as temp:
            directory = Path(temp)
            (directory / "component-info.json").write_text(json.dumps({
                "source_commit": COMMIT, "target": "template_debug", "version_output": VERSION, "files": {},
            }), encoding="utf-8")
            (directory / "unexpected.dll").write_bytes(b"unlisted runtime")
            with self.assertRaisesRegex(RuntimeError, "file list"):
                exports.verify_component(directory, COMMIT, "template_debug")


class RuntimeEvidenceTests(unittest.TestCase):
    def test_actual_scene_start_and_delayed_continuation_are_required(self):
        valid = "UGN_EXPORT_SMOKE_2D_READY\nUGN_EXPORT_SMOKE_2D_TICKED\n"
        exports.check_runtime_markers(valid, "2d")
        for output in ("", "UGN_EXPORT_SMOKE_2D_READY\n", valid + valid, "UGN_EXPORT_SMOKE_2D_TICKED\nUGN_EXPORT_SMOKE_2D_READY\n"):
            with self.subTest(output=output), self.assertRaises(RuntimeError):
                exports.check_runtime_markers(output, "2d")

    def test_2d_output_cannot_pass_the_3d_runtime_gate(self):
        with self.assertRaises(RuntimeError):
            exports.check_runtime_markers("UGN_EXPORT_SMOKE_2D_READY\nUGN_EXPORT_SMOKE_2D_TICKED\n", "3d")


if __name__ == "__main__":
    unittest.main()
