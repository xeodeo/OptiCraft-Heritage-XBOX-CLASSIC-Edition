@echo off
rem Builds dump_cpp.exe (host twin of the console Nether 1.16.5 generator) with
rem MSVC x64. Output goes to %1 (default: tools\nether1165\out). /fp:precise,
rem never /fp:fast: the dump must match the jar bit for bit.
setlocal
set "HERE=%~dp0"
set "ROOT=%HERE%..\.."
set "OUT=%~1"
if "%OUT%"=="" set "OUT=%HERE%out"
if not exist "%OUT%" mkdir "%OUT%"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cl /nologo /O2 /fp:precise /EHsc /std:c++17 /W3 /DPLATFORM_PC=1 ^
   /I "%ROOT%\src" /I "%ROOT%\src\net\minecraft\src" ^
   /Fo"%OUT%\\" /Fe"%OUT%\dump_cpp.exe" ^
   "%HERE%dump_cpp.cpp" ^
   "%ROOT%\src\net\minecraft\src\Nether1165Noise.cpp" ^
   "%ROOT%\src\net\minecraft\src\Nether1165Generator.cpp" ^
   "%ROOT%\src\java\Random.cpp" ^
   "%ROOT%\src\java\StrictMathCompat.cpp" ^
   "%ROOT%\src\java\fdlibm\*.c"
