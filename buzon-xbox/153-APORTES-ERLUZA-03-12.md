# Erluza vs nosotros — análisis y cómo mandarle cosas (03-12-2026)

Repo: https://bolha.dev/erluza/OptiCraftHeritage (Forgejo; también hay espejo GitHub/GitFlic por sus CI).
Último commit 7b484725 (24-11). Base 1.2.5. Plataformas: PC, PS2, Wii, 3DS, PSP. **No tiene Xbox.**
Licencia MIT. Nuestro fetch es superficial y SIN historia común: todo se pasa como parche a mano.

## Lo que ELLOS tienen y nosotros no (útil)
| Qué | Ficheros | Valor para nosotros |
|---|---|---|
| **TLS en PS2 (mbedTLS sobre ps2ip) + login Microsoft** | AuthBackend_PS2, MbedtlsAuthTransport, PlatformAuth, MicrosoftAuthFlow, LauncherAccounts, GuiMicrosoftLogin | ALTO: con su transporte TLS la PS2 podría descargar packs de Modrinth y skins (hoy "sin red"). Login Microsoft = servidores premium |
| **Teclado y ratón USB en PS2** | ps2/input/Ps2UsbInput | ALTO para escribir chat/IP |
| **Distancia de visión cambiable en PS2** | platform/world/ViewDistancePolicy | MEDIO (carga de chunks / rendimiento) |
| **Importar mundos Java desde la USB** | WorldPackReader, legacy/GuiImportWorldList, GuiConfirmWorldImport, GuiFileBrowser | MEDIO |
| **Bloques nuevos opcionales (cobre, netherita, deepslate, tuff, cerezo, vidrios…)** | NewFeatures* (360 ids desde 170) + newfeatures.pak | Opcional POR MUNDO (level.dat NewFeatures=1, se elige al crear). El cobre/escombros ancestrales solo se generan en esos mundos y las recetas solo funcionan ahí. OJO: ids 170-529 chocan con ChocoCraft (210-212) y es 1.2.5: port grande |
| Menú principal nuevo 101 (estilo Bedrock) + bienvenida | NewMainMenu*, GuiWelcome101, MainMenuStyle, GuiPlayerSettings | Opcional; no es el de Wii U |
| Tabla de comercio pre-1.8 | MerchantOffer, MerchantTradeTables | Comparar con nuestros aldeanos 1.5.2 (ya tenemos comercio) |
| Lista de jugadores del servidor | GuiPlayerList | BAJO |
| Lanza (spear) | ItemSpear | BAJO |
| Mods: autologin (AuthMe), reproductor de música PS2 | mods/autologin, mods/ps2playlist | BAJO-MEDIO (el reproductor duplicaba música, ver 151) |
| Protocolo 1.8.9 con cifrado | ProtocolTranslator189 + EncryptionAdapter_189 | Nosotros vamos por 1.12.2 (340). Solo el cifrado sirve (premium) |
| Descargar skins (SkinDownloader) | skin/* | Ya tenemos búsqueda de skins en Xbox |

Descartado: rasterizador por software, CUDA/multi-GPU/Discord (PC), PSP, Wii, 3DS, mando Xbox en PC.

## Lo que NOSOTROS tenemos y ellos no
- **Port completo a Xbox clásica** (src/xbox/*, backends D3D8, audio, red, almacenamiento, lanzador, 720p).
- **Versión 1.5.2 entera** (ellos solo 1.2.5).
- Multijugador 1.12.2 (ProtocolTranslator340) con servidores Paper.
- Legacy UI de consola: crafteo LCE (XboxCraftingScreen), botones, zona segura HUD, opciones avanzadas.
- Mods: ChocoCraft, Herobrine, Modo admin, minimapa Rei/Xaero, luces dinámicas, X-Ray ampliado.
- Packs: descarga desde Modrinth (texdl), packs .zip/.pak, conversor.
- Arreglos PS2 en código que ELLOS COMPARTEN (bugs que ellos también tienen):
  - Ps2IopLock: cuelgues en consola real con música + USB (bb674b5f), red (a17fe37c), memory card (cd8ccf99).
  - Agua invisible con packs: corte de alfa del atlas 26 (e119e7bf, Ps2Texture.cpp).
  - Hielo opaco que no cambia (99426d2f, Ps2BlockRenderInfo — ellos también tienen hielo opaco: c8591663).
  - Lluvia invisible en PS2 (99426d2f, EntityRenderer) — falta confirmar en consola.
  - Niebla del Nether "pared roja" en PS2 (99426d2f).
  - Pasto gris al cambiar de pack (7836fd2a).
  - Teclado que se reabre al volver de Opciones de juego (23e1bafb) si su pantalla es igual.

## NO mandarles (para que no se enfade)
Su README insiste: "clean-room, cero código propietario ni descompilado ni assets de Mojang/Microsoft/4J".
Por eso NO van: ChocoCraft y Herobrine (descompilados), código de OptiFine, assets de la LCE (botones,
panoramas TU19, crafteo LCE con sus iconos), skins de Halo/Mass Effect/Skyrim, nada con logos ajenos.
Xbox: el código es nuestro, pero compila con el XDK de Microsoft (no redistribuible). Hay que avisarles
y no meter ficheros del XDK; idealmente que compile también con nxdk (libre) o dejarlo como plataforma
"trae tu SDK".

## Cómo mandárselo sin molestar
1. **Primero hablar** (el usuario ya habla con erluza): preguntar si quiere PRs y en qué orden, y si quiere
   la Xbox dentro de su repo o como fork aparte enlazado.
2. **PRs pequeños, uno por arreglo**, empezando por los que le arreglan bugs a ÉL en PS2 (IOP lock, agua,
   hielo, lluvia, niebla). Son pocas líneas, solo PS2 y con prueba en consola real → fácil de aceptar.
3. Cada PR: rama desde SU main actual, su estilo (commits "fix(ps2): ...", inglés), sin reformatear, sin
   renombrar nada, compila `ps2-release` con su CMakePresets, descripción con síntoma + causa + cómo se probó.
4. La Xbox, después y aparte: un PR grande "feat(xbox): Original Xbox platform" solo con src/xbox/* y
   backends *_XBOX detrás de PLATFORM_XBOX, sin tocar el resto, con instrucciones de compilación. Mejor
   sobre su 1.2.5 (nuestra rama opti30-erluza es la más cercana).
5. Mecánica: cuenta en bolha.dev del usuario → fork de erluza/OptiCraftHeritage → clonar completo (no
   superficial) en una carpeta aparte (`erluza-aportes\`) → rama por arreglo → push al fork → Pull Request.
   Nada se empuja sin que el usuario lo diga.

## Traído DE erluza hasta ahora
- 2d0165eb (port152-ps2): puntería precisa de flechas y mira en PS2 (sus 1237fddf/657c54cb).
- No traer e08da1e5 (bordes de chunk): al usuario ya le va bien.
