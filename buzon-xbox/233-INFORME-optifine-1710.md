# 233 - Informe: OptiFine 1.7.10 frente a OptiFine 1.6.4 (25-12-2026)

Solo estudio. No se ha tocado ningún wt-*, ni compilado, ni BUILD.lock, xemu o la Xbox.

## 0. Qué se ha bajado y cómo (hecho)
- Versión: **OptiFine_1.7.10_HD_U_E7** (la última para 1.7.10, build 20180404). sha1 `2130d7266224da6a7325051e37444f7e7c19277c`.
- Camino: `optifine.net/downloads` → `adloadx?f=OptiFine_1.7.10_HD_U_E7.jar` (guardada como `page.html`) → enlace `downloadx?f=...&x=...`. También `downloads.html` y `changelog.txt`.
- Todo en `mcp-diff\optifine1710\`.
- **Diferencia con 1.6.4:** el jar de 1.6.4 traía las clases de Minecraft ya parcheadas; el de 1.7.10 trae **parches xdelta** (`patch/*.class.xdelta`, 87 clases). Se aplicaron con el propio parcheador de OptiFine:
  `java -cp OptiFine_1.7.10_HD_U_E7.jar optifine.Patcher v1710\jars\minecraft.jar OptiFine_1.7.10_HD_U_E7.jar OptiFine_1.7.10_HD_U_E7_MOD.jar`
- `of1710-merged.jar` = client.jar 1.7.10 vanilla (sha1 e80d9b3b...) + MOD encima (sin firmas de META-INF).
- `of1710-named.jar` = SpecialSource con `v1710\conf\joined-named.srg` (log `remap.log`). Las clases de OptiFine (paquete raíz) quedan en `net/minecraft/src/` como en el MCP de entonces.
- `mcp-diff\srcOF1710\` = vineflower (mismo `tools\vineflower.jar`), 2014 .java. `dec.log`: 9 avisos de clases internas y 2 errores en `client/stream/IngestServerTester` (Twitch, da igual).
- Listas: `clases-tocadas.txt` (87 clases ofuscadas que OptiFine parchea), `clases-tocadas-nombres.txt` (ofuscado → nombre MCP), `clases-nuevas-of.txt` (267 clases que añade).

## 1. Clases de Minecraft que toca (52 de primer nivel; 1.6.4 tocaba 27)
- Igual que en 1.6.4 (renombradas por los paquetes de 1.7): AbstractClientPlayer, ClippingHelper, EntityRenderer, FontRenderer, Frustrum, GameSettings (+Options = el antiguo EnumOptions), GuiVideoSettings, ICamera, ImageBufferDownload, IntegratedServer, LongHashMap, MathHelper, OpenGlHelper, PlayerManager (+PlayerInstance), Profiler, RenderBlocks, RenderGlobal, Stitcher (+Holder = StitchHolder), Tessellator, TextureAtlasSprite, TextureManager, TextureMap, ThreadDownloadImageData, WorldRenderer.
- **Nuevas en 1.7.10:** WorldClient, ChunkCoordIntPair, SpawnerAnimals, GameRules, EntityLiving, CrashReport, I18n, DefaultResourcePack, ModelRenderer, EntityPickupFX, TesselatorVertexState, Render, RenderManager, RendererLivingEntity, RenderLiving, RenderDragon, RenderEnderman, RenderSpider, RenderItemFrame, RenderEndPortal, TileEntityBeaconRenderer, AbstractTexture, SimpleTexture, DynamicTexture, ITextureObject, TextureUtil, TextureClock, TextureCompass.
  Casi todo es para shaders (ojos de araña/enderman, beacon, portal del End), Custom Items, modelos de jugador y mipmaps. Lo de mundo (WorldClient, SpawnerAnimals, ChunkCoordIntPair, EntityLiving) es caché y control de entidades.

## 2. Lo que 1.7.10 tiene y 1.6.4 no
Opciones nuevas en GameSettings: `ofFastRender`, `ofTranslucentBlocks`, `ofDynamicLights`, `ofDynamicFov`, `ofVignette`, `ofShowFps`. Quitadas: `ofRenderDistanceFine`, `ofLimitFramerateFine`, `ofMipmapLevel`, `ofAfLevel` (ya las trae vanilla 1.7).

Clases nuevas que importan:
- **Fast Render** (`Config.isFastRender`): las listas de los chunks se compilan con traslación global (`WorldRenderer.globalChunkOffsetX/Z`, se recarga cada 2000 bloques) en vez de `glPushMatrix/Translate/Scale` por chunk; `RenderGlobal.renderSortedRenderersFast`; Tessellator se salta quads vacíos de pantalla; desactiva FBO. `RenderGlobal.java:797,1020`, `WorldRenderer.java:269-296`, `Tessellator.java:81`.
- **Translucent Blocks fancy**: reordena los quads de agua/cristal de los 27 chunks más cercanos al moverse (`TesselatorVertexState`, `RenderGlobal.java:810-830`).
- **ChunkCacheOF** + `ArrayCache`: caché de bloques y luz combinada por chunk al construir la malla (`WorldRenderer.java:166`). Arregla "ghost blocks" (E3).
- **EntitySorterFast**: ordena los WorldRenderer con distancias precalculadas (`RenderGlobal.java:424,794`).
- **WorldServerOF.canSkipEntityUpdate** (nuevo, `:241`): con un solo jugador, no actualiza mobs fuera de la distancia de render (solo les sube la edad y los despawnea). Más `limitedChunkSet`: con distancia >10 no ticka todos los chunks cada vez.
- **Dynamic Lights** dentro de OptiFine (`DynamicLights*`), **Custom Items** (CIT, `CustomItems*`), **Random Mobs con reglas** (`RandomMobsProperties/Rule`, por bioma/altura/nombre), **CTM** con propiedades nuevas (`ConnectedParser`, "linked", "heights", 1244 líneas frente a 1062), **Custom Colors** algo ampliado (925 frente a 853), animaciones renombradas a `TextureAnimations` (antes CustomAnimation), **Mipmaps** propios.
- No interesa: Shaders (`shadersmod\`, 60 clases), capas/modelos de jugador por red (`PlayerConfiguration*`, `CapeUtils`, `Http*`), `Reflector*` (Forge), tooltips, comprobación de versión, `net\optifine\entity\model\anim` (modelos de entidad para shaders/CEM).

## 3. Qué vale para la Xbox (733 MHz, 64 MB)
Prioridad alta (CPU/RAM, sin coste visual):
1. **canSkipEntityUpdate + limitedChunkSet** (`WorldServerOF`): menos ticks de mobs y chunks en el servidor integrado. Barato de portar.
2. **ChunkCacheOF / caché de luz combinada** al mallar: menos llamadas a getBlock/getLightBrightness por vértice. Encaja con el mallado async.
3. **Lazy chunk loading** (`PlayerManager`, `chunkCoordsNotLoaded`, ya estaba en 1.6.4): cargar pocos chunks por tick. Comparar con lo que ya hace el port.
4. **Fast Render** (traslación global): en D3D8 la idea es la misma: vértices relativos a un origen común y una sola matriz por pasada. Mirar si `RenderAPI_D3D8_XBOX` ya pone una matriz por chunk; si sí, ahorra SetTransform.
5. **EntitySorterFast**: trivial.
Prioridad media (visual con control): Translucent Blocks (cuesta CPU, solo en "fancy"), Dynamic FOV/Vignette (opciones baratas), animaciones (ya las controlamos).
Baja / no: shaders, Custom Items, capas por red, Forge.

## 4. Qué tiene ya el port (grep en `wt-164\src`)
- Ya portado de OptiFine 1.6.4: `Config.cpp/h` (62 `Config::is*`), `ConnectedTextures`/`ConnectedProperties`, `CustomColorizer`, `CustomAnimation(Frame)`, `NaturalTextures`/`NaturalProperties`, `RandomMobs`, `DynamicLights` (+ mod `mods\dynamiclights`), las pantallas `Gui*SettingsOF` y `GuiWorldSettingsOF`, Better Grass/Snow, Clear Water, Smooth FPS, Custom Fonts, niebla (`getFogStart`, `isFogOff`), control de animaciones (`isAnimated*`), `getPreloadedChunks`, `isLoadChunksFar`, `isOcclusionFancy`, Lagometer; opciones también en la UI Legacy (`legacy\LegacyAdvancedVideoOptions.cpp`).
- Fast Math: no hay `fastMath`, pero `MathHelper.cpp` tiene la tabla de senos de tamaño por plataforma (`PLATFORM_SIN_TABLE_BITS`), que es lo mismo.
- **No están:** Fast Render (`globalChunkOffset`), Translucent Blocks (reordenar), CustomSky (ya existía en OF 1.6.4 y no se portó), Custom Items, Lazy chunk loading de OptiFine (`chunkCoordsNotLoaded`), WrUpdater threaded/smooth (el port usa su propio mallado async), canSkipEntityUpdate, EntitySorterFast, Dynamic FOV, Vignette como opción.

## 5. Resumen
- Bajado y descompilado OptiFine 1.7.10 HD_U_E7 (`mcp-diff\optifine1710\`, fuente en `mcp-diff\srcOF1710\`). El jar ya no trae clases enteras sino xdelta; se reconstruyó con `optifine.Patcher`.
- Toca 52 clases de Minecraft (27 en 1.6.4). Lo nuevo es sobre todo shaders, CIT y modelos de jugador, que no sirven en Xbox.
- Para la Xbox merecen la pena: saltar ticks de mobs lejanos y de chunks (`WorldServerOF`), la caché de mallado `ChunkCacheOF`, Fast Render (matriz única) y el lazy chunk loading. Todo pequeño.
- Lo visual (CTM, Custom Colors, Natural, Random Mobs, Better Grass/Snow, animaciones, niebla, Dynamic Lights) ya lo tenemos de la 1.6.4; al pasar a 1.7.10 solo hay que adaptarlo a los bloques nuevos (cristal tintado para CTM, hojas/troncos 2, flores y plantas dobles para Custom Colors/Better Grass).
- Pendiente opcional: CustomSky (está en las dos versiones de OptiFine y el port no lo tiene).
