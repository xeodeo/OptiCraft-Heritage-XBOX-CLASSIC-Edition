@echo off
rem Builds dump_cpp.exe (host twin of the console 1.7.10 overworld generator) with MSVC.
rem Never /fp:fast: the dump must match the jar bit for bit.
rem   build_host.bat [outdir]       x64, SSE2 (the reference build)
rem   build_host.bat outdir x86     32-bit /arch:SSE /fp:strict (doubles on x87), the Xbox flags (cmake/xbox.cmake)
setlocal
set "HERE=%~dp0"
set "ROOT=%HERE%..\.."
set "OUT=%~1"
if "%OUT%"=="" set "OUT=%HERE%out"
if not exist "%OUT%" mkdir "%OUT%"
set "FPFLAGS=/fp:precise"
set "EXE=dump_cpp.exe"
set "VCVARS=vcvars64.bat"
if /i "%~2"=="x86" set "FPFLAGS=/arch:SSE /fp:strict /D_M_FP_FAST /DPLATFORM_RANDOM_SPLIT_MULTIPLY=1"
if /i "%~2"=="x86" set "EXE=dump_cpp_x86.exe"
if /i "%~2"=="x86" set "VCVARS=vcvars32.bat"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\%VCVARS%" >nul || exit /b 1
set "S=%ROOT%\src\net\minecraft\src"
cl /nologo /O2 %FPFLAGS% /EHsc /std:c++17 /W3 /DPLATFORM_PC=1 ^
   /I "%ROOT%\src" /I "%S%" ^
   /Fo"%OUT%\\" /Fe"%OUT%\%EXE%" ^
   "%HERE%dump_cpp.cpp" ^
   "%S%\GenLayer.cpp" "%S%\GenLayer1710.cpp" "%S%\Biome1710.cpp" "%S%\IntCache.cpp" ^
   "%S%\Terrain1710.cpp" "%S%\MathHelper.cpp" "%ROOT%\src\java\Math.cpp" "%ROOT%\src\java\Random.cpp" "%ROOT%\src\java\StrictMathCompat.cpp" "%ROOT%\src\java\fdlibm\*.c"
