# Encargo agy — 4 bobaditas PS2 consola real (30-11-2026 noche)

**Reparto**: Claude se encarga del **bug 5 (cuelgue del render, el gordo)**. Agy hace 1, 2, 3, 4 en paralelo. Si acabas antes y Claude sigue con el 5, echa mano del canary/VU1 solo si Claude lo pide por mensaje.
**Worktree**: `wt-152-ps2/` (rama `port152-ps2`).
**Build**: preset `ps2-release` con `-DPS2_NETLOG_HOST=192.168.0.18 -DPS2_ENABLE_NETWORK=ON`.
**ELF destino**: `D:\MCBETA\OptiCraft.elf` (USB listo para pinchar en PS2 real).
**Contexto completo**: `buzon-xbox/147-BUGS-PS2-consola-real-30-11.md`.
**Traspaso general**: `buzon-xbox/146-TRASPASO-OPTIMIZAR-PS2.md`.
**Netlog**: UDP 192.168.0.18:9999 llega bien desde PS2 real. Fallback `mass:MCBETA/debug.log` pierde ~50 líneas finales al colgarse duro (`commit=16`). Fuente única fiable = netlog UDP.

Los logs de la sesión 30-11 están en `xbox-spike/netlog.txt` y en `D:\MCBETA\debug.log` (recortado).

---

## Bug 5 — EL GORDO: cuelgue del render al entrar a CUALQUIER mundo (LO HACE CLAUDE, aquí por contexto)

### Síntomas

Reproducido en **dos escenarios distintos** en PS2 real:

- **Multijugador** contra Paper 1.12.2 (puerto 25566, ProtocolTranslator340): handshake completo, `join game eid=35 mode=0 dim=0`, `server teleport flags=0 from 0,0,0 to 606.5,57,616.4`, y muere. Nada más llega por UDP ni al USB.
- **Singleplayer** Tutorial World (`mass:MCBETA/data/assets/legacy/tutorial`, saveVersion 19133): warmup `48/75 sections in 2500ms`, `direct VU1 terrain: ready`, `first opaque submit: 14 sections, VU1 submitted 11584 vertices`, muere.

### Último punto conocido en ambos casos

`first opaque submit` = log INFO en `src/ps2/render/Ps2TerrainRenderer.cpp:123-125` (función `ps2_terrain_end` con `pass == PS2_TERRAIN_PASS_OPAQUE`, dentro del bloque `if (!s_submitReported)`).

Lo que viene en el código justo después (`Ps2TerrainRenderer.cpp:127-143`):
1. `s_queuedTerrainCount = 0;`
2. canary **solo si `pass == TRANSLUCENT`** (no se ejecuta aquí, es el pass opaco).
3. `ps2_render_release_path1();` (segundo call, no-op si ya liberado — ver `Ps2Vu1Path1.cpp:233`).
4. `ps2_native_end_terrain_pass(nativePass(pass));` → `ps2_gs_state_end_terrain_pass(false)`. Es solo cambio de state GS, no draws.

Devuelve al llamador. El llamador es `RenderTerrainAPI_GS_PS2.cpp:42` (`ps2_terrain_end(RenderTerrainPass::Opaque)`) y de ahí al `RenderGlobal::sortAndRender(TerrainType::OPAQUE, ...)`.

### Candidatos (ordenados por sospecha)

1. **Render de entidades entre pass OPAQUE y pass TRANSLUCENT.** `EntityRenderer::renderWorld` (ver `src/net/minecraft/src/EntityRenderer.cpp`) llama a `renderGlobal.renderEntities(...)` tras el pass opaco. Tutorial World tiene cofres, mesa de crafteo, forja, posiblemente villagers → primer `renderTileEntity` o `renderEntity` puede ser el cuelgue. En MP, Paper 1.12.2 manda entidades propias del spawn.
2. **Pass translucent.** `ps2_terrain_begin(TRANSLUCENT)` ejecuta el canary `ps2_vu1_terrain_draw_canary` **solo en este pass** (`Ps2TerrainRenderer.cpp:135-136` bajo `PS2_VU1_TERRAIN_CANARY`). Candidato fuerte si canary está mal.
3. **`gsKit_queue_exec` + `dmaKit_wait_fast`** tras los draws (`Display_ps2.cpp:756`, `Ps2GsQueue.cpp:110`). El EE queda bloqueado si Path3 DMA chain tiene tag malo.
4. **`gsKit_sync_flip`** final del frame (`Display_ps2.cpp:666, 850`). Espera VSync; si GS está colgado procesando una tira corrupta, no vuelve.
5. **HUD (`GuiIngame.render*`)**: dibuja hotbar, lifebar, waypoints, minimap Rei/Xaero. En legacy UI hay muchos `renderAnimatedCharacter` que si tocan algo mal alineado pueden colgar VU1.

### Plan de diagnóstico

Añadir breadcrumbs **INFO** limitados a los primeros 2-3 frames (contador estático) en:

- `ps2_terrain_begin` entrada (distinguir OPAQUE / TRANSLUCENT).
- `ps2_terrain_end` justo antes del `ps2_render_release_path1()` final y justo tras él.
- `ps2_terrain_end` justo antes de salir.
- `ps2_vu1_terrain_draw_canary` entrada/salida.
- En el frame principal (`EntityRenderer::renderWorld` o donde esté el flujo PS2): antes de entidades, antes de translucent, antes de HUD, antes de `gsKit_queue_exec`, antes de `gsKit_sync_flip`.

El último breadcrumb que llegue por UDP localiza el bug entre dos puntos. Compilar, copiar ELF a `D:\MCBETA\OptiCraft.elf`, pedir al usuario que arranque PS2 real y entre al tutorial.

### Pistas extra

- VU1 submit = 11584 verts en 14 secciones (827 avg/sec) — razonable, no es overflow de VU1 micromem.
- `warmup capped: 48/75 sections in 2500ms` → quedaron 27 secciones sin construir. Al pintar, el iterador puede encontrar meshes a medio hacer. **Candidato lateral**: subir el budget del warmup o filtrar iterator por `mesh.ready`.
- El USB `debug.log` llega hasta `Rei & Xaero Minimap initialized` solo (`commit=16` lag).

### Criterio de éxito

PS2 real: entra a Tutorial World, ve terreno, mueve cámara 10 segundos sin cuelgue. **Entonces** probar MP.

---

## Bug 1 — Sin sonido en general

### Síntomas

PS2 real sin cable componente no emite audio: ni efectos, ni música. `audsrv.irx` carga bien (`result=42, mod_res=0`).

### Posibles causas

- `audsrv_init` nunca se llama tras cargar el IRX.
- Buffer de audio no se escribe (silencio literal).
- Sample rate mal configurado.
- `ps2_audio_*` wrappers no-op.

### Plan

Grep `audsrv_init`, `audsrv_adpcm_play`, `audsrv_set_volume` en `src/ps2/`. Confirmar que se llama al `audsrv_init` tras cargar el IRX. Verificar que `SoundManager::playSound` llega al wrapper PS2. Añadir log INFO en entrada de cada etapa.

---

## Bug 2 — Cuelgue al saltar animación de inicio

### Síntomas

PS2 real. Si durante el `startup presentation` el usuario pulsa Start/X para saltar la animación, la consola se queda colgada. Si se deja correr sola, funciona.

### Posibles causas

- `skip` cancela IRX load a medias.
- `skip` libera recursos de intro que luego se referencian desde el `displayGuiScreen` del menú.
- Deadlock entre thread de intro y thread de pad.

### Plan

Buscar `startup presentation` y `skip` en `src/ps2/boot/`. Añadir INFO al entrar/salir. Probar varias veces en consola real con breadcrumbs.

---

## Bug 3 — Parpadeo de cabeceras (Mods, Texturas, TooManyItems)

### Síntomas

Header de los menús de Mods y Texturas **parpadea mucho** en algunas filas (no todas) al moverse con el stick. TooManyItems parpadea **al seleccionar** un item. Mismo síntoma que ya pasaba en xemu — no es exclusivo de consola.

### Posibles causas

- Rect del header se dibuja dos veces por frame (clear + draw) con flip entre medio.
- Lista GS re-emite estado de scissor/alphafix por frame.
- Doble buffer mal sincronizado en Legacy UI.

### Plan

Buscar renderizado del header en `src/net/minecraft/src/legacy/LegacyMods*`, `LegacyTexturePacks*`, y `TooManyItems*`. Añadir contador de draws por rect por frame (log INFO una vez al abrir pantalla). Si un rect se dibuja >1 vez: ahí está.

---

## Bug 4 — Cuelgue tecleando campo IP del Add Server

### Síntomas

- Add Server → primer campo (nombre): escribe bien.
  Log: `keyboard render screen=398x224 panel=0,0 init=0` → `focused=0 -> active=0` OK.
- Segundo campo (dirección): abre teclado con `panel=75,108 init=0`.
- **Cuelgue mientras tecleaba** (no al confirmar). Último evento UDP = ese `init=0`.

### Posibles causas

- Handler por tecla con el teclado reposicionado a (75,108) toca memoria mal alineada.
- Re-render del panel de teclado a esa coordenada dispara stall GS por scissor fuera de framebuffer.
- Alloc por tecla fragmenta heap (64 MB).

### Plan

Buscar `keyboard render` log en `src/net/minecraft/src/legacy/Legacy*Keyboard*`. Mirar el reposicionamiento del panel: si al segundo campo cambia la coord y re-crea mesh/buffer por tecla. Añadir INFO por keypress en primer frame.

Workaround parche: forzar panel=0,0 para todos los campos del Add Server mientras se arregla.

---

## Reglas (del traspaso 146, resumen)

- **BUILD.lock** activo mientras compiles o uses xemu/PCSX2.
- **Nunca `/fp:fast`**.
- **No tocar firewall.**
- **Commit por fichero**, no `-a`, en worktrees compartidos.
- **No decoración diferida** en Xbox/PS2 (memoria `xbox-no-deferred-populate.md`).
- Música PS2 revierte lo de OptiJuegos.

## Cuando termines

- Actualizar `buzon-xbox/147-BUGS-PS2-consola-real-30-11.md` con lo que encuentres.
- Informe en `buzon-xbox/149-INFORME-agy-PS2-cinco-bugs.md`.
- Compilar ELF a `wt-152-ps2/bin/ps2/usb/MCBETA/OptiCraft.elf` y copiar a `D:\MCBETA\OptiCraft.elf`.
- Soltar BUILD.lock al acabar.
- Pulga lunga.
