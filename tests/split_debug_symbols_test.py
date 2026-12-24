"""The packaging hook must strip staged ELF files and archive matching debug info."""
import pathlib
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import unittest

CMAKE, SCRIPT, OBJCOPY, READELF, COMPILER = sys.argv[1:6]


def sections(path):
    return subprocess.check_output([READELF, "-SW", path], text=True)


class SplitDebugSymbolsTest(unittest.TestCase):
    def setUp(self):
        self.root = pathlib.Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.root)
        self.stage = self.root / "stage"
        (self.stage / "usr/bin").mkdir(parents=True)
        self.archive = self.root / "symbols.tar.xz"

    def compile(self, name, *flags):
        source = self.root / "main.cpp"
        source.write_text("int answer() { return 42; }\nint main() { return answer() - 42; }\n")
        output = self.stage / "usr/bin" / name
        subprocess.check_call([COMPILER, "-g", *flags, source, "-o", output])
        return output

    def split(self):
        subprocess.check_call([
            CMAKE, f"-DCPACK_TEMPORARY_INSTALL_DIRECTORY={self.stage}", f"-DCPACK_LED_MATRIX_OBJCOPY={OBJCOPY}",
            f"-DCPACK_LED_MATRIX_READELF={READELF}", f"-DCPACK_LED_MATRIX_SYMBOLS_FILE={self.archive}", "-P", SCRIPT])
        extracted = self.root / "debug"
        with tarfile.open(self.archive) as tar:
            tar.extractall(extracted, filter="data") if hasattr(tarfile, "data_filter") else tar.extractall(extracted)
        return extracted

    def test_build_id_file(self):
        binary = self.compile("app", "-Wl,--build-id")
        build_id = re.search(r"Build ID: ([0-9a-f]+)", subprocess.check_output([READELF, "-n", binary], text=True)).group(1)
        debug = self.split() / ".build-id" / build_id[:2] / f"{build_id[2:]}.debug"
        self.assertIn(".debug_info", sections(debug))
        self.assertNotIn(".debug_info", sections(binary))
        self.assertIn(".symtab", sections(binary))
        self.assertIn(".gnu_debuglink", sections(binary))
        subprocess.check_call([binary])

    def test_file_without_build_id_uses_its_install_path(self):
        self.compile("app", "-Wl,--build-id=none")
        self.assertIn(".debug_info", sections(self.split() / "usr/bin/app.debug"))

    def test_other_files_are_untouched(self):
        self.compile("app", "-Wl,--build-id")
        script = self.stage / "usr/bin/launcher"
        script.write_text("#!/bin/sh\n")
        (self.stage / "usr/bin/link").symlink_to("app")
        self.split()
        self.assertEqual(script.read_text(), "#!/bin/sh\n")
        self.assertTrue((self.stage / "usr/bin/link").is_symlink())
        self.assertFalse((self.root / "stage-debug-symbols").exists())


if __name__ == "__main__":
    unittest.main(argv=sys.argv[:1])
