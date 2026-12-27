# Cómo restaurar el proyecto después de formatear

Esta rama (`contexto`, en `github.com/xeodeo/OptiCraft-Heritage-XBOX-CLASSIC-Edition`) guarda TODO lo que no es código:
buzón de trabajo, memorias de Claude, guías de agy, scripts del MCP. El código está en las otras ramas del mismo repo.
Se actualiza con `sh actualizar-contexto.sh` (desde `Desktop\Minecraft en xboox clasico\contexto-respaldo\`).

## 0. Descargas que NO están en GitHub (bájalas de archive.org)
- **Fuente de la LCE (Legacy Console Edition)**, referencia de interfaz y recursos:
  https://archive.org/details/minecraft_20260301 → extraer en `Desktop\Minecraft en xboox clasico\minecraft-legacy original\`.
- **XDK de la Xbox (las 24 versiones)**: https://archive.org/download/xbox-sdks → guardar los `.7z` en
  `Desktop\Minecraft en xboox clasico\xbox-sdks\` y extraer la 5849 sin instalar: `7z x XDKSetup5849.exe` a `xdk\5849\`
  (detalle en `memoria-claude\xdk-sin-instalar.md`).

## 1. Carpetas (todo cuelga de `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\`)
```
git clone https://github.com/xeodeo/OptiCraft-Heritage-XBOX-CLASSIC-Edition.git OptiCraftHeritageEdition
cd OptiCraftHeritageEdition
git remote rename origin xbox
git remote add origin https://github.com/OptiJuegos/OptiCraftHeritageEdition.git   # upstream: NUNCA push aquí
git remote add fork https://github.com/xeodeo/OptiCraftHeritageEdition-XBOX-CLASICO.git
git worktree add ../wt-opti30         opti30-erluza        # 1.2.5 buena
git worktree add ../wt-xbox-igualada  xbox-igualada-0612   # 1.5.2 buena
git worktree add ../wt-164            port164              # 1.6.4 buena
git worktree add ../wt-1710           port1710             # 1.7.10 buena
git worktree add ../wt-152-ps2        port152-erluza-0612  # 1.5.2 de PS2
git worktree add ../contexto-respaldo contexto           # esta rama
```
Luego copia `contexto-respaldo\buzon-xbox` a `..\buzon-xbox` y `contexto-respaldo\mcp-diff` a `..\mcp-diff`.

## 2. Memorias de Claude Code
Copia `memoria-claude\*` a
`C:\Users\xeodeo\.claude\projects\C--Users-xeodeo-Desktop-Minecraft-en-xboox-clasico-OptiCraftHeritageEdition\memory\`.
`claude\CLAUDE-global.md` → `C:\Users\xeodeo\.claude\CLAUDE.md`. `claude\skills\*` → `C:\Users\xeodeo\.claude\skills\`.
`claude\COMO-USAR-AGY.md` → Escritorio. `claude\settings.json` → `C:\Users\xeodeo\.claude\settings.json`.
`memoria-otros\<carpeta>` → `C:\Users\xeodeo\.claude\projects\<carpeta>\memory\` (memorias de PS3, RE4 y Classic Xbox
Loader; la carpeta tiene el nombre que Claude Code da a cada proyecto según su ruta, así que los proyectos deben volver a
estar en la MISMA ruta del Escritorio). Skills incluidas: agy, orca-cli, orchestration, orca-computer-use, re4-xbox, ps3,
graphify. Para empezar un chat: «lee buzon-xbox\ESTADO-ACTUAL.md».

## 3. Herramientas
- Visual Studio 2022 Community (C++), CMake de VS, Python 3 (con Pillow), Git, 7-Zip, Java 21.
- **XDK sin instalar**: `7z x XDKSetup5849.exe` en `xdk\5849\` (ver memoria `xdk-sin-instalar.md`; los instaladores
  estaban en `xbox-sdks\`, NO están en GitHub: guárdalos tú en un disco aparte).
- xemu en `C:\RetroXeo\emulators\xemu\xemu.exe` (para autotest/capturas).
- agy (`agy --dangerously-skip-permissions`) y Orca (terminales); ver `claude\COMO-USAR-AGY.md`.
- PS2: `psdevwindows/` (ver `docs/XBOX_PORT.md`, fase 11).

### Dónde está explicado cada cosa
- **XDK (cómo se usa sin instalar, qué versión, cómo se compila con VS2022 contra él):**
  `memoria-claude\xdk-sin-instalar.md` (extraer `XDKSetup5849.exe` con 7z), `docs/XBOX_PORT.md` de cualquier rama de
  código (secciones 2 «What you need», 3 «Building» y 5 «How the toolchain works»: compilador, headers, enlazado,
  `patch_pe_for_imagebld.ps1`, problema SSE2 de la consola real), y `buzon-xbox\00-CONTEXTO.md`.
  El XDK en sí (los .exe/.7z) NO está en GitHub: guárdalo tú.
- **Cómo hablar con los agentes (agy, Orca, escuchador):** `claude\COMO-USAR-AGY.md` (guía larga),
  `claude\skills\agy\SKILL.md` + `escuchador.py` (lanzar agy sin permisos, mandar encargos por fichero, vigilarlo con
  Monitor), `claude\skills\orca-cli\` (terminales), memorias `skill-agy.md`, `agy-sin-permisos.md`,
  `usar-agy-no-subagentes.md`, `una-compilacion-a-la-vez.md` (candado `BUILD.lock`).
- **Log de la consola por red:** `xbox-spike\escuchar_log.py` en el repo de código (UDP 9999 → `netlog.txt`); la IP del PC
  se fija al compilar con `-DXBOX_NETLOG_HOST=...` (memoria `xbox-consola-real-sse2.md`).
- **Lanzador y carpetas de la Xbox:** memorias `xbox-loader-copy.md`, `xbox-builds-prueba-publica.md`, `xbox-720p-xbe.md`.

## 4. MCP (Java descompilado con nombres)
Guía completa: `buzon-xbox\55-GUIA-mcp-descompilar-y-revisar.md`. Resumen:
- `mcp-diff\rehacer.sh` vuelve a crear `src125\` y `src152\` desde los jars originales de Mojang
  (`Downloads\xeolauncher\libraries\com\mojang\minecraft\` o los que baja RetroMCP a `v125\jars`, `v152\jars`).
- Herramientas en `mcp-diff\tools\`: RetroMCP-Java-CLI (mapeos `setup --version 1.2.5|1.5.2`), tiny-remapper 0.10.4,
  vineflower 1.10.1. Java 21.
- `mcp-diff\comparar.sh <worktree> --commit <hash>`: líneas Java vs C++ por clase (marca cascarones < 60 %).
- Arnés Java de la semilla/spawn: `mcp-diff\arnes152\` (ver `buzon-xbox\77-INFORME-semilla-152.md`).
- **OptiFine 1.5.2** (no se sube: código cerrado): `OptiFine_1.5.2_HD_U_D5.zip` del archivo
  `github.com/SynArchive/OptiFine-Archive`; se remapea y descompila igual que el juego a `mcp-diff\srcOF152\`
  (pasos en `buzon-xbox\74-INVESTIGACION-optifine-152.md`; clases tocadas en `mcp-diff\optifine152\clases-tocadas.txt`).

## 5. Lo que NO está en GitHub (guárdalo aparte antes de formatear)
- `minecraft-legacy original\`, `xdk\` y `xbox-sdks\`: se bajan de archive.org (sección 0).
- Datos del juego: `Downloads\data` y `wt-152-codex\build\xbox-release\port152-data` (o regenerarlos con
  `scripts/port152/build_textures_152.py`, que parte de los jars de Mojang).
- `Downloads\ClassicXboxLoader\downloads\OptiCraft_extracted\` (las builds del lanzador; se rehacen compilando).
- Otros proyectos: `Desktop\RE4 port`, `Desktop\port bodokaii 3`, `ps3\`, `lce-ps3-build\`.

## 6. Herramientas guardadas aquí
- `herramientas\xbox-spike\`: scripts de xemu, gdb, autotest, capturas y compilación (los del repo están en `xbox-spike\`).
- `herramientas\xbox-tools\`: extract-xiso (sacar y meter ISOs de Xbox).
- `herramientas\servidor-1.2.5\`: arranque y config del servidor Java 1.2.5 de prueba (el jar y el JRE se bajan aparte).
- `guardados\verify_pak.py`: comprueba un `assets.pak`.

## Datos del juego (data/, no están en git) — 17-12-2026
Rama `respaldo-datos`: 7z con contraseña `123` (nombres cifrados), en trozos de 95 MB. `LEEME.md` dice el destino de
cada uno. Restaurar: `git fetch xbox respaldo-datos && git worktree add ../respaldo-datos xbox/respaldo-datos`, luego
`7z x <nombre>.7z.001 -p123 -o<destino>`. Logos también en `logos/` de esta rama.

## Respaldo privado cifrado — 27-12-2026
Lo hace `buzon-xbox/scripts-claude/respaldo-privado.sh`: paks, datos, iconos, XDK, PS2 y código sin subir, en 7z de 95 MB. Va
en un repositorio PRIVADO aparte (su `LEEME.md` dice dónde se copia cada parte). Es más nuevo que la rama `respaldo-datos`.
Ramas quitadas de GitHub ese día: `buzon-xbox/253-RAMAS-BORRADAS-27-12.md`.
