# 141 — Pendientes al 30-11-2026 (traspaso de emergencia por cuota)

Captura completa de todo lo que queda por hacer tras las sesiones 27-30 nov.
Si continuas desde otra IA/sesion, empieza por aqui y por la skill `opticraft`.

## 1. BUGS pendientes (por version)

### 1.5.2 Xbox (consola real)

- **Crafteo de consola Legacy cortado**: el panel grande tiene un bug visual —
  las ultimas celdas de la columna seleccionada **no tienen fondo gris**. Foto
  del usuario del 28-11 (buzon-xbox/archivo/-fotos/crafteo-cortado-152.*).
  Reverti el designer de agy (`fe6398d6`); el bug visual preexistente SIGUE.
  Mirar `XboxCraftingScreen::drawScreen` loop de `drawSunken` cuando
  `slots == 2` vs `tierCount == 3`. Estado JSON: `lce-menu-cohetes.json`.
  **NO resuelto todavia.**
- **Cohetes LCE Wii U panel lateral**: encargo 138 abierto. Rediseñar
  `LegacyFireworksScreen` mirando `lce-wiiu-reborn/source/game/ui/UIScene_CraftingMenu.cpp`.
  Varias horas de trabajo. Claude lo hace, no agy (pedido explicito).
- **B en Crear mundo**: funciona pero al volver abre el teclado virtual del
  mundo. Causa probable: `displayGuiScreen(m_parent)` pone el foco en
  `textInput` del parent y abre teclado automatico. Estado:
  `crear-mundo-b-sale.json`. **No corregir aun** (pedido 28-11).
- **Log UDP 9999 no llega**: agy 135 dejo heartbeat en Minecraft::runTick.
  Causa real: firewall Windows bloquea UDP 9999 inbound. **Pedir permiso al
  usuario antes de crear regla.** Comando listo en `log-udp-no-llega.json`.

### 1.2.5 Xbox

- **Enderman opcion A**: fix de chunk loader cuando aggro (sin commit, wt-opti30
  `EntityEnderman::onLivingUpdate` + `teleportTo`). Si funciona, portar a 1.5.2.
  Estado: `enderman-no-emputa.json`.
- **Huevo de dragon creativo**: fix sin commit en `wt-opti30/ContainerCreative.cpp`.
  Por probar en consola.

### PS2 (probado 30-11 por usuario en consola real)

- **Iconos de botones texto en vez de iconos** en menu inicial **y menu de
  skins**: muestra "dpad" y "cross" como texto en vez de los iconos reales
  del mando PS2. Mirar `Ps2ButtonIcon` / `LegacyButtonPrompt` para PS2.
  Estado: `ps2-visual-iconos-mods.json`.
- **Opciones aun dice "Mods" / "No mods y texturas"**: cosas que estan en Xbox
  clasico pero no portadas a PS2. Revisar los screens Legacy especificos de
  Xbox que faltan en PS2. Mismo JSON.
- **Crafteo cortado igual que en Xbox** (mismo bug visual `XboxCraftingScreen`).
  Un fix sirve para los dos. Estado: compartido con el de 1.5.2 Xbox.
- **Generacion de mundo**: usa `PS2_FAST_WORLDGEN=1` (default), que reduce
  arboles a 2/chunk, skip ravines, water/lava springs reducidas. Es menos
  vanilla que la de Xbox pero mas rapida. **Usuario 30-11: dejarlo asi como
  erluza, pero anotado**. Si se quiere mas vanilla, cambiar
  `PS2_POPULATE_TREES_PER_CHUNK_MAX` a 4-5 y `PS2_FAST_WORLDGEN=0` (sacrifica
  worldgen FPS). Estado nuevo: `ps2-generacion-vanilla.json`.
- **Lag PS2 — ver por el netlog**: build 30-11 11:25 con
  `PS2_NETLOG_HOST=192.168.0.18` listo en
  `wt-152-ps2/bin/ps2/OptiCraft.elf`. Copiar al USB (D:\MCBETA\OptiCraft.elf)
  cuando el usuario lo conecte. Escuchador UDP ya activo (PID 899).

## 2. HECHO en estas sesiones (confirmado por usuario BIEN)

### 1.5.2 Xbox

- B crear mundo vuelve al parent (28-11 BIEN + bug secundario teclado).
- Water / Jesus separados en Admin (28-11 BIEN).
- Vagoneta /give 422 (28-11 BIEN).
- Vagoneta cambio de mob con huevo de generar (28-11 BIEN).
- Muneco animado toggle (27-11 BIEN).
- Libro con pluma firmar abre teclado (28-11 BIEN).
- Enderman gaze eye-height + persistencia (28-11 BIEN).
- Bloque de comandos 1.5.2 (28-11 BIEN).
- Skins Halo SKIN_BOX (Doctor Halsey, Kat, Drone) (28-11 BIEN).
- Scoreboard + mensajes de muerte + flechas en llamas (del commit 412dce9).
- Autocomplete chat v3 con UP/DOWN navegacion popup (30-11 subido en
  `bodh435rz`, por re-probar — el fix del `getNthWordFromCursor` con espacio
  previo).
- Lluvia optimizada tormenta (30-11 subido).
- Revert cohetes designer (30-11, vuelta a presets normales).
- Logo alternado main menu (30-11 subido, `title.png` ↔ `title-edition.png`
  cada 4 s).

### 1.2.5 Xbox

- Water / Jesus (28-11 BIEN).
- B crear mundo (28-11 BIEN).
- Enderman gaze eye-height + persistencia (portado agy 136).
- Lluvia optimizada (agy 136).
- Skins Halo (agy 136).
- Huevo de dragon en creativo (30-11, por probar).
- Enderman opcion A chunk loader aggro (30-11, por probar).

### PS2

- Lluvia optimizada (agy 136).
- Logo alternado con PS2 Edition PNG en pak (pendiente regenerar pak PS2).
- **Netlog UDP por red** (30-11, nuevo): `src/ps2/system/Ps2NetLog.cpp` + hook
  en `platform/Log.cpp` + `main_ps2.cpp` + `cmake/ps2.cmake` con
  `PS2_NETLOG_HOST`. Build ELF nuevo en
  `wt-152-ps2/bin/ps2/OptiCraft.elf` (7051512 bytes, 11:25).

## 3. Encargos abiertos

- **138** — Cohetes LCE Wii U: rediseñar panel lateral mirando
  `lce-wiiu-reborn`. Claude, varias horas. Spec en
  `buzon-xbox/138-ENCARGO-cohetes-lce-wiiu.md`.
- **140** — PS2 "super WOW": portado netlog HECHO (punto 1). Pendientes 2-8
  (features Xbox a PS2, zip public via `compilar-y-subir.ps1 -Platform PS2`,
  etc.). En `buzon-xbox/140-PS2-SUPER-WOW.md`.

## 4. Infraestructura hecha

- **Skill `opticraft`** suprema cargada al inicio, con secciones 1-15 (repos,
  ramas, worktrees, buzon, consolas, scripts, mods, modismos, estado,
  5.1-5.6 nuevas con mapa assets.pak + flujo logos + PS2 build + zip).
  Copia en `buzon-xbox/SKILL-OPTICRAFT.md`.
- **Skill `agy`** con nueva seccion 2bis (ESC antes de cambiar de trabajo).
- **buzon-xbox/139-FLUJO-ASSETS-PAK-Y-LOGOS.md** — guia completa.
- **buzon-xbox/140-PS2-SUPER-WOW.md** — ideas PS2.
- **buzon-xbox/137-NOTAS-ENDERMAN.md** — historico del Enderman.
- **buzon-xbox/138-ENCARGO-cohetes-lce-wiiu.md** — spec cohetes.
- **buzon-xbox/141-PENDIENTES-30-11-FINAL.md** — este doc.
- **Buzon limpio**: de 282 entradas a 87 activos + 196 archivados en
  `buzon-xbox/archivo/`.
- **HTML estado** `ESTADO-OPTICRAFT.html` regenerable con `estado/generar.py`.
- **Memorias auto-memory**:
  - `skill-opticraft.md` — carga al inicio.
  - `comentarios-why-en-codigo.md` — regla de comentar WHY.
  - `mal-bien-modismo.md` — "mal bien" = confirmado.
- **Builds subidas 30-11**:
  - 1.5.2: `bodh435rz` (autocomplete v3 + logo edition + revert cohetes +
    lluvia tormenta).
  - 1.2.5: `blx13iukm` (huevo dragon + enderman opcion A).
  - PS2 USB: `D:\MCBETA\OptiCraft.elf` (sin netlog). ELF con netlog en
    `wt-152-ps2/bin/ps2/OptiCraft.elf` esperando USB.
  - PS2 zip publico: `buzon-xbox/OptiCraft-PS2-30-11-2026.zip` (51.3 MB,
    1159 ficheros + ELF).

## 5. Cambios de codigo SIN COMMIT (al 30-11 fin del dia)

Si hay que recuperar la sesion, estos son los ficheros tocados sin commit:

### wt-build-152 (1.5.2 Xbox, rama `port152-int`)

- `src/net/minecraft/src/GuiChat.cpp` + `GuiChat.h` — autocomplete v3.
- `src/net/minecraft/src/legacy/LegacyUiPolicy.cpp` + `.h`,
  `src/net/minecraft/src/legacy/LegacyUiAssets.cpp` — logo alternado.
- `src/net/minecraft/src/legacy/XboxCraftingScreen.cpp` — mi auto-select +
  hint "Panel Cohetes" (descartado antes de revert, limpio ahora).
- `src/net/minecraft/src/EntityEnderman.cpp` — umbral `<8` y `teleportDelay
  >= 15`.
- `src/net/minecraft/src/EntityRenderer.cpp` — tweak lluvia tormenta
  (cap 8 particles / range 6 cuando thunder > 0.1).
- `src/net/minecraft/src/GuiWorldGameOptions.cpp` + `.h` — B crear mundo.
- `src/net/minecraft/src/EnumOptions.cpp` + `.h`,
  `src/net/minecraft/src/GameSettings.cpp` + `.h`,
  `src/net/minecraft/src/GameSettingsPersistence.cpp`,
  `src/net/minecraft/src/legacy/LegacyAdvancedVideoOptions.cpp`,
  `src/net/minecraft/src/legacy/LegacyVideoOptions.cpp` + `.h`,
  `src/net/minecraft/src/GuiOtherSettingsOF.cpp`,
  `src/net/minecraft/src/StringTranslate.cpp`,
  `src/net/minecraft/src/GuiIngame.cpp` — muneco animado toggle.
- `src/net/minecraft/src/Item.cpp` + `.h`,
  `src/net/minecraft/src/EntityMinecartMobSpawner.cpp` + `.h` — vagoneta
  422 + cambio mob huevo.
- Commits recientes (SI commiteados): `fe6398d6` (revert cohetes), `0bcb1a41`
  (lluvia extra), + los 8 cherry-picks de agy 135 + `3bf804d6` (reverted).

### wt-opti30 (1.2.5 Xbox, rama `opti30-erluza`)

- `src/net/minecraft/src/EntityEnderman.cpp` — opcion A chunk loader + port
  Xbox fix.
- `src/net/minecraft/src/ContainerCreative.cpp` — huevo dragon creativo.
- `src/net/minecraft/src/GuiWorldGameOptions.cpp` + `.h` — B crear mundo.
- + varios cambios de encargos 135/136 (ya commiteados por agy).

### wt-152-ps2 (PS2 1.5.2, rama `port152-ps2`)

- `src/ps2/system/Ps2NetLog.cpp` (NUEVO).
- `src/platform/Log.cpp` — hook `ps2NetLogSend`.
- `src/ps2/main_ps2.cpp` — `ps2NetLogInit()` llamada.
- `cmake/ps2.cmake` — `PS2_NETLOG_HOST` CACHE + target_compile_definitions.
- Junction `psdevwindows/` creada (no es cambio, es setup).

## 6. Que haria si tuviera mas tiempo

Orden propuesto:

1. Commit todo lo sin commit en `port152-int` (1.5.2) con mensajes
   descriptivos. Idem `opti30-erluza`. Idem `port152-ps2`.
2. Probar el netlog PS2 real en consola con el escuchador activo.
3. Diagnosticar lag PS2 por el netlog.
4. Arreglar bug visual del crafteo cortado (1.5.2 + PS2).
5. Arreglar iconos de botones PS2 en menus.
6. Portar "Mods" y gestor packs a PS2.
7. Fix teclado al volver con B en Crear mundo (si el usuario da luz verde).
8. Encargo 138 cohetes LCE Wii U REAL (varias horas).
9. Firewall UDP 9999 (pedir permiso).

## 7. Como retomar

1. Cargar skill `opticraft` (al inicio de cualquier sesion Minecraft).
2. Leer este fichero (`141-PENDIENTES-30-11-FINAL.md`).
3. Leer `buzon-xbox/139-FLUJO-ASSETS-PAK-Y-LOGOS.md` antes de tocar assets.
4. Revisar `buzon-xbox/ESTADO-OPTICRAFT.html` para el estado visual.
5. Si vas a continuar un encargo, ir a `buzon-xbox/13N-ENCARGO-*.md`.
6. Sincronizar contexto al final con `sh contexto-respaldo/actualizar-contexto.sh`.
