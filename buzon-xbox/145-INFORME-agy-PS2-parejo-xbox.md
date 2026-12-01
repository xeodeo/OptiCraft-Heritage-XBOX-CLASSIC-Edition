# INFORME agy — PS2 parejo a Xbox clásica (30-11-2026)

**Rama:** `port152-ps2` (en `wt-152-ps2`)
**HEAD final:** `cb1d8d3a`
**ELF generado:** `wt-152-ps2/bin/ps2/usb/MCBETA/OptiCraft.elf` — **7,726,584 bytes** (7.37 MiB)
**ZIP generado:** `buzon-xbox/OptiCraft-PS2-parejo-xbox-30-11.zip` — **16,198,001 bytes** (15.45 MiB)
**Candado `BUILD.lock`:** liberado.

---

## Resumen de hallazgos raíz y soluciones por fase

### FASE 1 — Netlog también a archivo TXT (`05136e7a`)
- **Causa raíz real de que no llegara ningún log ni se creara `debug.log`:** El preset `ps2-release` en `CMakePresets.json` pasa `-DMC_LOG_LEVEL=0`, lo que dejaba compiladas fuera TODAS las macros `MC_LOG_INFO`/`MC_LOG_ERROR`, `McLog::openSessionFile()` y `ps2NetLogSend()`.
- **Solución:**
  - `cmake/ps2.cmake`: si `PS2_NETLOG_HOST` está definido y `MC_LOG_LEVEL < 1`, se sube automáticamente `_PS2_EFFECTIVE_LOG_LEVEL` a `1`.
  - `src/platform/Log.h` y `src/platform/Log.cpp`: añadido `McLog::sessionFilePath()`.
  - `src/ps2/system/Ps2Bootstrap.cpp`: `McLog::flush()` tras abrir `debug.log` en `installDir` (o fallback `massRoot`).
  - `src/ps2/main_ps2.cpp`: emite `MC_LOG_INFO("platform", "[PS2] debug.log path=%s\n", McLog::sessionFilePath())` y hace `McLog::flush()` antes y después de `ps2NetLogInit()`.
  - `src/ps2/network/Ps2Network.cpp`: log con `MC_LOG_INFO`/`MC_LOG_ERROR` + `McLog::flush()` tras `loadNetworkModules`, `ps2ipInit` (con código de retorno e IP/mask/gw), `ps2ip_getconfig` previo, `ps2ip_setconfig`, y `ps2ip_getconfig("sm0")` resuelto tras el periodo de gracia (3 s en IP estática).
  - `src/ps2/system/Ps2NetLog.cpp`: log de arranque, `socket()`, sonda inicial `sendto()` con `rc`/`errno`, y registro acotado (hasta 3 errores) en `ps2NetLogSend()` con guarda de reentrada `s_inSend` + `McLog::flush()`.
- **Verificado en PCSX2:** `debug.log` se genera al lado del ELF con todas las líneas (`debug.log path=host:debug.log`, `ps2ipInit OK rc=0`, `ps2ip_setconfig OK rc=1 (static IP mode)`, `sm0 (resolved): ip=192.168.0.42 mask=255.255.255.0 gw=192.168.0.1 dhcp=0`, `probe sendto` con `rc=-1 errno=118`).

### Sincronización con Xbox clásica (`f8ac4606`) + FASE 2 — Mods y Packs de texturas (`43f80721`, `1f03b840`, `18fd540c`)
- **Hallazgo clave:** `port152-ps2` llevaba ~50 commits de retraso respecto a `port152-int` (faltaban LCE UI para Mods & Textures, ChocoCraft 4.1.5, Admin Mode, mejoras 1.5.2, LCE Texture Packs, skins 1.8/LCE, traductor 1.12.2, etc.). Se hizo merge limpio (`f8ac4606`) de `port152-int` en `port152-ps2` (0 conflictos).
- **Arreglos PS2 en menús de mods y packs:**
  - Botones nativos PS2 (`Cross`, `Circle`, `Square`, `Triangle`, `L1`, `R1`, `Start`, `D-Pad`) en catálogo de mods, packs de texturas, Admin Mode, ChocoCraft, Chocopedia, Herobrine, Minimap, Waypoints y Server Info.
  - `TexturePackList.cpp` y `TexturePackZip.cpp` abiertos a `PS2_PLATFORM`: escanea `<installDir>/texturepacks/` (ej. `mass:/MCBETA/texturepacks`) para carpetas, `.pak` y `.zip` (minizip ya se compila en `cmake/ps2.cmake`).
  - `ControlIcon.cpp`: límite de `drawControlHintRow` subido de 4 a 6 para que las filas de 5-6 hints no se descarten silenciosamente.
  - `AdminModeMod.cpp`: añadido combo PS2 `Select + Square` (equivalente a Xbox `Back + X`).
  - `GuiTexturePackDownload.cpp`: añadido `#include "Minecraft.h"` en el stub no-Xbox para compilar en PS2.

### FASE 3 — Items y menú creativo (`7081d6c5`, `cb1d8d3a`) + assets 1.5.2 y ChocoCraft
- **Causa raíz confirmada (también en `emulog.txt` de PCSX2):** `bin/ps2/usb/MCBETA/data/assets/` tenía aún los assets antiguos de 1.2.5: faltaban por completo `gui/creative_inv/{list_items,search,survival_inv}.png` (`open fd = -5` cada frame en la build anterior), `gui/allitems.png` era el de 1.2.5 (2055 B en vez de 1826 B), los `.lang` eran de 1.2.5, y faltaban 483 ficheros 1.5.2 + 139 de ChocoCraft.
- **Solución:**
  - Sincronizados **1,341 ficheros** de `wt-152-codex/build/xbox-release/port152-data/assets/` y **139 ficheros** de `scripts/chococraft/assets/chococraft/` a `wt-152-ps2/bin/ps2/usb/MCBETA/data/assets/` (sin tocar `OptiCraftHeritageEdition/data/`, preservando `gui/buttons_ps2.png` y `legacy/title-edition.png` de PS2).
  - `GuiContainerCreative.cpp`: alineados los indicadores de pestañas de PS2 a iconos `drawControlIcon(..., "L1"/"R1", ...)` igual que Xbox.
  - **Bug extra encontrado y corregido al probar en PCSX2 (`cb1d8d3a`):** `GuiContainerCreative::updateScreen()` corre a 20 TPS pero leía `pad.pressed` de un solo frame (50/60 Hz), perdiendo la mayoría de pulsaciones de `L1`/`R1`/`Square`. Se cambió a detección de flanco de subida sobre `pad.held` (combinada con `pad.pressed`) sin robar `ps2PadConsumePressed()` a `ContainerSlotNavigator`.
- **Verificado en PCSX2:** todas las pestañas del creativo (`Building Blocks`, `Decoration Blocks` con `flowerPot`, `Redstone`, `Miscellaneous`, `Foodstuffs` con `carrotGolden` y `pumpkinPie`, `Tools` con `enchantedBook`, `Survival Inventory`) renderizan nítidas, sin solapes ni textos cortados.

### FASE 4 — Wither sin textura ni vuelo (`f04328da`)
- **Texturas:** copiadas `mob/wither.png` (2702 B), `mob/wither_invul.png` (3045 B) y `armor/witherarmor.png` (3477 B) a `bin/ps2/usb/MCBETA/data/assets/`. Comprobado que `RenderWither.cpp`, `ModelWither.cpp`, `RenderWitherSkull.cpp` y `EntityWither.cpp` no tienen guards `PLATFORM_XBOX`.
- **Bug de IA de vuelo descubierto y arreglado (`src/net/minecraft/src/EntityAITarget.cpp:67`):** `EntityAITarget::isSuitableTarget()` tenía un chequeo erróneo de solapamiento en Y (`target->boundingBox->maxY <= taskOwner->boundingBox->minY || target->boundingBox->minY >= taskOwner->boundingBox->maxY`) que no existe en Java 1.5.2. En cuanto el Wither intentaba adquirir un objetivo por debajo o volaba 5 bloques arriba, `isSuitableTarget()` lo rechazaba, `getAttackTarget()` pasaba a `nullptr` y `EntityWither::onLivingUpdate()` dejaba de aplicar elevación vertical (`motionY`). Al eliminarlo (manteniendo los null-checks), el Wither adquiere objetivos a distinta altura y vuela como en Java 1.5.2.

---

## Guards y bloques de plataforma tocados (`archivo:linea`)

- `cmake/ps2.cmake:338-344` — auto-subida de `_PS2_EFFECTIVE_LOG_LEVEL` a 1 cuando `PS2_NETLOG_HOST` está activo.
- `src/mods/GuiCompiledMods.cpp:580-585` — placeholder `(Square)` en PS2 (`#if PLATFORM_PS2`).
- `src/mods/GuiCompiledMods.cpp:699-754` — hints LCE en PS2 (`#if PLATFORM_XBOX || PLATFORM_PS2`, botones `L1`, `R1`, `Start`, `Cross`, `Square`, `Triangle`, `Circle`).
- `src/mods/GuiCompiledMods.cpp:844-849`, `970-1025` — hints y etiquetas no-legacy en PS2 (`#if PLATFORM_XBOX || PLATFORM_PS2`).
- `src/mods/adminmode/AdminModeMod.cpp:59-61`, `693-707` — combo PS2 `Select + Square` (`#elif PLATFORM_PS2`).
- `src/mods/adminmode/GuiAdminMenu.cpp:436-443` — hints PS2 `L1/R1`, `Cross`, `Square`, `Circle` (`#elif PLATFORM_PS2`).
- `src/mods/chococraft/EntityChocobo.cpp:375-377` — `jumpKey = "Cross"`, `sneakKey = "L3"` (`#elif PLATFORM_PS2`).
- `src/mods/chococraft/GuiChocoboMenu.cpp:407-414`, `498-513` — hints PS2 `D-Pad`, `Cross`, `Circle` (`#elif PLATFORM_PS2` / `#if PLATFORM_XBOX || PLATFORM_PS2`).
- `src/mods/chococraft/GuiChocopedia.cpp:745-754` — hints PS2 `D-Pad`, `Cross`, `Circle` (`#if PLATFORM_XBOX || PLATFORM_PS2`).
- `src/mods/herobrine/GuiHerobrineMenu.cpp:322-335` — hints PS2 `D-Pad`, `Cross`, `Circle` (`#if PLATFORM_XBOX || PLATFORM_PS2`).
- `src/mods/reiminimap/GuiMinimapMenu.cpp:385-391`, `404-411` — texto `Triangle + cruceta` e hints PS2 `D-Pad`, `Cross`, `Circle` (`#if PLATFORM_PS2` / `#elif PLATFORM_PS2`).
- `src/mods/reiminimap/GuiWaypointManager.cpp:269-297`, `607-624` — acciones PS2 `Left/Right` (color), `L1` (renombrar), `R1` (opciones) e inline hints PS2 (`#if PLATFORM_XBOX || PLATFORM_PS2`).
- `src/net/minecraft/src/ControlIcon.cpp:182-188` — `drawControlHintRow` ampliado de máx. 4 a 6 prompts.
- `src/net/minecraft/src/GuiServerInfo.cpp:196-200`, `325-329` — hints PS2 `Circle` (`#elif PLATFORM_PS2`).
- `src/net/minecraft/src/GuiTexturePacks.cpp:281-288` — hints PS2 `D-Pad`, `Cross`, `Circle` (`#elif PLATFORM_PS2`).
- `src/net/minecraft/src/TexturePackList.cpp:12-22`, `123-134` — soporte PS2 de packs en `<installDir>/texturepacks` (`.pak`, `.zip`, carpeta) (`#if defined(XBOX_PLATFORM) || defined(PS2_PLATFORM)`).
- `src/net/minecraft/src/TexturePackZip.cpp:3-4` — activado en PS2 (`#if defined(XBOX_PLATFORM) || defined(PS2_PLATFORM)`).
- `src/net/minecraft/src/GuiContainerCreative.cpp:129-170`, `1033-1035` — detección de flanco en `pad.held` para `L1`/`R1`/`Square` e iconos `drawControlIcon` para `L1`/`R1` (`#if PLATFORM_PS2`).
- `src/net/minecraft/src/texdl/GuiTexturePackDownload.cpp:1691` — `#include "Minecraft.h"` en stub `#else // !XBOX_PLATFORM`.
- `src/net/minecraft/src/EntityAITarget.cpp:67-68` — eliminado descarte erróneo por no solapamiento en Y del `boundingBox`.

---

## Commits realizados (`git log --oneline port152-ps2 ^HEAD~20`)

Commits propios de este encargo en `port152-ps2` (de más nuevo a más antiguo):
```text
cb1d8d3a PS2: fix missed L1/R1/Square presses in Creative inventory by edge-detecting pad.held at 20 TPS
1f03b840 PS2: show (Square) instead of (X) in Legacy Mods search box placeholder
18fd540c PS2: include Minecraft.h in non-Xbox GuiTexturePackDownload stub
f04328da Fix EntityAITarget::isSuitableTarget rejecting targets at different Y (fixes Wither target acquisition and flight)
7081d6c5 PS2: align Creative inventory L1/R1 tab icons with Xbox control icon layout
43f80721 PS2: enable Mods & Textures hints (Cross/Circle/Square/Triangle/L1/R1), Admin Mode combo, and texturepacks folder/pak/zip scanning
f8ac4606 Merge port152-int into port152-ps2 to bring PS2 to parity with Xbox Classic reference
05136e7a PS2: mirror network/netlog diagnostics to debug.log with flushes and auto-enable MC_LOG_LEVEL=1 for netlog
```
(Además de los commits integrados desde `port152-int` hasta `fe6398d6`.)

---

## Capturas (`buzon-xbox/145-capturas/`)

- `00-save-prompt.png` — Prompt inicial de guardado en PCSX2.
- `01-main-menu.png` — Menú principal LCE con `Mods & Textures`, `Skins` y botones PS2.
- `02-mods-menu.png` — Menú `Mods & Textures` con iconos `L1`/`R1`/`START`/`Cross`/`Square`/`Triangle`/`Circle` y buscador `(Square)`.
- `03-texture-packs.png` — Gestor `Select Texture Pack` con iconos `D-Pad`/`Cross`/`Circle`.
- `04-create-world-creative.png` / `04b-create-world-btn.png` — Creación de mundo en Creativo.
- `05-in-world.png` — Jugando en mundo con hints HUD PS2 (`Triangle`, `Square`, `Cross`, `R2`, `L2`).
- `06-creative-blocks.png` — Inventario creativo (`Building Blocks`) con iconos `L1`/`R1` y rejilla alineada.
- `07-creative-decor.png` — Inventario creativo (`Decoration Blocks`) con `flowerPot`, yunques, ender chest, etc.
- `08-creative-misc.png` — Inventario creativo (`Miscellaneous`) con Beacon, huevos de spawn, discos.
- `09-creative-food.png` — Inventario creativo (`Foodstuffs`) con `carrotGolden` y `Pumpkin Pie`.
- `10-creative-tools.png` — Inventario creativo (`Tools`) con `enchantedBook` (libros encantados) y reloj.
- `11-creative-survival-inv.png` — Pestaña `Survival Inventory` dentro del creativo (`gui/creative_inv/survival_inv.png`).

---

## Pendiente o dudoso

1. **Prueba en PS2 real (hardware + adaptador de red):** en PCSX2 no hay adaptador DEV9/SMAP simulado (`smap.irx -> -200`, `sendto -> errno=118`), por lo que la verificación final de que `192.168.0.42 -> 192.168.0.18:9999` llega por UDP —y la lectura de `mass:/MCBETA/debug.log` en USB `D:\MCBETA\`— queda para el arranque en la PS2 real del usuario.
2. **Captura del Wither in-game:** las 3 texturas del Wither (`wither.png`, `wither_invul.png`, `witherarmor.png`) están en `data/assets/` y el bug de IA de objetivo/vuelo (`EntityAITarget::isSuitableTarget`) quedó arreglado y compilado, pero no se automatizó la construcción manual de la T de arena de almas + 3 cráneos en PCSX2 (1.5.2 no trae `/summon`). Queda pendiente confirmar visualmente el Wither invocado en PS2 real o PCSX2 manual.
3. **Descargador online de Texture Packs (Modrinth):** en Xbox usa mbedTLS (HTTPS); en PS2 `GuiTexturePackDownload` queda stubbeado y el gestor de packs carga packs locales desde `MCBETA/texturepacks/` (`.pak`, `.zip` o carpeta), ya que PS2 no enlaza mbedTLS.
4. **Audio ADPCM (`data/resources`):** igual que el zip anterior (`OptiCraft-PS2-IP-ESTATICA-30-11.zip`), el zip empaqueta `OptiCraft.elf`, `data/assets` y `data/irx` (el `data/` compartido no incluye `resources_ps2`). Al copiar sobre el USB `D:\MCBETA\` existente se conservan los recursos ADPCM si ya estaban allí.
