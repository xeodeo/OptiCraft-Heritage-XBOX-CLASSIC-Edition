# Cola: traer lo de erluza a nuestra 1.5.2 (03-12-2026)

Objetivo: que nuestra 1.5.2 (`wt-152-ps2`, rama `port152-ps2`, ya incluye lo de Xbox) se parezca lo más
posible a erluza/main antes de mandársela como rama aparte (ver 153 y memoria aporte-erluza-152).
Código de erluza: repo `OptiCraftHeritageEdition`, ref `erluza/main` (base 1.2.5, sin historia común: a mano).

Reglas: lo que no sea de PS2 detrás de `#if PLATFORM_PS2` salvo que sea común y no rompa Xbox; Xbox debe seguir
compilando (cada cierto tiempo compilar `xbox-release` en wt-build-152 NO: ese worktree es otra rama; basta
revisar las guardas). Un commit por punto, `git add <ficheros>`, comentario WHY "from erluza <hash>".
No traer e08da1e5 (bordes de chunk).

## LO NUESTRO MANDA (usuario 03-12)
Al traer lo de erluza (bloques 26.3 incluidos) se quedan SIEMPRE los nuestros: inventario creativo (nuestras
pestañas; sus bloques se AÑADEN a ellas), aldeanos y comercio originales 1.5.2 (NO traer MerchantOffer,
MerchantTradeTables ni su GuiMerchant), nuestras recetas (las suyas solo se suman para sus bloques nuevos) y
nuestro menú de crafteo LCE (XboxCraftingScreen: sus bloques entran en nuestros grupos). No reemplazar nada de esto.

## Después
Cuando Xbox y PS2 estén iguales en 1.5.2 con los bloques opcionales 26.3 → seguir con la 1.6.4 (mcp-diff/src164).

| # | Qué | Ficheros erluza | Estado |
|---|---|---|---|
| 1 | Importar mundos Java desde la USB | WorldPackReader, legacy/GuiImportWorldList, GuiConfirmWorldImport, (GuiFileBrowser, FileBrowserPaths) + botón en LegacyPlayGameScreen | hecho 032214f9, sin probar |
| 2 | Teclado y ratón USB en PS2 | ps2/input/Ps2UsbInput + arranque de ps2kbd/ps2mouse irx | hecho cf12bb09, sin probar |
| 3 | Distancia de visión ajustable en PS2 | platform/world/ViewDistancePolicy + consumidores (Config, RenderGlobal, EntityRenderer, WorldClient, ChunkMemoryPolicy, GameSettingsBackend_PS2, Ps2CoreTuning) | hecho f4556ecb, sin probar |
| 4 | TLS en PS2 + login Microsoft | AuthBackend_PS2, MbedtlsAuthTransport, PlatformAuth, MicrosoftAuthFlow, MicrosoftAccount, LauncherAccounts, GuiMicrosoftLogin (+ usarlo para Modrinth/skins en PS2) | B1 hecho (f826ca6e..87374100: ConsoleTls/ConsoleHttp común, Modrinth y skins en PS2); B2 login Microsoft + cifrado 1.12.2 = encargo 158 |
| 5 | Menú principal nuevo 101 + bienvenida (como opción, el Legacy sigue) | NewMainMenu*, MainMenuStyle, GuiWelcome101, GuiPlayerSettings + assets resources/newmainmenu | pendiente |
| 6 | Bloques nuevos opcionales por mundo (cobre, netherita...) + su generación (cobre, escombros ancestrales) | NewFeatures* + newfeatures.pak + ChunkProviderGenerate/Hell, recetas, creativo, X-Ray, aldeanos. Ids 170-529 chocan con ChocoCraft 210-212: el usuario deja mover los de ChocoCraft. DECIDIDO 03-12: traerlo casi igual que erluza, combinado con nuestra 1.5.2 (bloques 1.5.2 + los suyos), para Xbox Y PS2 | hecho 7ce44870..d3505a9a + arreglo Claude, sin probar; newfeatures.pak HECHO por Claude d6c0e26e (buzon-xbox
ewfeatures.pak) |
| 7 | Menores: auto-login, lista de jugadores, lanza, reproductor de música PS2 (sin duplicar la música, ver 151) | mods/autologin, GuiPlayerList, ItemSpear, mods/ps2playlist | pendiente |
| 8 | Preparar la copia limpia para mandar (un commit, sin xbox-spike/scripts personales/IPs) | — | pendiente |

## XBOX PENDIENTE (usuario 03-12: ahora vamos FULL PS2, la Xbox después)

**OJO PRIMERO (revisado 04-12):**
- **Xbox 1.5.2 se compila de `wt-build-152` (port152-int) y está 81 commits por detrás de port152-ps2.** Los 5
  commits de port152-int que no están en ps2 ya tienen su gemelo allí (23e1bafb, 7836fd2a, efc5e1ae, b5143522,
  4c197686), así que ps2 tiene TODO. `compilar-y-subir.ps1` compila wt-build-152: si se usa tal cual, sube la Xbox
  VIEJA sin nada de lo de abajo. Antes: llevar port152-ps2 a port152-int (merge) o compilar la Xbox desde
  wt-152-ps2, y mirar antes los 61 ficheros sin commit de wt-build-152 (¿de quién son?).
- **Xbox 1.2.5 (`wt-opti30`, opti30-erluza) no tiene nada de esto:** ni capa HTTPS común (no hay ConsoleTls.cpp),
  ni fondo del menú, ni panorámicas Wii U, ni arreglos de descarga de packs, ni bloques 26.3 / login. Por la regla de
  paridad hay que decidir qué se porta a 1.2.5 (cosa por cosa, con «Same fix as …»). Tiene 33 ficheros sin commit.
- Arreglos del 158 en código COMÚN que también cambian la Xbox y hay que probar allí: `ConnectedTextures::
  setRenderEngine` en el constructor de RenderEngine (bloques 26.3 al arrancar), ConsoleTls con contador de sesiones
  y PEM con terminador, ConsoleHttp con búfer en el heap.

Todo esto ya está en el código de port152-ps2 (se compila también para Xbox) pero SIN probar en Xbox:
- Capa HTTPS común (157 B1, f826ca6e/a76749ad): la Xbox usa ahora ConsoleTls/ConsoleHttp en vez de su código
  viejo. Probar en Xbox: "Descargar de internet" (Modrinth) y "Buscar skin". Arreglo de entropía de Claude/agy.
- Login Microsoft + cifrado 1.12.2 (158): se hace solo para PS2; en Xbox falta enchufarlo después.
- Bloques 26.3 (156), importar mundos / distancia de visión (155): compilan en Xbox, probar en Xbox.
- Fondo del menú LCE (95d65d5b) y recompilar/subir Xbox por FTP: pendientes de antes.
- 04-12: el fondo del menú ahora tiene 5 valores (Clásico/Noche/Día-Noche/Castillo Wii U/Templos Wii U,
  port152-ps2 c28b962e). Llevar la opción ENTERA a Xbox 1.5.2 (wt-build-152) y 1.2.5 (wt-opti30): allí aún no
  existe. Meter las 6 imágenes (`panorama_night.png` + `panorama_wiiu_*.png`, originales en
  `buzon-xbox\panoramas-wiiu\`) en los data dirs Xbox y REGENERAR assets.pak (139-FLUJO-ASSETS-PAK), si no, no salen.
- 04-12: arreglos de la descarga de packs (2c98dd8a: moveFile con fopen, removePath unlink antes que rmdir) son
  solo PS2; en Xbox mirar si "disco lleno?" pasa igual (paridad).
- Copiar `newfeatures.pak` junto al XBE (d6c0e26e). ConsoleTls.cpp incluye platform/Log.h: compilar Xbox.
