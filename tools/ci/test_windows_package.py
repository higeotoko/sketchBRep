"""The Windows ZIP's scripts on a small made-up environment, in a second, before the hour of building (docs/lanes/winci1.md).

    python tools/ci/test_windows_package.py
"""
from argparse import Namespace
import contextlib
import io
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock
import zipfile

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[1])]
import package_windows_local as package
import windows_runtime as runtime

REPO = Path(__file__).resolve().parents[2]


def dump(command, **_):
    """dumpbin, for files whose text is the names of the DLLs they need; git as it is."""
    if command[0] == "git":
        return "0123456789abcdef\n"
    names = Path(command[-1]).read_text(encoding="utf-8").split()
    return "Dump of file x\n\n  Image has the following dependencies:\n\n" + "".join(f"    {n}\n" for n in names) + "\n  Summary\n"


class WindowsPackage(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.at = Path(folder.name)
        self.env, self.build, self.out = self.at / "env", self.at / "build", self.at / "runtime"
        bin, plugins = "Library/bin/", "Library/lib/qt6/plugins/"
        self.put(self.env / "MSVCP140.dll", "KERNEL32.dll")
        self.package("vc14_runtime", ["MSVCP140.dll"])
        self.package("occt", self.dlls({bin + "TKernel.dll": "MSVCP140.dll api-ms-win-crt-heap-l1-1-0.dll", bin + "TKUnused.dll": ""}))
        self.package("qt6-main", self.dlls({
            bin + "Qt6Core.dll": "MSVCP140.dll", plugins + "platforms/qwindows.dll": "Qt6Core.dll freetype.dll",
            plugins + "platforms/qoffscreen.dll": "", plugins + "styles/s.dll": "", plugins + "imageformats/qico.dll": "",
            plugins + "tls/qschannelbackend.dll": "", plugins + "tls/qopensslbackend.dll": "libssl.dll"}))
        self.package("libfreetype6", self.dlls({bin + "freetype.dll": ""}), licence=False)
        self.package("libfreetype", [])
        for program in runtime.PROGRAMS:
            self.put(self.build / program, "TKernel.dll Qt6Core.dll KERNEL32.dll")
        self.put(self.build / "_deps/opennurbs-src/LICENSE", "MIT style")
        system = self.at / "windows"
        self.put(system / "System32/KERNEL32.dll", "")
        for patch in [mock.patch.dict(os.environ, {"WINDIR": str(system)}), mock.patch("subprocess.check_output", dump)]:
            patch.start()
            self.addCleanup(patch.stop)

    def put(self, path, text):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")

    def dlls(self, files):
        for name, needs in files.items():
            self.put(self.env / name, needs)
        return list(files)

    def package(self, name, files, licence=True):
        cache = self.at / "pkgs" / name
        if licence:
            self.put(cache / "info/licenses/LICENSE.txt", name)
        self.put(self.env / f"conda-meta/{name}-1.json", json.dumps(
            {"name": name, "version": "1", "license": "X", "files": files, "extracted_package_dir": str(cache)}))

    def make_runtime(self):
        argv = ["x", "--env", str(self.env), "--build", str(self.build), "--out", str(self.out)]
        with mock.patch.object(sys, "argv", argv), contextlib.redirect_stdout(io.StringIO()):
            runtime.main()

    def make_zip(self, **more):
        zip = self.at / "delivery" / "a.zip"
        args = Namespace(runtime=self.out, build=self.build, stage=self.at / "stage", output=zip, dumpbin="dumpbin",
                         sketchup_sdk=None, vc_extra=None, qt_plugin=None, ci_run="https://example.org/runs/1")
        vars(args).update(more)
        with contextlib.redirect_stdout(io.StringIO()):
            package.package(args)
        return zipfile.ZipFile(zip)

    def test_the_runtime_has_what_the_programs_need_and_no_more(self):
        self.make_runtime()
        files = {r["file"] for r in json.loads((self.out / "RUNTIME_MANIFEST.json").read_text())}
        self.assertEqual(files, {"MSVCP140.dll", "TKernel.dll", "Qt6Core.dll", "freetype.dll", "platforms/qwindows.dll",
                                 "styles/s.dll", "imageformats/qico.dll", "tls/qschannelbackend.dll"})
        self.assertTrue((self.out / "licenses/libfreetype6/LICENSE.txt").is_file())  # its sibling's
        self.assertTrue((self.out / "licenses/occt/OCCT_LGPL_EXCEPTION.txt").is_file())
        self.assertIn("| libfreetype6 | 1 | X |", (self.out / "licenses/PACKAGES.md").read_text(encoding="utf-8"))

    def test_a_dll_found_nowhere_stops_it(self):
        self.put(self.build / runtime.PROGRAMS[0], "gone.dll")
        with self.assertRaisesRegex(SystemExit, "SketchBRep.exe -> gone.dll"):
            self.make_runtime()

    def test_the_cpp_runtime_of_the_machine_is_not_enough(self):
        self.put(self.at / "windows/System32/vcruntime140.dll", "")
        self.put(self.build / runtime.PROGRAMS[0], "VCRUNTIME140.dll")
        with self.assertRaisesRegex(SystemExit, "VCRUNTIME140.dll"):
            self.make_runtime()

    def test_a_dll_without_a_licence_stops_it(self):
        (self.at / "pkgs/occt/info/licenses/LICENSE.txt").unlink()
        (self.at / "pkgs/occt/info/licenses").rmdir()
        with self.assertRaisesRegex(SystemExit, "No licence files for: occt"):
            self.make_runtime()

    def test_the_zip_says_it_has_no_sketchup(self):
        self.make_runtime()
        zip = self.make_zip()
        read = lambda name: zip.read("SketchBRep/" + name).decode("utf-8")
        self.assertIn("SketchUp（.skp）を読み書きしません", read("00_START_HERE.md"))
        self.assertNotIn("SketchUp SDK", read("THIRD_PARTY_NOTICES.md"))
        self.assertFalse([n for n in zip.namelist() if "sketchup" in n.lower() and n.lower().endswith(".dll")])
        info = json.loads(read("BUILD_INFO.json"))
        self.assertEqual((info["kind"], info["sketchup_sdk"]), ("ci-windows-portable", []))
        self.assertIn("https://example.org/runs/1", read("CI_BUILD.md"))
        self.assertNotIn("SketchBRep/LOCAL_BUILD.md", zip.namelist())
        self.assertIn("SketchBRep/examples/練習用_例題H.sbr", zip.namelist())

    def test_a_zip_with_sketchup_reads_as_before(self):
        self.make_runtime()
        sdk = self.at / "sdk"
        for name in ["SketchUpAPI.dll", "SketchUpCommonPreferences.dll"]:
            self.put(sdk / "binaries/sketchup/x64" / name, "")
        zip = self.make_zip(sketchup_sdk=sdk, ci_run=None)
        for name in ["00_START_HERE.md", "THIRD_PARTY_NOTICES.md"]:
            self.assertEqual(zip.read("SketchBRep/" + name), (REPO / "packaging" / name).read_bytes())
        self.assertIn("SketchBRep/LOCAL_BUILD.md", zip.namelist())
        self.assertEqual(json.loads(zip.read("SketchBRep/BUILD_INFO.json"))["kind"], "local-windows-portable")


if __name__ == "__main__":
    unittest.main()
