# 140 — PS2 "version super WOW" (ideas + netlog por red)

Usuario 30-11: "la idea es crear una version super wow" en PS2. Dice ademas
que en PS2 se puede hacer log por red igual que la Xbox ("dicen que es
increible"), lo quiere probar; menciona que en PS2 ya se generan arboles en la
build de erluza.

## Que hay ya

- Build PS2 funciona (`wt-152-ps2`, preset `ps2-release`). ELF sale en
  `bin/ps2/usb/MCBETA/OptiCraft.elf`. Assets en `data/` sueltos (el runtime
  los lee desde el pendrive al arrancar).
- Audio, VU1 terreno, split-screen, y la optimizacion de lluvia extra (radio
  5, 16 splashes, nubes planas, splashes 3x duracion) ya portado desde Xbox
  en encargos 135/136 (`22bdab60`, `0bcb1a41`).
- Datos del juego vienen de `OptiCraftHeritageEdition/data/` (compartido con
  PC/Xbox; junction `psdevwindows/` en el worktree apunta al toolchain).
- Logo alternado main menu (title.png + title-edition.png): el codigo nuevo
  en `LegacyUiAssets.cpp` es cross-platform; para PS2 ya hay logo
  `logo-ps2-edition-cropped.png` listo en `buzon-xbox/` para copiar al pak.

## PS2 netlog por red (XboxNetLog -> Ps2NetLog)

En Xbox hay `xbox/system/XboxNetLog.cpp` conectado desde:
- `main_xbox.cpp` -> `xboxNetLogInit()` al arranque.
- `platform/Log.cpp` -> `xboxNetLogSend(line)` para cada MC_LOG_WARN/ERROR/INFO
  cuando `XBOX_NETLOG_HOST` esta definido en compile y `MC_LOG_LEVEL >= 1`.

Para que funcione en PS2:

1. **Crear `ps2/system/Ps2NetLog.cpp` + `.h`**. Mismo API publico:
   ```cpp
   extern "C" void ps2NetLogInit();
   extern "C" void ps2NetLogSend(const char* line);
   ```
   Implementacion sockets PS2 SDK (`lwip` ya esta integrado via `JavaNetwork_ps2.cpp`).
   Usar UDP al host `PS2_NETLOG_HOST` puerto 9999 como en Xbox.

2. **`cmake/ps2.cmake`**: anadir `PS2_NETLOG_HOST` CACHE y pasarlo como `-D` al
   compilador (`add_definitions` o `target_compile_definitions`).

3. **`main_ps2.cpp`**: llamar `ps2NetLogInit()` despues de inicializar red.

4. **`platform/Log.cpp`**: anadir rama `#if PS2_PLATFORM` con
   `ps2NetLogSend(line)` espejo del Xbox.

5. **Receptor PC**: el mismo `xbox-spike/escuchar_log.py` escucha UDP 9999
   agnostico, asi que no hay que cambiar nada en el PC. Solo hay que apuntar
   el `PS2_NETLOG_HOST` a la IP del PC al compilar y tener la regla de
   firewall para UDP 9999 abierta.

6. **Script**: extender `compilar-y-subir.ps1` (o hacer uno nuevo
   `compilar-y-subir-ps2.ps1`) para compilar PS2 pasando `-DPS2_NETLOG_HOST=192.168.0.18 -DMC_LOG_LEVEL=1`.

Tiempo estimado: encargo de 1-2 horas.

## Lista "super WOW" (orden de prioridad)

1. **Netlog PS2** (punto de arriba). Sin esto no podemos diagnosticar fallos
   reales en consola.
2. **Arboles**: usuario dice que ya se generan en la build de erluza. Verificar
   en worktree `wt-152-ps2` + validar visualmente en PCSX2.
3. **Llevar a PS2 las features ya probadas en Xbox 1.5.2 (dic-2026)**:
   - Enderman gaze eye-height + persistencia (ya portado agy 136).
   - Lluvia optimizada (ya portada).
   - Chat autocomplete v3.
   - Muneco animado toggle.
   - B crear mundo vuelve al parent.
   - Vagoneta 422 + cambio mob con huevo.
   - Logo alternado.
4. **Modrinth packs cacheados** (como 1.2.5) adaptado al runtime PS2.
5. **Build publica con zip automatico** desde `compilar-y-subir.ps1` con flag
   `-Platform PS2`.
6. **Estabilizar FPS en Nether + tormenta** (combinar optimizaciones agresivas).
7. **Mapas y marcos 1.5.2** (pendiente del Plan 69).
8. **Sonido ambiente PS2** (`PS2_ENABLE_SOUND=ON` ya esta en el preset).

## Flujo para probar en PCSX2 (desde PC)

- `C:\RetroXeo\emulators\pcsx2\` con BIOS instalada (memoria `pcsx2-prueba-ps2.md`).
- Build: ver seccion 5.6 de la skill `opticraft`.
- Cargar: `pcsx2.exe -elf <ruta>\OptiCraft.elf`.
- Pendrive virtual: PCSX2 monta `data/` desde donde apunte el ISO virtual.

## Flujo para probar en PS2 real

- Pendrive FAT32 con `BOOT/BOOT.ELF` + `data/` + `OPL/CFG` segun el loader
  que use el usuario.
- Tarjeta memoria para guardados.
- Para log por red: la PS2 tiene adaptador ethernet (Network Adaptor); si el
  usuario lo tiene conectado al router, el `Ps2NetLog` mandara UDP sin mas.
