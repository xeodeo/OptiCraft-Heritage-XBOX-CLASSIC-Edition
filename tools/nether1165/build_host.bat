@echo off
rem Builds dump_cpp.exe (host twin of the console Nether 1.16.5 generator) with
rem MSVC. Output goes to %1 (default: tools\nether1165\out). Never /fp:fast:
rem the dump must match the jar bit for bit.
rem   build_host.bat [outdir]       x64, SSE2 (the reference build)
rem   build_host.bat outdir x86     32-bit /arch:SSE /fp:strict (doubles on x87), the
rem                                 same flags as the Xbox build (Pentium III, cmake/xbox.cmake)
setlocal
set "HERE=%~dp0"
set "ROOT=%HERE%..\.."
set "OUT=%~1"
if "%OUT%"=="" set "OUT=%HERE%out"
if not exist "%OUT%" mkdir "%OUT%"
set "FPFLAGS=/fp:precise"
set "EXE=dump_cpp.exe"
set "VCVARS=vcvars64.bat"
if /i "%~2"=="x86" set "FPFLAGS=/arch:SSE /fp:strict /D_M_FP_FAST"
if /i "%~2"=="x86" set "EXE=dump_cpp_x86.exe"
if /i "%~2"=="x86" set "VCVARS=vcvars32.bat"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\%VCVARS%" >nul || exit /b 1
cl /nologo /O2 %FPFLAGS% /EHsc /std:c++17 /W3 /DPLATFORM_PC=1 ^
   /I "%ROOT%\src" /I "%ROOT%\src\net\minecraft\src" ^
   /Fo"%OUT%\\" /Fe"%OUT%\%EXE%" ^
   "%HERE%dump_cpp.cpp" ^
   "%ROOT%\src\net\minecraft\src\Nether1165Noise.cpp" ^
   "%ROOT%\src\net\minecraft\src\Nether1165Generator.cpp" ^
   "%ROOT%\src\net\minecraft\src\Nether1165Features.cpp" ^
   "%ROOT%\src\java\Random.cpp" ^
   "%ROOT%\src\java\StrictMathCompat.cpp" ^
   "%ROOT%\src\java\fdlibm\*.c"
