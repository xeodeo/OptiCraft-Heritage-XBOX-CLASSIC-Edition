---
name: ps2-sdk-sony-303
description: "SDK oficial (filtrado) de PS2 de Sony, julio 2005 v3.0.3 — dónde está el ISO, la URL, y por qué no compila OptiCraft tal cual"
metadata:
  node_type: memory
  type: reference
  originSessionId: 1d3ec115-2213-498b-a727-6600f49f755b
  modified: 2026-12-01T18:01:36.346Z
---

ISO local: `C:\Users\xeodeo\Downloads\PlayStation 2 July 2005 SDK (version 3.0.3).iso` (981 MB).
Origen: https://archive.org/download/PlayStation2July2005SDKversion3.0.3

Dentro: `Installers\RTLibs&ToolchainSetup.exe` (toolchain + librerías), `SoftwareToolsSetup.exe`,
`ExtraLibsSetup.exe`, `Docs&TrainingSetup.exe`. El de toolchain ya está sacado del ISO en
`Minecraft en xboox clasico\ps2-sony-sdk-303\iso\Installers\` (instalador propio; 7z solo ve un
stub de 2001 + un bloque de 260 MB; no instalar, igual que la regla del XDK [[xdk-sin-instalar]]).

Por qué no es "solo probar": el toolchain de Sony de esa época es ee-gcc 2.96 (C++98 a medias) y
usa libgraph/libsd/inet de Sony. OptiCraft es C++17 sobre ps2sdk libre (GCC 15.2, gsKit, audsrv,
lwIP). Cambiar de SDK = reescribir la capa PS2 entera y bajar el C++ del juego. Útil como
referencia (docs de VU/VIF/GS, ejemplos de microcódigo VU1), no como compilador.
El toolchain actual (psdevwindows) también tiene `dvp` (ensamblador de VU).
