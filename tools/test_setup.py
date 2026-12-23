"""Run against a clean executable and an extracted release. Never edits the supplied game."""
from pathlib import Path
import tempfile
import shutil
import sys
import setup as mod


def test(original, payload, legacy=None):
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        exe = root / mod.GAME
        exe.write_bytes(b"unsupported")
        try:
            mod.change(root, payload, False)
        except ValueError:
            assert exe.read_bytes() == b"unsupported"
        else:
            raise AssertionError("Wrong executable accepted")
        shutil.copyfile(original, exe)
        other = root / "HatredAccess.dll"
        other.write_bytes(b"existing mod")
        try:
            mod.change(root, payload, False)
        except ValueError:
            assert other.read_bytes() == b"existing mod" and mod.digest(exe) == mod.ORIGINAL
        else:
            raise AssertionError("DLL collision accepted")
        other.unlink()
        mod.change(root, payload, False)
        assert mod.digest(exe) == mod.INSTALLED
        assert all(mod.digest(root / n) == h for n,h in mod.MOD.items())
        if legacy:
            assert mod.digest(legacy) == mod.LEGACY_MOD
            shutil.copyfile(legacy, other)
            backup = root / (mod.GAME + ".hatred-access-original")
            backup.write_bytes(b"wrong backup")
            try:
                mod.upgrade(root, payload)
            except ValueError:
                assert mod.digest(other) == mod.LEGACY_MOD and mod.digest(exe) == mod.INSTALLED
            else:
                raise AssertionError("Upgrade accepted wrong backup")
            shutil.copyfile(original, backup)
            mod.upgrade(root, payload)
            assert all(mod.digest(root / n) == h for n, h in mod.MOD.items())
            assert mod.digest(backup) == mod.ORIGINAL and mod.digest(exe) == mod.INSTALLED
            print("Passed beta upgrade and invalid backup checks")
        mod.change(root, payload, True)
        assert mod.digest(exe) == mod.ORIGINAL and list(root.iterdir()) == [exe]
        print("Passed build guard, conflict, exact install and restore tests")


if __name__ == "__main__":
    test(Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3]) if len(sys.argv) == 4 else None)
