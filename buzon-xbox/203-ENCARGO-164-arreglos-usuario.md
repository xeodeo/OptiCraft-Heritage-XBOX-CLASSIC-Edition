# 203 — 1.6.4: arreglos que pidió el usuario tras probar en la Xbox real (15-12 noche)

Árbol `wt-164`, rama `port164` (HEAD 4e80ac8c: ya comparte partidas/opciones con 1.5.2, title id 0xFFFF4F43).
NO tocar wt-agy-escudo ni wt-agy-164 (agy). wt-xbox-igualada solo para el punto 4 (ver abajo).
Compilar con candado: `buzon-xbox/BUILD.lock` (esperar si existe; escribirlo; borrarlo al acabar);
1.6.4 = `scratchpad/bx164.ps1`, 1.5.2 = `scratchpad/bx.ps1` (scratchpad = C:\Users\xeodeo\AppData\Local\Temp\claude\s\931063037882\scratchpad).
No xemu, no servidores, no FTP, no push. Commits `git add <ficheros>`, inglés con el porqué, línea final
`Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Comentarios con el PORQUÉ.

## 1. Lo de Java que ya estaba en NewFeatures: SACARLO de NewFeatures en la 1.6.4
Usuario: "lo que vayamos metiendo de Java y esté en NewFeatures, irlo sacando de NewFeatures".
Hoy en la 1.6.4 hay dos de cada: paja (Java 170 / NF hay_block 781), bloque de carbón (173 / NF coal_block 803),
terracota (172 + 159x16 / NF 714..730 terracotas). En la build 1.6.4 (port164 es rama propia: se puede cambiar
NewFeatures.cpp aquí sin afectar a la 1.5.2):
- Esos NewFeatures dejan de registrarse como bloque propio (ni creativo, ni recetas, ni generación si la hubiera).
- Mundos compartidos con la 1.5.2 pueden traer los ids NF: al CARGAR un chunk (y en red si llegan) convertir
  NF→Java (781→170 conservando el eje si lo hay, 803→173, terracota lisa→172, terracotas de color→159:meta con el
  color correcto). Busca el sitio único de carga de secciones (ExtendedBlockStorage/AnvilChunkLoader) y hazlo barato.
- Inventarios/ítems con ids NF (cofres, jugador): convertir al leer el ItemStack de NBT si es sencillo; si no, anótalo.
- Los traductores de servidores (PreFlatteningMappings.cpp, ProtocolTranslator340.cpp, tablas .ocproto) que mandan
  esos bloques a NF: en la 1.6.4 que vayan a 159/170-173. Las tablas .ocproto son ficheros de datos compartidos:
  si hace falta tocar tablas, NO pises las de la 1.5.2; haz la conversión en código para la 1.6.4.
- Deja una lista en el informe (tabla) de qué NF se ha sacado y a qué id Java va, para seguir haciéndolo en cada fase.

## 2. Packs de texturas 1.6.4: "no carga los packs, dice que son 1000"
El buscador (texdl/GuiTexturePackDownload.cpp) pide a Modrinth los packs de la versión y verifica uno a uno los
multi-versión ("keep it when that file is an old-format one"), guardando el resultado en
`texturepacks/.modrinth-<versión>.txt` ("projectId 0/1" por línea). Para 1.6.4:
- Revisa la lógica de "formato viejo": un pack 1.6.x (pack_format 1, assets/minecraft/) ES válido para la 1.6.4
  (TexDlConvert lo convierte). Que no los descarte.
- Usuario: "regenera tú el txt para que no le duela a la Xbox buscar": escribe un script Python
  (`scripts/port164/hacer_cache_modrinth.py`) que haga en el PC la misma búsqueda y verificación con la API pública de
  Modrinth (User-Agent genérico, p. ej. "OptiCraft-pack-index"; sin datos personales), y genere `.modrinth-1.6.4.txt`
  con el mismo formato exacto que lee el juego. Ponlo en
  `C:/Users/xeodeo/Downloads/ClassicXboxLoader/downloads/OptiCraft_extracted/OptiCraft/1.6.4/texturepacks/`.
  Si la búsqueda inicial del juego también tarda mucho (cientos de resultados), propone/haz que use primero el txt.
- Ojo, que la carpeta de packs puede ser la compartida: confirma qué ruta usa (packDir()) en la Xbox.

## 3. Alfombra en la mano: "en el suelo bien, en la mano no se ve, está muy abajo"
Compara con Java 1.6.4 (ItemRenderer / RenderBlocks.renderBlockAsItem con setBlockBoundsForItemRender) y deja la
alfombra en mano (primera persona y tercera, y en el inventario) como Java.

## 4. Carbón y carbón vegetal tienen la misma textura (1.6.4 Y 1.5.2)
ItemCoal: en Java 1.5.2/1.6.4 el carbón vegetal usa su propio icono (`charcoal`). Arréglalo en wt-xbox-igualada
(rama xbox-igualada-0612, commit propio) y luego `git merge xbox-igualada-0612` en port164. Mira si en la 1.2.5
(wt-opti30) pasa igual: si sí, ANÓTALO en el informe (no lo toques; lo hace Claude).
(Bloque de carbón con carbón vegetal: en Java 1.6.4 NO se puede, la receta pide carbón damage 0. Déjalo así.)

## 5. Traducciones: TODOS los idiomas, no solo en/es
Los nombres nuevos (alfombras, arcillas, paja, bloque de carbón y lo que venga) están metidos a mano en en/es
(Blocks164.cpp translatedName). Usa los .lang de Java 1.6.4 (`mcp-diff/src164/assets/minecraft/lang/*.lang`,
mismo formato clave=valor que los de la 1.5.2) para que TODOS los idiomas que tenga el juego tengan esas claves
(tile.woolCarpet.*.name, tile.clayHardenedStained.*.name, tile.hayBlock.name, tile.blockCoal.name,
tile.clayHardened.name…). Averigua cómo carga los idiomas el juego (StringTranslate, ficheros en data/pak) y
decide: añadir las claves nuevas a los .lang que lee la 1.6.4 (data dir `wt-164/build/port164-data` y, si van en el
pak, regenerar el pak de la 1.6.4 en el lanzador con respaldo+MD5 en buzon-xbox/respaldo-paks/<fecha>-164 y
comprobar que sigue teniendo ChocoCraft y blocks164.png). Quita el en/es a mano si ya sobra.

## Entrega
`buzon-xbox/203-INFORME.md` (castellano): qué se hizo (fichero:línea), commits, compilación de 1.6.4 y 1.5.2,
qué ficheros hay que subir a la Xbox (XBE, pak, txt…) y lo pendiente.
