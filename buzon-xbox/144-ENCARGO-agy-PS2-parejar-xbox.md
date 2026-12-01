# ENCARGO agy — PS2 debe ir parejo a Xbox clásica (30-11-2026)

## Dónde trabajas

**Worktree:** `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-ps2\`
**Rama:** `port152-ps2`
Claude NO va a tocar nada aquí hasta que entregues. Commit por fichero concreto (`git add <ruta>`), nunca `git add -A`.

**NO toques:** `OptiCraftHeritageEdition/`, `wt-opti30/`, `wt-build-152/`, `wt-152-codex/`, `data/` suelto fuera de este worktree, scripts globales, firewall.

## Contexto rápido

El usuario (es_ES) acaba de probar la build nueva en PS2 real y dice:

> "sigue sin enviar logs; faltan mods y texturas; el menú de items se ve mal (peor que antes); el menú del creativo se ve todo corrido y feo; el Wither no tiene texturas ni vuela; actualiza todo PS2 al mismo estado que Xbox clásica."

La build Xbox clásica de referencia es la de `port152-int` (ya con OptiJuegos merged, menú de mods, gestor de packs, Wither bien, etc.).

El preset PS2 que compila el ELF es `ps2-release` en CMake:
```powershell
cd wt-152-ps2
& "C:\Program Files\...\CMake\bin\cmake.exe" --preset ps2-release
& "C:\Program Files\...\CMake\bin\cmake.exe" --build --preset ps2-release
```
Salida: `wt-152-ps2/bin/ps2/usb/MCBETA/OptiCraft.elf`.

**Candado:** antes de compilar, ver `buzon-xbox/BUILD.lock`. Si no existe, crear uno `BUILD.lock` con "agy wt-152-ps2 <hora>".

## FASES del encargo

### FASE 1 — Netlog también a archivo TXT

El usuario dice que el UDP `192.168.0.42 → 192.168.0.18:9999` no llega. Ya tenemos `McLog::openSessionFile(...)` que escribe `debug.log` en el installDir (mass:/MCBETA/debug.log en USB). Verifica en `src/ps2/system/Ps2Bootstrap.cpp` que se llama con el path correcto, y:

1. Asegura que **las líneas importantes de red** (ps2ipInit resultado, IP real, setconfig éxito/fallo, intentos de sendto) se emiten con `MC_LOG_ERROR` o `MC_LOG_INFO` (no Trace), para que fluyan al fichero aunque UDP no llegue.
2. Añade en el arranque de red (`Ps2Network::initialize`) un `MC_LOG_INFO` con la IP resuelta tras `ps2ip_getconfig(sm0)` — para saber si recibió 192.168.0.42 estática o no.
3. Al principio del `main_ps2.cpp` tras montar storage, emite `MC_LOG_INFO("platform","[PS2] debug.log path=%s", path)` con la ruta real del fichero, para que el usuario vea en consola (TV) dónde lo buscará.
4. Si el `MC_LOG_SYNC_WRITES` y `MC_LOG_COMMIT_EVERY` no están forzando el fsync en red: déjalos como están, pero añade un `McLog::flush()` justo tras cada intento de red (ps2ipInit, ps2ip_setconfig, ps2NetLogInit), para no perder esas líneas si el stack cuelga después.

**Aceptación:** tras arrancar la build nueva en PS2 real, el USB al volver al PC tiene `MCBETA/debug.log` con las líneas de red y sabemos qué IP recibió. Esto es lo primero que debe ir al commit.

### FASE 2 — Opciones de Mods / gestor de packs de texturas en PS2

Xbox ya tiene el menú (`src/mods/GuiCompiledMods.cpp`) con hint row de botones; PS2 lo hereda pero oculto por `#if PLATFORM_XBOX` en línea 746. Buscar **TODOS** los guards `#if PLATFORM_XBOX` y `#if !PLATFORM_PS2` en estas zonas y abrirlos a PS2 cambiándolos a `#if PLATFORM_XBOX || PLATFORM_PS2`, o duplicando el bloque con nombres de botones PS2:
- Xbox A → PS2 Cross
- Xbox B → PS2 Circle
- Xbox X → PS2 Square
- Xbox Y → PS2 Triangle
- Xbox White → PS2 L1
- Xbox Black → PS2 R1
- Xbox LT → PS2 L2
- Xbox RT → PS2 R2
- Xbox D-Pad → PS2 D-Pad (igual)

Ficheros candidatos (`grep -rln PLATFORM_XBOX src/mods/` y `src/net/minecraft/src/legacy/`):
- `src/mods/GuiCompiledMods.cpp` (línea 746 — hint row)
- `src/mods/GuiLoadModsList.cpp`
- `src/mods/GuiLoadModsMenu.cpp`
- `src/mods/GuiConfirmModInstall.cpp`
- `src/mods/toomanyitems/TooManyItems.cpp`
- `src/mods/xray/XRayMod.cpp`
- `src/mods/reiminimap/*`
- `src/mods/herobrine/GuiHerobrineMenu.cpp`
- `src/mods/chococraft/GuiChocoboMenu.cpp`

Comprueba también el gestor de packs de texturas (busca `GuiTexturePacks` o similar; `grep -rln "TexturePack\|texturepack" src/`).

**Aceptación:** en la build PS2 el menú Opciones > Mods abre el gestor con botones Cross/Square/Triangle correctos, y Opciones > Packs de texturas funciona. Capturas desde pcsx2 del menú abierto.

### FASE 3 — Items corridos / creativo corrido

El usuario dice que el menú de items y el creativo se ven "corridos y feos", peor que antes. Posibles causas:
- `items.png` 1.5.2 stitched (41393 bytes) con UVs que PS2 no está respetando (el runtime podría estar leyendo tamaños hardcoded 16x16 que no se ajustan a la rejilla stitched).
- Mismatch entre `terrain.png` y `items.png` esperado y el que PS2 recibe por `assets.pak` vs `data/` suelto.
- `GuiContainerCreative.cpp` línea 1021 (`#if PLATFORM_PS2`) y 1024 (`#elif PLATFORM_XBOX`) con layout distinto en PS2.

Pasos:
1. Confirma que el `items.png` en `wt-152-ps2/data/assets/gui/items.png` es el de 1.5.2 (41393 bytes, mismo que el de `wt-152-codex/build/xbox-release/port152-data/assets/gui/items.png`).
2. Mira si el runtime PS2 está leyendo el pak o la carpeta: `grep -rn "items.png" src/ps2/ src/platform/` para ver el loader.
3. En `GuiContainerCreative.cpp`, compara el bloque `PLATFORM_PS2` con el `PLATFORM_XBOX`. Si el layout Xbox es el correcto, mueve el PS2 al mismo y guarda un diff.
4. En xemu/pcsx2, pcsx2 ya está lanzado con la última build (`C:\RetroXeo\emulators\pcsx2\pcsx2-qt.exe -elf <ELF>`). Haz una captura al menú de inventario y al creativo para evidencia.

**Aceptación:** menú inventario y creativo en PS2 se ven como en Xbox clásica (sin texto cortado, iconos no solapados, carrotGolden/flowerPot/pumpkinPie/enchantedBook visibles en sus slots).

### FASE 4 — Wither sin textura ni vuelo

El usuario vio el Wither sin textura y sin volar. Probable:
- `wither.png` falta en `data/assets/mob/` o no se está cargando.
- `EntityWither.cpp` tiene IA de vuelo tras `#if PLATFORM_XBOX` o similar.

Pasos:
1. `ls wt-152-ps2/data/assets/mob/wither*.png` — si falta, copia de `wt-152-codex/build/xbox-release/port152-data/assets/mob/wither.png` (o del `.pak`).
2. `grep -rn "Wither\|wither" src/net/minecraft/src/EntityWither* src/net/minecraft/src/Wither*` y mira si hay guards de plataforma en el AI de vuelo.
3. `grep -rn "RenderWither" src/net/minecraft/src/` — confirma que `RenderWither.cpp` no tiene `#if PLATFORM_XBOX` alrededor del uso de la textura.

**Aceptación:** el Wither invocado en creativo en PS2 tiene su textura y la IA mueve al mob volando. Captura.

### FASE 5 — Compilar y zippar

1. Candado `BUILD.lock` con "agy wt-152-ps2 <hora>".
2. `cmake --preset ps2-release` + `cmake --build --preset ps2-release`.
3. Si rompe la compilación, arregla y repite. No skip hooks, no --no-verify.
4. Al verde: zip la salida:
   ```powershell
   Compress-Archive -Path "wt-152-ps2\bin\ps2\usb\MCBETA\OptiCraft.elf","wt-152-ps2\bin\ps2\usb\MCBETA\data" `
       -DestinationPath "buzon-xbox\OptiCraft-PS2-parejo-xbox-30-11.zip" -Force
   ```
5. Quita el `BUILD.lock`.

## Informe de fin

Escribe `buzon-xbox/145-INFORME-agy-PS2-parejo-xbox.md` con:
- Qué guards tocaste (lista `archivo:linea`).
- Qué commits hiciste (`git log --oneline port152-ps2 ^HEAD~20`).
- Capturas (en `buzon-xbox/145-capturas/`).
- Qué quedó pendiente o dudoso.
- Tamaño del ELF nuevo y del zip.

## Señal de fin (literal, cópiala exacta en tu último mensaje al terminal):

```
FASE 5 LISTA <sha-corto>
```

Donde `<sha-corto>` es el `git rev-parse --short HEAD` de `port152-ps2` tras tu último commit.

## Trampas conocidas
- Nunca `/fp:fast`. Puede cambiar el terreno de una semilla.
- `psdevwindows/` es un junction; si no existe en wt-152-ps2 créalo:
  `cmd.exe /c "mklink /J ""wt-152-ps2\psdevwindows"" ""OptiCraftHeritageEdition\psdevwindows"""`
- `data/` también es junction a `OptiCraftHeritageEdition\data`; escribe texturas en el data del wt que toca (`wt-152-ps2/data/` o `wt-152-codex/build/xbox-release/port152-data/`).
- PS2 Battlefield SÍ conecta con config del Network Adapter Startup Disc; nosotros usamos lwIP propio. IP estática 192.168.0.42/24 gw .0.1. Si el usuario cambia a otra red, hay que recompilar.
- La prueba en PS2 real se hace llevando el USB `D:\MCBETA\` (ya está preparado con la build anterior; tu build nueva se queda en el zip, el usuario la copia cuando toque).
