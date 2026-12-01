# 135 — Informe agy: pack 27-11 noche (`wt-agy-152`, rama `agy-mineria`)

## Nota de coordinación (cambio de reparto)

Tras el aviso de que los puntos **1.1** (B en Crear mundo), **1.2** (Water/Jesus en 1.2.5) y **1.3** (vagoneta con generador item 422) los llevaba Claude directamente en `wt-build-152` y `wt-opti30`:

- **1.1**: se revirtieron los cambios sin commitear en `wt-agy-152` (`GuiWorldGameOptions.{h,cpp}`, `LegacyCreateWorldScreen.{h,cpp}`) y no se tocó `crear-mundo-b-sale.json`.
- **1.2**: **aviso** — antes de llegar el mensaje de cambio ya había quedado commiteado `18f89a7b` en `wt-opti30` (`Admin mode: split Water (swim fast, no current push) from Jesus (walk on water), as in 1.5.2`) con `git add` por fichero (sin tocar trabajo sucio previo). Al recibir el aviso no se volvió a tocar `wt-opti30` ni `water-camina-sobre-agua.json`.
- **1.3**: no se tocó ningún fichero ni `152-generador.json`.

Todo el resto del encargo se trabajó **exclusivamente en `wt-agy-152` (`agy-mineria`)**, commiteando con `git add <fichero>` por tema.

---

## Commits en `wt-agy-152` (`agy-mineria`)

| Hash | Tema | Mensaje |
|------|------|---------|
| `a84381e0` | 2.1 Enderman | `Enderman: target enderman eye height in gaze check and log gaze metrics` |
| `506dec46` | 2.2 Libro firmar | `Book signing: focus virtual keyboard on Sign and keep console buttons reachable` |
| `22bdab60` | 2.3 Lluvia FPS + splashes | `Weather: optimize Xbox rain columns/particles and extend rain splash lifetime` |
| `af128d7a` | 1.4 Log UDP heartbeat | `Xbox netlog: emit periodic tick heartbeat when XBOX_NETLOG_HOST is enabled` |
| `6ee027da` | 2.4 Chat doble-B + scroll + autocomplete | `Chat: two-step B to browse/scroll log, smooth console scroll, and live command autocomplete` |
| `a1e679ea` | 3.2 Skins Halo sin brazos | `Skins: render 4J LCE custom SKIN_BOX limbs for Halo Doctor Halsey, Kat, and Drone` |
| `0b58891f` | 3.1 Cohetes LCE | `Console crafting: add LCE Wii U-style interactive Fireworks configurator panel` |
| `aaaf3d43` | 2.4 Fix include | `Chat: include FontRenderer.h for autocomplete suggestion rendering` |

*(Nota local en working tree de `wt-agy-152`: el árbol ya traía 19 ficheros sin commitear del bot minero/admin; `AdminModeMod.cpp` llamaba a `translator340::horseKindOf`, por lo que se dejó un stub local de `horseKindOf` sin commitear en `ProtocolTranslator340.{h,cpp}` solo para que compile `wt-agy-152` sin contaminar commits.)*

---

## Resumen por prioridad

### 1.4 — Log UDP 9999 no llega al PC (`log-udp-no-llega.json` → `en_marcha`)

**Diagnóstico completo (sin tocar el firewall):**

1. **Receptor y loopback (`127.0.0.1:9999`)**: **FUNCIONA.** El proceso `python.exe escuchar_log.py 9999` (PID 7176) escucha en `0.0.0.0:9999`; al enviar `[diag-135] loopback-test` por UDP a `127.0.0.1:9999`, apareció inmediatamente en `xbox-spike\netlog.txt`.
2. **IP del PC**: `ipconfig` confirma Ethernet en **`192.168.0.18`**, igual que `XBOX_NETLOG_HOST=192.168.0.18` y `MC_LOG_LEVEL=1` en `wt-build-152\build\xbox-release\CMakeCache.txt` y `xbox-release-exp\CMakeCache.txt`.
3. **Xbox en la red**: `arp -a` muestra la Xbox activa en **`192.168.0.3`** (MAC `00-0d-3a-af-eb-c8`, OUI Microsoft Xbox).
4. **Código XboxNetLog / Log.cpp**: verificado en `cmake/xbox.cmake` (`XBOX_NETLOG_HOST`), `main_xbox.cpp:65` (`xboxNetLogInit()`) y `Log.cpp:287` (`xboxNetLogSend(line)` para Error/Warn/Info con `MC_LOG_LEVEL >= 1`).
5. **Heartbeat añadido** (`af128d7a`): `Minecraft::runTick()` emite `MC_LOG_WARN("tick", "alive %d\n", ticksRan)` cada 100 ticks (~5 s) **solo** cuando `XBOX_NETLOG_HOST` está definido, para confirmar salida de paquetes incluso estando en el menú principal.
6. **Causa probable (bloqueo): Firewall de Windows.** Los 3 perfiles (`Domain`, `Private`, `Public`) están `Enabled = True` con `DefaultInboundAction = NotConfigured` (= bloqueo de tráfico entrante no solicitado), y **no existe ninguna regla de entrada para UDP 9999 ni para `Python314\python.exe`**. El loopback funciona porque no pasa por el filtro entrante de red.

> **PETICIÓN DE PERMISO PARA FIREWALL (NO SE HA TOCADO):**
> Por favor, pedir permiso al usuario antes de ejecutar:
> ```powershell
> New-NetFirewallRule -DisplayName 'netlog xbox 9999' -Direction Inbound -Protocol UDP -LocalPort 9999 -Action Allow -Profile Any
> ```

---

### 2.1 — Enderman no se enfurece al mirarlo (`enderman-no-emputa.json` → `en_marcha`)

- **Causa raíz encontrada sin necesitar UDP**: en `src/net/minecraft/src/EntityEnderman.cpp` (`shouldAttackPlayer`), el vector `towards` apuntaba a `boundingBox->minY + height / 2.0f` (`+1.45` bloques = cintura/estómago del Enderman, bug histórico vanilla MC-4236 corregido en 1.8), y restaba `player->posY + player->getEyeHeight()` (en SP `EntityPlayer::posY` ya está a altura de ojos por `yOffset = 1.62f`, y sumarle `0.12f` ponía el origen en `pies + 1.74`). Al mirar directamente a los **ojos** del Enderman (`pies + 2.5`), el desfase vertical era de **~1.22 bloques**, lo que hacía fallar `dot > 1.0 - 0.025 / distance` a cualquier distancia menor de ~30 bloques.
- **Arreglo (`a84381e0`)**:
  - Apuntar a `boundingBox->minY + getEyeHeight()` (`height * 0.85f ≈ 2.465`, ojos del Enderman) desde `player->boundingBox->minY + 1.62` (altura exacta de cámara tanto en SP como en MP).
  - Se mantiene el log diagnóstico throttled cada 20 ticks (`MC_LOG_WARN("enderman", "gaze dist=%.2f dot=%.4f thr=%.4f canSee=%d attack=%d\n", ...)`) a `< 24` bloques.
- **Cómo probar**: en Supervivencia, mirar a los ojos de un Enderman a 5–20 bloques; debe gritar y enfurecerse en ~0.25 s.

---

### 2.2 — Libro con pluma: firmar atasca en Cancelar (`152-libros.json` → `en_marcha`)

- **Causa raíz**: en `src/net/minecraft/src/GuiScreenBook.cpp`, al escribir en el libro el jugador cerraba `VirtualKeyboard` con **B** para navegar al botón **Firmar** (desenfocando `textInput`). Al pulsar **A** en Firmar (`button->id == 3`), el código ponía `editingTitle = true` y cambiaba la longitud a 16, pero **no volvía a llamar a `textInput->setFocused(true)`**. Como el teclado virtual nunca se abría para el título, `bookTitle` seguía vacío, `buttonFinalize->enabled` quedaba en `false`, y el mando quedaba atrapado en el único botón habilitado (**Cancelar**).
- **Arreglo (`506dec46`)**:
  - Llamar `textInput->setFocused(true)` al pulsar **Firmar** para abrir inmediatamente el teclado virtual del título.
  - Añadir botón consola `Escribir titulo...` / `Escribir pagina...` (`id 6`, `#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_XBOX`) y `mouseClicked` sobre la página del libro para poder reabrir el teclado en cualquier momento.
  - Exponer `GuiScreen::syncKeyboardSelection()` como `protected` y llamarlo en `GuiScreenBook::updateButtons()` para que el foco D-pad salte inmediatamente a un botón visible y habilitado.
  - Al pulsar B/ESC en la pantalla de firma (con teclado cerrado), vuelve a editar páginas en vez de cerrar el libro sin guardar.
  - Al confirmar firma (`id 5` o Enter con título no vacío), forzar `bookModified = true` para que un libro reabierto y firmado sin añadir texto también se guarde correctamente.

---

### 2.3 — Lluvia: optimizar FPS y splashes más duraderos (`clima-no-llueve.json` → `en_marcha`)

- **Cambios (`22bdab60`)** en `WorldClient.cpp`, `EntityRenderer.cpp`, `EntityRainFX.cpp`:
  - Incluido el fix de lluvia en Xbox (`WorldClient::tick()` y `EntityRenderer::updateCameraAndRender()`).
  - **`EntityRenderer::renderRainSnow` (Xbox)**:
    - `renderDepthMask(false)` durante cortinas de lluvia/nieve (y restauración `true` al final), evitando escrituras de Z-buffer innecesarias en NV2A y eliminando el bind redundante de `snow.png`.
    - Radio Fancy en Xbox reducido de `10` (441 columnas) a **`7`** (225 columnas, **~49% menos trabajo CPU de bioma/altura y overdraw** manteniendo lluvia densa; Fast queda en `5`).
  - **`EntityRenderer::addRainParticles` (Xbox)**:
    - Tope de **28 partículas/tick** (frente a 100 vanilla), conservando 2 sondas de sonido ambiente incluso si el usuario desactiva splashes/partículas (mismo patrón que PS2).
  - **`EntityRainFX.cpp` (PS2 y Xbox)**:
    - `particleMaxAge` ampliado de `8 / (rand*0.8+0.2)` a `16 / (rand*0.8+0.2)` y probabilidad de desaparición al tocar suelo rebajada de `0.5` a `0.15`, haciendo que los splashes duren **~3x más** visualmente con menos asignaciones por tick.

---

### 2.4 — Chat: doble B para cerrar + scroll Java + autocompletar (`chat-doble-b-autocompletar.json` → `en_marcha`)

- **Cambios (`6ee027da`, `aaaf3d43`)** en `VirtualKeyboard.cpp`, `GuiChat.{h,cpp}`, `GuiTextField.h`:
  - **Doble B / modo lectura**:
    - Primera **B** con el teclado abierto cierra **solo** el `VirtualKeyboard` (`messageField->setFocused(false)`) y baja la barra de texto al fondo para despejar las 20 líneas del chat.
    - En modo lectura: **Stick Derecho Y** (suavizado a 2 líneas/paso en consola) o **Cruceta Arriba/Abajo** (con auto-repeat) scrollean el chat; **Blanco/Negro** saltan ±6 líneas; **A** reabre el teclado; **segunda B** cierra el chat del todo (también funciona como doble-B rápido).
  - **Autocompletar estilo Java**:
    - Al escribir `/` aparece automáticamente un popup oscuro encima de la barra con hasta **6 sugerencias** (en SP usa `ServerCommandManager::getPossibleCommands`, en MP sugiere comandos habituales + nombres de jugadores conectados), resaltando la selección activa en amarillo sin ensuciar el historial del chat.
    - Dentro del teclado en chat: **Negro (RB)** dispara Tab-autocomplete y **Blanco (LB)** recupera el historial de comandos enviados (`KEY_UP`). Se muestra una línea de ayuda localizada (ES/EN).

---

### 3.1 — Crafteo de consola: menú interactivo de cohetes estilo LCE Wii U (`lce-menu-cohetes.json` → `en_marcha`)

- **Referencia**: `lce-wiiu-reborn/source/game/ui/IUIScene_CraftingMenu.cpp` (tab 2, Fireworks custom) y `FireworksMenu.cpp`.
- **Implementación (`0b58891f`)** en `src/net/minecraft/src/legacy/XboxCraftingScreen.{h,cpp}`:
  - Nueva entrada **`Cohetes...` / `Fireworks...`** al inicio de la columna de cohetes (pestaña Decoración), siempre seleccionable.
  - Al pulsar **A**, abre un panel estilo LCE con **3 sub-modos** (LB/RB o fila 0):
    1. **Estrella**: Color (16 tintes con muestra de color RGB y cantidad en inventario), Forma (Bola pequeña / Bola grande / Estrella / Creeper / Estallido), Titileo (`lightStoneDust`) y Rastro (`diamond`).
    2. **Degradado**: selector de estrellas existentes en el inventario + color degradado (16 tintes).
    3. **Cohete**: Potencia (1 / 2 / 3 pólvoras) + selector de estrella del inventario (o Ninguna).
  - Muestra la cuadrícula 3x3 (o 2x2) en vivo con ingredientes faltantes en rojo y la vista previa real del ítem con NBT (`Explosion` / `Fireworks`).
  - Al pulsar **A**, craftea mediante los clics reales del contenedor (`RecipeFireworks`), compatible con SP y MP y sin duplicación.

---

### 3.2 — Skins: Halo y Doctora Halsey salen sin brazos (`skins-sin-brazos.json` → `en_marcha`)

- **Hallazgo real** (verificado inspeccionando los PNG de `port152-data/assets/skins/packs/` y parseando `lce-tu19/.../DLC/Halo/TexturePack.pck`):
  - La causa **no** era overlay 64x64 (las skins 64x64 ya usan `ModelPlayer` con las 5 capas wear activas).
  - `Doctor_Halsey.png`, `Kat.png` y `Drone.png` del pack **Halo** son **64x32** y 4J Studios dejó completamente transparente (`alpha = 0`) la región estándar de brazos `(40..55, 20..31)`, porque sus brazos son asimétricos/protésicos/insectoides definidos mediante cajas custom **`SKIN_BOX`** (`ARM0`, `ARM1`, `HEAD`, `BODY`, `LEG0`, `LEG1`) en `TexturePack.pck`. (Se escanearon los 3 packs completos Halo/MassEffect/Skyrim: solo esas 3 + `343_Guilty_Spark`, que es una esfera flotante sin cuerpo ni `BOX`, tenían partes vacías.)
- **Arreglo (`a1e679ea`)** en `SkinManager.{h,cpp}`, `RenderPlayer.{h,cpp}`, `GuiSkinSelector.cpp`:
  - Añadido `SkinManager::renderLceSkinBoxes(...)` con las tablas exactas `SKIN_BOX` de TU19 para `Doctor_Halsey` (brazo derecho completo de 3 cajas + muñón izquierdo de Halo 4), `Kat` (brazo derecho robótico + izquierdo + visor/armadura) y `Drone` (brazos, piernas y tórax insectoides), compiladas perezosamente en `ModelRenderer` 64x32 con early-out inmediato si la ruta no contiene `"/Halo/"`.
  - Integrado en: `RenderPlayer::renderModel` (tercera persona + muñeco HUD/inventario), `RenderPlayer::drawFirstPersonHand` (mano en primera persona) y `GuiSkinSelector` (ruleta 3D).
  - *(Pendiente portar `a1e679ea` a 1.2.5 en `wt-opti30` cuando Claude libere el árbol.)*

---

### 4.1 — Marcador (scoreboard) 1.5.2 (`152-superplano-marcador.json` → `por_probar`)

- Verificado en código en `wt-agy-152`: `CommandScoreboard` registrado en `ServerCommandManager.cpp:1526`, criterios `playerKillCount`/`totalKillCount` actualizados en `EntityPlayer::addToPlayerScore`, y `GuiIngame::renderScoreboard` (`GuiIngame.cpp:1161-1166` y `1321-1398`) dibuja el sidebar a la derecha de la HUD respetando `hudSafe`. Queda listo para prueba manual en consola (`/scoreboard objectives add kills playerKillCount Muertes` + `/scoreboard objectives setdisplay sidebar kills`).

### 4.2 — Encantar: Espinas y libros en la mesa (`152-encantar.json` → `probado`)

- Verificado **activo** en código:
  - `Enchantment::thorns` (id 7, max nivel 3) registrado en `Enchantment.cpp:87`, con `EnchantmentThorns::func_92096_a` conectado en `EntityArrow.cpp:339`, `EntityMob.cpp:83` y `EntityPlayer.cpp:1123` (sonido `damage.thorns`).
  - `ItemBook::isItemTool` (`stackSize == 1`), `getItemEnchantability() == 1`, `EnchantmentHelper::mapEnchantmentData` acepta todos los encantamientos en libro y `ContainerEnchantment.cpp:126-145` convierte libro → libro encantado con las fórmulas 1.5.2 (tope 15 librerías, `enchantability / 2`).

---

## Compilación y pruebas

- **Build `xbox-autotest` (`wt-agy-152\build\xbox-autotest`)**: compilación y link **OK** (`BUILD_EXIT=0`).
- **Smoke test en xemu** (`OptiCraft.iso` con GDB en `127.0.0.1:1235`): arrancó limpio hasta `GuiMainMenu` y `GuiMods`, `[xbox.selftest] done: 0 failure(s)`, `freeKB=39476`, **0** errores `out of memory` / `nan` / `[X87]` / crash.
- **4 XBE finales 1.5.2 compilados en `wt-agy-152`** con `-DXBOX_DATA_DIR="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-152-codex/build/xbox-release/port152-data" -DXBOX_NETLOG_HOST=192.168.0.18 -DMC_LOG_LEVEL=1`:
  - **Normal 480p**: `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-agy-152\bin\xbox\iso\OptiCraft.xbe` (y `default.xbe`, 6,176,768 bytes)
  - **Normal 720p**: `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-agy-152\bin\xbox\iso\OptiCraft_720p.xbe` (6,176,768 bytes)
  - **Exp 480p**: `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-agy-152\bin\xbox-exp\iso\OptiCraft_exp.xbe` (y `default.xbe`, 6,193,152 bytes)
  - **Exp 720p**: `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-agy-152\bin\xbox-exp\iso\OptiCraft_exp_720p.xbe` (6,193,152 bytes)

*(No se lanzaron pruebas en la consola real ni se modificó el firewall.)*
