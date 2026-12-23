"""Local installer for Hatred Access. Operates only on the tested Steam build."""
import ctypes
import hashlib
import os
from pathlib import Path
import re
import shutil
import sys
import tempfile
import winreg

GAME = "Hatred-Win64-Shipping.exe"
ORIGINAL = "ea7c78f3ec151ce28a141ed155821d3a0d3dfee058764800a8b3629721f2f532"
INSTALLED = "2ef837dba85da88dc1d96241fb6d031d0be4f3d68370a256147b9de92d218716"
LEGACY_MOD = "2974aa9fce0e19f6273629424db4089ec977aaafac0e8685bd478912f7aaf7e9"
MOD = {
    "HatredAccess.dll": "bc0baeaea4447992f3c817e511dc1890225b274be53e085742cd5c13dc2c956d",
    "nvdaControllerClient64.dll": "1da3e5c5acc004d2aa566a17f56b51f1d2da577ae6c88bbc552662be96540a1a",
}


def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def require(ok, message):
    if not ok:
        raise ValueError(message)


def locate():
    with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"Software\Valve\Steam") as key:
        root = Path(winreg.QueryValueEx(key, "SteamPath")[0])
    config = root / "steamapps/libraryfolders.vdf"
    roots = [root]
    if config.exists():
        roots.extend(Path(p.replace(chr(92)*2, chr(92))) for p in
                     re.findall(r'"path"\s+"([^"]+)"', config.read_text(encoding="utf-8")))
    for library in roots:
        apps = library / "steamapps"
        folder = apps / "common/Hatred/Hatred/Binaries/Win64"
        if (apps / "appmanifest_341940.acf").is_file() and (folder / GAME).is_file():
            return folder.resolve()
    raise ValueError("Cannot find Hatred in Steam. Install the Windows game in Steam first.")


def change(folder, package, remove):
    exe = folder / GAME
    backup = folder / (GAME + ".hatred-access-original")
    require(digest(exe) == (INSTALLED if remove else ORIGINAL),
            "Unsupported or modified game. Only Steam Windows build 20919581 is supported. No changes made.")
    if remove or backup.exists():
        require(backup.is_file() and digest(backup) == ORIGINAL,
                "The original backup is missing or different. Use Steam to verify the game files.")
    if remove:
        os.replace(backup, exe)
        for name, expected in MOD.items():
            dest = folder / name
            if dest.is_file() and digest(dest) == expected:
                dest.unlink()
        return
    import lief
    for name, expected in MOD.items():
        dest = folder / name
        require(not dest.exists() or digest(dest) == expected, "Another version of " + name + " is present. No changes made.")
        require(digest(package / name) == expected, "Unexpected file in package. Extract the full release ZIP again.")
    with tempfile.TemporaryDirectory(dir=folder) as temp:
        out = Path(temp) / GAME
        pe = lief.PE.parse(str(exe))
        pe.add_import("HatredAccess.dll").add_entry("NativeMenu")
        cfg = lief.PE.Builder.config_t()
        cfg.imports = True
        pe.write(str(out), cfg)
        require(digest(out) == INSTALLED, "Unexpected build output. Game unchanged.")
        created = []
        try:
            for src, dst, expected in [(exe, backup, ORIGINAL)] + [
                    (package / n, folder / n, h) for n, h in MOD.items()]:
                if not dst.exists():
                    tmp = Path(temp) / dst.name
                    shutil.copyfile(src, tmp)
                    require(digest(tmp) == expected, "File copy failed.")
                    tmp.rename(dst)
                    created.append(dst)
            require(digest(exe) == ORIGINAL, "Game changed during installation.")
            os.replace(out, exe)
        except Exception:
            for path in reversed(created):
                path.unlink(missing_ok=True)
            raise


def dialog(text, flags=0):
    return ctypes.windll.user32.MessageBoxW(None, text, "Hatred Access", flags | 0x10000)


def upgrade(folder, package):
    exe = folder / GAME
    backup = folder / (GAME + ".hatred-access-original")
    name = "HatredAccess.dll"
    previous = MOD | {name: LEGACY_MOD}
    require(digest(package / name) == MOD[name],
            "Unexpected file in package. Extract the full release ZIP again.")
    with tempfile.TemporaryDirectory(dir=folder) as temp:
        staged = Path(temp) / name
        shutil.copyfile(package / name, staged)
        require(digest(staged) == MOD[name], "File copy failed.")
        require(digest(exe) == INSTALLED and backup.is_file() and digest(backup) == ORIGINAL,
                "The installed game or its original backup is different. No changes made.")
        require(all((folder / n).is_file() and digest(folder / n) == h for n, h in previous.items()),
                "The installed Hatred Access files are different. No changes made.")
        os.replace(staged, folder / name)


def main():
    try:
        folder = locate()
        remove = digest(folder / GAME) == INSTALLED
        dll = folder / "HatredAccess.dll"
        update = remove and dll.is_file() and digest(dll) == LEGACY_MOD
        if update:
            action = "Upgrade Hatred Access 0.1.0 to 0.2.0"
        elif remove:
            action = "Restore the original game and remove Hatred Access"
        else:
            action = "Back up the game executable and install Hatred Access"
        if dialog(f"{action} here?\n\n{folder}\n\nClose Hatred before choosing Yes. Saves are left alone.", 0x124) != 6:
            return
        package = Path(sys.executable if getattr(sys, "frozen", False) else __file__).resolve().parent
        if update:
            upgrade(folder, package / "Mod")
            dialog("Updated. Start NVDA and launch Hatred from Steam.")
            return
        change(folder, package / "Mod", remove)
        dialog("Original game restored." if remove else "Installed. Start NVDA and launch Hatred from Steam.")
    except Exception as error:
        dialog(f"Could not finish. Close Hatred and check that you extracted the entire ZIP.\n\n{error}", 16)
        sys.exit(1)


if __name__ == "__main__":
    if len(sys.argv) in (3, 4) and sys.argv[1] == "--test-copy":
        from test_setup import test
        package = Path(sys.executable if getattr(sys, "frozen", False) else __file__).resolve().parent
        legacy = Path(sys.argv[3]).resolve() if len(sys.argv) == 4 else None
        test(Path(sys.argv[2]).resolve(), package / "Mod", legacy)
    else:
        main()
