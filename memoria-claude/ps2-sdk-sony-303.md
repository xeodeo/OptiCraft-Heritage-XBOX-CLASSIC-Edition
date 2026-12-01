---
name: ps2-sdk-sony-303
description: "SDK oficial (filtrado) de PS2 de Sony, julio 2005 v3.0.3 — ISO, URL, dónde está sacado sin instalar, qué trae y por qué no compila OptiCraft"
metadata:
  node_type: memory
  type: reference
  originSessionId: 1d3ec115-2213-498b-a727-6600f49f755b
  modified: 2026-12-01T18:08:11.192Z
---

ISO: `C:\Users\xeodeo\Downloads\PlayStation 2 July 2005 SDK (version 3.0.3).iso` (y descomprimido en
la carpeta del mismo nombre en Downloads). Origen: https://archive.org/download/PlayStation2July2005SDKversion3.0.3

**Sacado sin instalar (01-12-2026)** en `Minecraft en xboox clasico\ps2-sony-sdk-303\sce\` (1,6 GB):
los 4 instaladores son Wise de 2005 (7z no los abre). Extractores propios en
`ps2-sony-sdk-303\herramientas\`: `unwise.py` (saca cada bloque deflate+CRC32 sin ejecutar nada) y
`wise_names.py` (nombres reales buscando el CRC en el guion Wise, el miembro con más `%MAINDIR%`).
Mismo espíritu que [[xdk-sin-instalar]].

Qué trae: `ee/` y `iop/` (libs, include, samples con microcódigo VU0/VU1 .vsm/.vcl, `ee-dvp-as`),
`Docs&Training/HardwareManuals/` (VU_Users_Manual.pdf, GS_Users_Manual.pdf), charlas DevCon de VU1/VIF.

Compilador: GCC 3.2 (`3.2-ee-030926`, tag ee-040921) y binarios ELF de **Linux x86** (estación de
desarrollo de Sony); en Windows solo con WSL. C++ de 2003, librerías de Sony (libgraph/libsd/inet).
OptiCraft es C++17 sobre ps2sdk libre (GCC 15.2, gsKit, audsrv, lwIP): pasarse = reescribir la capa
PS2. Sirve como referencia de VU/VIF/GS, no como compilador.
