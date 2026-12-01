# TRASPASO — Optimizar PS2 (siguiente chat, 30-11-2026 noche)

## Lo que acabamos de dejar (sesión 30-11)

### Build en el USB — lista para probar
- **`D:\MCBETA\OptiCraft.elf`** = 7,726,584 B (30-11 19:55) — build `cb1d8d3a` de agy.
- **`D:\MCBETA\data\`** sincronizada con los assets 1.5.2 (1,341 ficheros 1.5.2 + 139 ChocoCraft + creative_inv/ + wither.png).
- **Mundos, mods, options.txt del usuario = intactos.**

### Lo que ya funciona (según informe `145-INFORME-agy-PS2-parejo-xbox.md`)
- **Netlog a archivo**: `mass:/MCBETA/debug.log` ya se escribe (lo que no llegaba por UDP cae ahí).
- **Mods / Packs de texturas**: menús LCE con botones PS2 (Cross/Circle/Square/Triangle/L1/R1/Start/D-Pad).
- **Packs locales**: escanea `MCBETA/texturepacks/` (carpetas, `.pak`, `.zip`).
- **Items / creativo**: 1.5.2 completo (carrotGolden, flowerPot, pumpkinPie, enchantedBook, beacon…). Arreglado bug de 20 TPS que comía L1/R1/Square.
- **Wither**: texturas (`wither.png`, `wither_invul.png`, `witherarmor.png`) + bug REAL de IA en `EntityAITarget::isSuitableTarget` que impedía adquirir objetivos a distinta Y (por eso no volaba).
- **Merge `port152-int` → `port152-ps2`** sin conflictos; PS2 va parejo a Xbox clásica.
- **Admin Mode / ChocoCraft 4.1.5 / Herobrine / Minimap / Waypoints / Chocopedia**: hints PS2.

### Causa raíz del "no llega el log"
El preset `ps2-release` pasaba **`-DMC_LOG_LEVEL=0`**. Con eso todas las macros `MC_LOG_INFO/ERROR/DEBUG` se compilan FUERA (no-op), y `McLog::openSessionFile()` y `ps2NetLogSend()` quedan inertes. `cmake/ps2.cmake:338-344` ahora sube auto el nivel a 1 si está activo `PS2_NETLOG_HOST`. **Memoriza esto para cualquier futura build PS2.**

## Lo pendiente de ESTA sesión (aplazado)
- **Pregenerar TXT de Modrinth** (encargo `143-MODRINTH-PREGENERAR-TXT.md`) — sigue aplazado hasta que el usuario lo pida.
- **Verificación visual del Wither** en PS2 real/PCSX2: no hay `/summon` en 1.5.2; el usuario tiene que construir la T de arena de almas con 3 cráneos y confirmar que vuela. Agy arregló la IA pero no lo validó visualmente.
- **Captura in-game del UDP llegando al PC**: solo se verifica en hardware real, PCSX2 no simula DEV9/SMAP (`smap.irx → -200`, `sendto → errno 118` esperado).

## Lo que quiere el usuario en el siguiente chat: **OPTIMIZAR PS2**

El objetivo es **subir el rendimiento de la build PS2** (fps + estabilidad). Ahora mismo arranca pero tira a la baja. La idea es replicar lo ya hecho en Xbox clásica (rama `xbox-unificada` — optimización + OptiJuegos) pero sobre PS2 (EE + VU + GS).

### Puntos fuertes a mirar al abrir el chat
1. **Herramientas que ya tenemos**:
   - **debug.log en USB**: dime que lo pinche tras una sesión y lo lea. Primera señal: cuánto tarda cada fase (bootstrap, carga mundo, primer frame).
   - **`src/ps2/diagnostics/Ps2OptimizationValidation.cpp`** — ya existe.
   - **`src/ps2/system/Ps2ExtendedProfiler.cpp`** y **`Ps2WorkProfiler.cpp`** — hay profilers propios.
   - **VU0 / VU1 / Scratchpad**: directorios `wt-152-ps2/src/ps2/vu0/`, `vu1/` y `system/Ps2Scratchpad.h`.
2. **Ganancias conocidas de Xbox que NO aplicamos aún en PS2**:
   - Culling por frustum (en Xbox hecho en software; ver `xbox-plan-optimizacion.md` memoria).
   - DMA batching, lista persistente de meshes (`Ps2PersistentMesh.cpp` ya existe pero revisar).
   - Greedy meshing del terreno (`Ps2GreedyMesh.cpp`).
   - No decorar diferido (memoria `xbox-no-deferred-populate.md`) — en PS2 podría dar tirones peores.
   - `/fp:fast` NUNCA (memoria).
3. **Específico PS2**:
   - **64 MB totales**: cualquier regresión de memoria MATA (texturas desaparecen, cuadrados). Pedir siempre a agy que mida `KB libres` en cada cambio.
   - **Cola GS (`Ps2GsQueue.cpp`)**: cuánto llena → riesgo de stall EE.
   - **IOP**: una SIF RPC bloqueante cuelga el frame (lo vimos con ps2ip_getconfig durante DHCP → tirones de input).
   - **x87 en PS2**: no aplica (la MIPS EE no tiene x87); PS2 usa VU0 vector units.

### Qué hacer al empezar
1. **Cargar skill `opticraft` primero** (siempre).
2. Pedir al usuario que arranque la build que lleva en el USB, juegue un rato, saque el USB → leer `D:\MCBETA\debug.log`.
3. Crear encargo para agy en `wt-152-ps2` con fases: medir → identificar hot path → arreglar → remedir.
4. Trabajar en rama `port152-ps2`; worktree `wt-152-ps2`.
5. Candado `buzon-xbox/BUILD.lock` activo mientras agy compila.

### No perder de vista
- **Antes de tocar nada mide**. Sin un baseline en `debug.log` + fps del contador on-screen, no sabremos si mejora.
- **No hacer cambios de render y de física a la vez.** Uno por commit.
- **Nunca `/fp:fast`**.
- **Firewall no tocar.**

## Estado de ramas (`port152-ps2`)
```
cb1d8d3a PS2: fix missed L1/R1/Square presses in Creative inventory by edge-detecting pad.held at 20 TPS
1f03b840 PS2: show (Square) instead of (X) in Legacy Mods search box placeholder
18fd540c PS2: include Minecraft.h in non-Xbox GuiTexturePackDownload stub
f04328da Fix EntityAITarget::isSuitableTarget rejecting targets at different Y (fixes Wither)
7081d6c5 PS2: align Creative inventory L1/R1 tab icons with Xbox control icon layout
43f80721 PS2: enable Mods & Textures hints + texturepacks folder/pak/zip scanning
f8ac4606 Merge port152-int into port152-ps2 to bring PS2 to parity with Xbox Classic
05136e7a PS2: mirror network/netlog diagnostics to debug.log with flushes and auto-enable MC_LOG_LEVEL=1
fe6398d6 Revert "Console crafting: add LCE Wii U-style interactive Fireworks configurator panel"
0bcb1a41 Weather: further optimize Xbox thunderstorms
...
```
Todo commiteado por agy.

## Rutas clave
- Worktree PS2: `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-ps2\`
- ELF: `wt-152-ps2\bin\ps2\usb\MCBETA\OptiCraft.elf`
- Zip público: `buzon-xbox\OptiCraft-PS2-parejo-xbox-30-11.zip` (15.5 MiB).
- Capturas sesión: `buzon-xbox\145-capturas\` (12 PNG).
- USB: `D:\MCBETA\` (listo para pinchar en PS2).
- PCSX2: `C:\RetroXeo\emulators\pcsx2\pcsx2-qt.exe -elf <ruta>`.

## Modrinth (aplazado)
Encargo `143-MODRINTH-PREGENERAR-TXT.md`. Pendiente hasta que el usuario lo pida. No empezar solo.
