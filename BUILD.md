# Building Hatred Access

For normal installation use the release ZIP. This repository does not include Hatred or its executable.

## Native mod

On Windows x64, install Visual Studio 2022 Build Tools with Desktop development with C++ and the Windows SDK. Run native.cmd from the src directory. It builds and runs the native tests before compiling HatredAccess.dll. Use a working audio output device for the sound tests.

## Installer

Use 64-bit Python 3.12 with LIEF 1.0.0 and PyInstaller 6.22.3. From the repository root, run

    python -m PyInstaller --clean --noconfirm --onefile --windowed --name HatredAccessSetup --distpath package --exclude-module numpy --exclude-module tkinter tools/setup.py

Place HatredAccess.dll and the x64 NVDA Controller Client 2025.3.3 DLL in package/Mod. Rename the controller client to nvdaControllerClient64.dll. Include the notices and Licenses folder with the release.

The installer pins the hashes of both DLLs, the clean Steam executable, and the generated executable. A local rebuild of the mod may have a different hash. Review the build and update the corresponding constant in tools/setup.py before packaging. Never relax the game version check to accept an untested build.

To test the packaged installer without touching Steam, run the following in PowerShell with a clean copy of the supported executable.

    $process = Start-Process -FilePath .\package\HatredAccessSetup.exe -ArgumentList '--test-copy "C:\Test\Hatred-Win64-Shipping.exe"' -Wait -PassThru
    $process.ExitCode

Exit code 0 means the installer passed the version, conflict, installation and restoration checks in a temporary folder. Do not redistribute any game executables or backups.
