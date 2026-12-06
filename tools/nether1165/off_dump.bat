@echo off
rem Builds off_dump.exe (see off_dump.cpp): the 1.5.2 Nether terrain of a world
rem without NewFeatures, from the real ChunkProviderHell.cpp.
rem   off_dump.bat <outdir> [dir with an older ChunkProviderHell.cpp/.h]
rem To compare with an older commit:
rem   git show 9a928986:src/net/minecraft/src/ChunkProviderHell.cpp > old\ChunkProviderHell.cpp
rem   git show 9a928986:src/net/minecraft/src/ChunkProviderHell.h   > old\ChunkProviderHell.h
rem   off_dump.bat out_old old  ^&  off_dump.bat out_new
rem   then run both exes with the same arguments and compare the hashes.
setlocal
set "HERE=%~dp0"
set "ROOT=%HERE%..\.."
set "SRC=%ROOT%\src\net\minecraft\src"
set "OUT=%~1"
if "%OUT%"=="" set "OUT=%HERE%out_off"
set "CPH=%~2"
if "%CPH%"=="" set "CPH=%SRC%"
if not exist "%OUT%" mkdir "%OUT%"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cl /nologo /O2 /fp:precise /EHsc /std:c++17 /W0 /DPLATFORM_PC=1 /D_CRT_SECURE_NO_WARNINGS /D_ALLOW_KEYWORD_MACROS ^
   /I "%CPH%" /I "%ROOT%\src" /I "%SRC%" ^
   /Fo"%OUT%\\" /Fe"%OUT%\off_dump.exe" ^
   "%HERE%off_dump.cpp" "%CPH%\ChunkProviderHell.cpp" ^
   "%SRC%\MapGenBase.cpp" "%SRC%\MapGenCavesHell.cpp" "%SRC%\NoiseGeneratorOctaves.cpp" ^
   "%SRC%\NoiseGeneratorPerlin.cpp" "%SRC%\MathHelper.cpp" ^
   "%SRC%\Nether1165Noise.cpp" "%SRC%\Nether1165Generator.cpp" "%SRC%\Nether1165Features.cpp" ^
   "%ROOT%\src\java\Random.cpp" "%ROOT%\src\java\StrictMathCompat.cpp" "%ROOT%\src\java\fdlibm\*.c" ^
   /link /FORCE:UNRESOLVED
