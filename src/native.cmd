@call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cl /nologo /utf-8 /std:c++20 /EHsc /MT /O2 /DTEST Native.cpp user32.lib /Fe:MenuTest.exe || exit /b 1
MenuTest.exe || exit /b 1
cl /nologo /utf-8 /std:c++20 /EHsc /MT /O2 /LD Native.cpp user32.lib /link /out:HatredAccess.dll

