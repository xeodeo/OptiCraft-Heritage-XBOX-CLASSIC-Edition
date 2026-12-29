# REPOS: todos los que usamos (lista única, 27-12-2026)

Regla del usuario: cada repo o fuente que se use se apunta AQUÍ el mismo día, con su enlace y para qué sirvió.
Enlaces comprobados el 27-12 salvo donde se dice otra cosa. Rutas desde `Desktop\Minecraft en xboox clasico\`.

## Edición consola (LCE)
- **Wii U (descompilación, 1.13 Aquatic)**: https://github.com/LCEReborn/LCEReborn (GPL-3, archivado). En `lce-wiiu-reborn\`, commit `dffdccc`. Usado: barco moderno (medidas del modelo), inventario, menú de cohetes, caballos. Es solo código: las imágenes de Wii U del menú no salen de aquí.
- **TU19**: https://github.com/hugozz26/MinecraftLCE-Xbox. En `lce-tu19\`, commit `6a0fb82f`. Usado: recetas y grupos del crafteo, pantallas, panorama de noche. Origen y espejo: memoria `lce-repos-referencia`.
- LCE vieja (hasta el yunque): `minecraft-legacy original\`. LCE de PS3: `lce-ps3-build\`. Sin enlace anotado.
- Vistas y descartadas: memoria `lce-repos-referencia`.

## Base del proyecto
- OptiJuegos (original): https://github.com/OptiJuegos/OptiCraftHeritageEdition. **El 27-12 responde 451 (retirado por motivo legal).**
- erluza: https://bolha.dev/erluza/OptiCraftHeritage. ramide1: https://bolha.dev/ramide1/OptiCraftHeritage (sin comprobar hoy).
- Nuestro: https://github.com/xeodeo/OptiCraft-Heritage-XBOX-CLASSIC-Edition (remoto `xbox`).

## Herramientas
- XDK: https://archive.org/details/xbox-sdks. extract-xiso: https://github.com/XboxDev/extract-xiso
- Descompilar: https://github.com/MCPHackers/RetroMCP-Java, https://github.com/FabricMC/tiny-remapper, https://github.com/Vineflower/vineflower

## Mods y admin
- ChocoCraft4: https://github.com/Mrbysco/ChocoCraft4 (`mcp-diff\chococraft4-ref\`). ChocoCraft 1.7.10: jar de Modrinth en `mcp-diff\chococraft-1710\`.
- Herobrine: https://github.com/darkdiplomat/iLoveYou (`mcp-diff\herobrine-iloveyou\`)
- Wurst: https://github.com/Wurst-Imperium/Wurst7 (`mcp-diff\wurst-758\`). Meteor: https://github.com/MeteorDevelopment/meteor-client (`mcp-diff\meteor-2612\`)
- Baritone: https://github.com/cabaletta/baritone. Salhack: https://github.com/CreepyOrb924/creepy-salhack
- OptiFine 1.5.2/1.6.4/1.7.10 y Nodus: solo jars, en `mcp-diff\`.

## Red y otras consolas
- https://github.com/plushmonkey/mclib (`mcp-diff\mclib-ref\`), https://github.com/plushmonkey/Terracotta, https://github.com/cuberite/cuberite
- 3DS: https://github.com/SomeRandoLameo/Re-Craft-3DS, https://github.com/SomeRandoLameo/mclib-3ds, https://github.com/WyndChyme/mc3ds-modern
- Xbox: https://github.com/GTTeancum/original-xbox-ports, https://github.com/ClassiCube/ClassiCube
- PS3 mandos: https://github.com/domyno6773/DualSense-PS3 (`ps3\mandos\`)

## Shaders (en `shaders-ref\`, no se suben)
- MakeUp Ultra Fast: https://github.com/javiergcim/MakeUpUltraFast (LGPL-3)
- Complementary: https://github.com/ComplementaryDevelopment/ComplementaryReimagined
- Super Duper Vanilla: https://github.com/Eldeston/Super-Duper-Vanilla
- BSL: https://modrinth.com/shader/bsl-shaders. Sildur's: https://modrinth.com/shader/sildurs-vibrant-shaders

- **OldGenCraft** (28-12): https://github.com/Pencea-Flavius/OldGenCraft (GPL-3.0). Port propio desde MCPE 0.6.1 a PSP, PS2, Wii, 3DS y Xbox (nxdk). Comparado: sin código nuestro. Idea útil: get_minecraft_files.pyw arma data/ desde el Minecraft del usuario. Clon: `oldgencraft-ref\` (ed9097f). Render analizado en el informe 255: no migrar, solo ideas.
- **Sodium 0.4.10** (28-12): https://github.com/CaffeineMC/sodium y **Nvidium 0.1.15**: https://github.com/MCRcortex/nvidium. Jars del usuario descompilados en `mcp-diff\sodium-0410` y `mcp-diff\nvidium-0115`. Ideas en el informe 258; no se sube su codigo.
- 28-12 **Distant Horizons 3.5.0 para 1.7.10** (jar del usuario en Downloads, GPLv3, mcmod.info `distanthorizons`): terreno simplificado mas alla de la distancia de vision. No da fps (dibuja mas) y pide OpenGL 3.3, SQLite e hilos; en la Xbox solo valdria la idea (columnas simplificadas lejanas) y para los mobs lejanos con menos detalle.

## Vistos el 28-12 (263): otros ports y mods viejos
Leidos por encima en una copia temporal; ninguno esta copiado en el proyecto.
| Repo | Que es | Sirve |
|---|---|---|
| https://github.com/embeddedt/ArchaicFix | Mod 1.7.10 (LGPL3; la parte de oclusion sale de Minecraft 1.8) | SI, idea: descarte de secciones tapadas como en la 1.8. Hecho por nuestra cuenta en `port1710-vis` |
| https://github.com/GTNewHorizons/Angelica | Sodium y shaders para 1.7.10 | Referencia de dibujo por lotes; pide OpenGL moderno |
| https://github.com/FalsePattern/FalseTweaks | Mod 1.7.10 | Referencia: luz entre chunks y texturas |
| https://github.com/makamys/Neodymium | Dibujo de chunks 1.7.10 | Idea: no mandar caras que miran al otro lado |
| https://github.com/GTNewHorizons/Hodgepodge | Arreglos 1.7.10 | Sin mirar a fondo |
| https://github.com/Guichaguri/BetterFps | Mod 1.7.10 a 1.12 | Sin mirar a fondo |
| https://github.com/PorkStudios/FarPlaneTwo | Terreno lejano 1.12.2 | Idea; pide GPU moderna |
| https://github.com/MCRcortex/voxy | Terreno lejano moderno, todos los derechos reservados | NO copiar nada |
| https://github.com/Wellinator/tyracraft | Minecraft para PS2 (Tyra, Apache) | Mirar para la PS2 |
| https://github.com/BrownNPC/MagicBetaClient | Cliente Beta 1.7.3 en C para PSP, PS2, Wii | Mirar para la PS2 |
| https://github.com/lifeqsoll/rustcraft-psp | Java 1.5.2 en Rust para PSP (MIT) | Mirar: compara la generacion con la de Java |
| https://github.com/RustyRen/bevy_nv2a | Dibujo para la GPU de la Xbox | Vacio el 28-12 |
| Meese Engine (A Flock of Meese) | Motor propio, GameCube y Dreamcast | Codigo cerrado; su autor dice 13 chunks en GameCube |
| `mcp-diff/archaicfix-062` (28-12) | ArchaicFix **0.6.2** descompilado con Vineflower: la ultima version con el descarte de secciones tapadas (lo quitaron el 24-12-2023, commit 2ba0900) | Portado a `port1710-vis`: no volver hacia la camara, empezar en la camara, no construir lo tapado. Los mobs tapados NO: ya tenemos EntityOcclusionCache |
| https://meese4.github.io (repo `meese4/meese-engine`) | Meese Engine, GameCube | Solo binario (`game.dol`), sin codigo |

## Vistos el 29-12: mods recientes para ver mas lejos
Solo leidas sus paginas; ninguno descompilado ni copiado.
| Repo | Que es | Sirve |
|---|---|---|
| https://github.com/programmer1o1/GreedyMeshingMod | Junta caras iguales en una (MC 1.21 a 26.3, MIT) | Quiza: segun su autor -20,9 % de caras en un mundo normal, sin mejora de fps en bosque de abedules. Repite la textura con un shader GLSL: en la NV2A habria que resolverlo de otra forma |
| https://github.com/Jeannuar16/GreedyMeshingMod | El original del anterior (1.21.11) | Todos los derechos reservados; usar el otro |
| https://github.com/HamdanProfessional/afterburner-optimization | Afterburner (1.21.1 a 26.4, MIT) | Vertice de 16 bytes: ya lo tenemos |
| https://www.curseforge.com/minecraft/mc-mods/meshelium | Terreno con mesh shaders | NO: la NV2A no los tiene |
| https://www.curseforge.com/minecraft/mc-mods/sodium-leaf-culling | Quita caras entre hojas | Los arboles rapidos (por defecto) ya no dibujan las de dentro |
