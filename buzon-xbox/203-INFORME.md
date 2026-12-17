# 203 — INFORME: arreglos de la 1.6.4 tras la prueba en la Xbox real (subagente de Claude)

Árbol `wt-164`, rama `port164`. **No se ha tocado** `wt-xbox-igualada` (ver punto 4), ni wt-agy-*, ni los ficheros
`commands/` que estaba editando Claude.

## Commits (port164)
- `61096d8e` 1.6.4: drop NewFeatures blocks that Java 1.6.4 owns, convert their ids (punto 1)
- `d30f9202` 1.6.4 texture packs: accept 1.6/1.7 packs, use a PC-made Modrinth index (punto 2)
- `1b0e9103` 1.6.4: carpet visible in first person, charcoal icon, all-language names (puntos 3, 4 y 5)

## Compilación
Con candado (`BUILD.lock` "subagente 203", ya borrado), `bx164.ps1`:
- 1.6.4 `xbox-release-exp`: **exit 0**
- 1.6.4 `xbox-release`: **exit 0**
- Sin errores; solo los avisos LNK4229 de siempre.
- 1.5.2: **no se ha compilado** porque no tiene cambios (ver punto 4).

Los 4 XBE ya están copiados en el lanzador: `ClassicXboxLoader/.../OptiCraft/1.6.4/`
(`OptiCraft.xbe`, `OptiCraft_720p.xbe`, `OptiCraft_exp.xbe` y `OptiCraft_exp_720p.xbe`).

## 1. NewFeatures que ya trae Java: fuera de NewFeatures en la 1.6.4
| NewFeatures (clave, id) | Java 1.6.4 (id:meta) |
|---|---|
| `hay_block` 781 | 170:0 (paja vertical; la de NF no tenía eje) |
| `coal_block` 803 | 173:0 |
| `terracotta` 714 | 172:0 (arcilla endurecida) |
| `white_terracotta` … `black_terracotta` 715..730 | 159:0..15 (mismo orden de color: 0 blanco … 8 gris claro/silver … 15 negro) |

Siguen en NewFeatures: terracota esmaltada (731..746), hormigón, cristales tintados, etc. Cuando entren en una fase,
basta con añadirlos a `java164ForKey`.

- `NewFeatures.cpp:122` `java164ForKey` es la tabla y la única fuente. `registerBlocks` (~:464) ya no registra esos
  bloques, así que `blocksList` queda vacío en ese id: sin creativo, sin ItemBlock y `findBlockByKey` = null.
  `:643` `java164Replacement(id)` y `:651` `remapSectionToJava164` convierten.
- Recetas: en `nfStack` (`:909`), como **ingrediente** la clave da el bloque Java con su color. Por eso la terracota
  esmaltada se sigue haciendo en el horno con la arcilla teñida de Java. Como **resultado** se descarta, porque la
  receta Java ya existe. `:967`: los bloques que se saltan cuentan como presentes; si no, se perdían todas las recetas NF.
- Horno con metadata: `FurnaceRecipes.h/.cpp:73-95` (`addSmelting(id, meta, …)` y `getSmeltingResult(id, meta)`).
  Lo usan `TileEntityFurnace.cpp:204,228` y `ContainerFurnace.cpp:111`. Hacía falta porque 159 es un solo id para
  16 colores (`NewFeatures.cpp:951`).
- Carga de mundo: `AnvilChunkLoader.cpp:592`. Solo se miran las secciones que traen `Add`, porque los ids por encima
  de 255 lo necesitan. Las demás no cuestan nada.
- Ítems de cofres e inventarios: `ItemStack.cpp:156`, en `readFromNBT`. Es sencillo y queda hecho.
- Red:
  - `protocol/PreFlatteningMappings.h/.cpp`: hook nuevo `g_remapNativePacked`, puesto por `NewFeatures::registerBlocks`.
    `nfOr` (`:738`) lo aplica a todo. Los casos 159/170/171/172/173 (`:816-865`) van directos a Java si el bloque
    existe; la paja conserva el eje con `m & 12` y la alfombra el color, cuando antes se convertía en nieve. En la
    1.5.2 el código hace lo mismo que antes, porque allí esos ids no existen. Los ids NF 512..1023 que llegan
    tal cual también se convierten (`:1013`).
  - Tablas `.ocproto` (`protocol/OcProtoTable.cpp:225-250`): al cargar se reescriben en memoria los estados, los
    ítems y los hashes que apuntan a ids NF convertidos. **No se han tocado los ficheros de datos**, que son
    compartidos con la 1.5.2.
  - `ProtocolTranslator340.cpp` no hace falta tocarlo: para 1.5.2 y 1.6.4 delega en `PreFlatteningMappings`. Su
    `switch` (159→lana, etc.) solo es para el motor 1.2.5.
- `Block.cpp:1232`: comentario actualizado.

## 2. Packs de texturas ("no carga los packs, dice que son 1000")
- Causa 1: el límite de "formato viejo" seguía en 1.5.2 (`TexDlJson.cpp:484` y `GuiTexturePackDownload.cpp:865`).
  Por eso cualquier pack 1.6 se descartaba como multiversión. Ahora hay una sola constante,
  `TexDl::kNewestOldFormat` (`TexDlJson.h:19`), con valor **1.7.10**. Los packs 1.6.x y 1.7.x son `pack_format` 1,
  con la misma estructura `assets/minecraft/textures/{blocks,items}` que convierte `TexDlConvert`, y Java 1.6.4 los
  carga.
- Causa 2: Modrinth da **1480** packs para 1.6.4, casi todos multiversión. El juego pasaba 10 páginas de 100 (de
  ahí el "1000") y luego comprobaba uno por uno.
- Script `scripts/port164/hacer_cache_modrinth.py`. Usa solo la API pública con User-Agent `OptiCraft-pack-index`,
  sin datos personales. Hace la misma búsqueda y la misma verificación que el juego, con las mismas reglas
  (`splitVersion`, versión más nueva con su fichero primario, ≥1.13 = moderno).
  - Lo generado: `ClassicXboxLoader/.../OptiCraft/1.6.4/texturepacks/.modrinth-1.6.4.txt`, con 1480 packs, **37
    utilizables** y 0 sin respuesta. Tiene el formato exacto del juego, `projectId 0|1`, una línea por pack.
  - Arriba lleva la línea `# opticraft-index complete`. El lector de siempre la ignora, porque `#` no lleva número
    detrás. Si alguna consulta falla, el script no escribe esa línea.
- "Que use primero el txt": `GuiTexturePackDownload.cpp:287` (`readPcIndex`) y `:748`. Si existe el txt completo,
  la pestaña 0 no busca ni verifica: pide a Modrinth la búsqueda filtrada por `project_id` de los marcados con 1.
  Son 40 por petición, así que hoy basta **una sola** petición, con el mismo formato de respuesta, autor y
  descargas. Probado desde el PC: los 37 ids caben en una URL de 1229 caracteres y Modrinth devuelve 37 resultados.
  Si no hay txt, el juego hace lo de antes.
- `packDir()` en Xbox es `D:\texturepacks`, la carpeta de la versión. Es decir,
  `F:\Games\OptiCraft\1.6.4\texturepacks\`, **no** la compartida.

## 3. Alfombra en la mano
- He comparado con Java 1.6.4: `RenderBlocks.renderBlockAsItem` tipo 0, `BlockCarpet.setBlockBoundsForItemRender`
  = 1/16 abajo, e `ItemRenderer` con las mismas traslaciones. **El port ya hacía exactamente lo mismo que Java.**
- Con la transformación de primera persona, esa lámina queda por debajo del borde inferior de la pantalla. Java
  1.6.4 y la LCE TU19 (`WoolCarpetTile`) también dejan la mano "vacía", así que copiar Java no lo arregla.
- Arreglo: `ItemRenderer.cpp:695`. **Solo en primera persona**, la alfombra se sube 15/16 hasta donde se dibuja la
  cara de arriba de un bloque en la mano. El inventario, el suelo y la tercera persona siguen como en Java.
  **Sin probar en consola.**

## 4. Carbón vegetal con el mismo icono que el carbón
- He mirado `mcp-diff`. En **Java 1.2.5 y 1.5.2 el carbón vegetal usa el mismo icono que el carbón**: `ItemCoal`
  no tiene `getIconFromDamage` y no existe `charcoal.png` en `src152/textures/items`. El icono propio `charcoal`
  llega en la **1.6.4** (`src164/ItemCoal.java`: `registerIcon("charcoal")`).
- Por fidelidad a cada versión **solo se ha cambiado la 1.6.4**:
  - `ItemCoal.h:17` / `ItemCoal.cpp:19` (`CHARCOAL_ICON` = 189, una celda vacía de `gui/items.png`).
  - El icono lo mete `scripts/port164/add_charcoal_icon.py` en el `items.png` del data dir y del pak.
  - `TexDlTables.h:274`: `charcoal.png` va a la 189 en los packs 1.6. La 189 ya estaba en `kNew152Items`, así que
    los packs viejos conservan el del juego.
- **wt-xbox-igualada (1.5.2): sin tocar, sin commit y sin merge**, porque en Java 1.5.2 es igual que el carbón. Si
  el usuario lo quiere distinto también en la 1.5.2, aunque Java no lo haga, es poco trabajo:
  - se copia el mismo `getIconFromDamage`;
  - se añade el PNG al `items.png` del pak de la 1.5.2.
- 1.2.5 (`wt-opti30`): pasa lo mismo (mismo icono que el carbón), y también es lo de Java 1.2.5. No lo he tocado.
- El bloque de carbón con carbón vegetal no se puede hacer, igual que en Java (la receta pide carbón con daño 0).

## 5. Traducciones en todos los idiomas
- El juego carga `en_US` y encima el idioma elegido, desde `/lang/<code>.lang` (pak primero y luego data dir). Una
  clave que falta en un idioma cae a `en_US` (`StringTranslate.cpp:166-218`).
- Script `scripts/port164/merge_lang_164.py`:
  - El conjunto de claves es el `en_US.lang` de Java 1.6.4 (`mcp-diff/src164`, 1362 claves).
  - Los valores de los otros idiomas salen de los objetos de assets de Mojang del índice local 1.7.10
    (`Downloads/xeolauncher/assets`). El jar de 1.6.4 solo trae `en_US`; el resto de idiomas venía por el índice de
    assets. Las claves más nuevas que 1.6.4 se ignoran.
  - **Nunca se pisa una clave que ya exista**, así que las de OptiCraft y los mods siguen. Lo que falta se añade al
    final, bajo una línea de comentario. Volver a ejecutarlo no añade nada.
  - Entran todas las que faltaban, no solo los bloques: `commands.playsound.*`, `commands.spreadplayers.*`,
    `commands.generic.boolean.invalid`, caballo, rienda y etiqueta, `attribute.*`, `potion.healthBoost`/`absorption`,
    `resourcePack.*`, etc.
  - En total son **6140 líneas en 57 idiomas** (en_US +147; la mayoría +95..118). `ky_KG` y `nb_NO` no tienen
    fichero de Mojang y usan `en_US`.
- Aplicado a `wt-164/build/port164-data/assets/lang` y al pak de la 1.6.4.
- Quitados los nombres en/es escritos a mano: `Blocks164::translatedName` y sus dos usos en `StringTranslate.cpp`.

### Pak de la 1.6.4 rehecho (lanzador)
- Respaldo: `buzon-xbox/respaldo-paks/20261215-164-203/assets-164-antes-203.pak`, md5
  `9819c804272a8522ad376d05093aa372` (está en `MD5.txt`).
- Cómo se ha hecho:
  1. Desempaquetar el pak del lanzador.
  2. `merge_lang_164.py` sobre `assets/lang`.
  3. `add_charcoal_icon.py` sobre `assets/gui/items.png`.
  4. Volver a empaquetar con `pak_tool_gui.pack_folder`.
- Nuevo `OptiCraft/1.6.4/assets.pak`: md5 `1eb633c605a3194494b7544c607fcc5c`, 154 402 560 B.
- Comprobación:
  - las mismas 2514 entradas, con los mismos nombres que antes;
  - **ChocoCraft: 139 entradas**, igual que antes;
  - `assets/blocks164.png` sigue dentro.

## Qué subir a la Xbox (`F:\Games\OptiCraft\1.6.4\`)
1. `OptiCraft.xbe`, `OptiCraft_720p.xbe`, `OptiCraft_exp.xbe` y `OptiCraft_exp_720p.xbe` (ya en el lanzador).
2. `assets.pak` (nuevo, md5 `1eb633c6…`).
3. `texturepacks\.modrinth-1.6.4.txt`. Pisa el que haya hecho la consola, que estará a medias.
4. Si no se subió ya: `data\assets\blocks164.png` (informe 201). Ahora también va dentro del pak.

Nada de la 1.5.2.

## Pendiente
- Nada probado en xemu ni en consola. Hay que probar:
  - un mundo 1.5.2 con terracota, paja o bloque de carbón NF, que al cargarlo en la 1.6.4 deben salir como Java;
  - un cofre con esos ítems;
  - el horno: arcilla teñida → esmaltada del mismo color, en un mundo NF;
  - la alfombra en mano;
  - el icono del carbón vegetal;
  - los nombres en varios idiomas;
  - la pestaña 0 de packs con el txt.
- Los bloques del mundo que llegan por la red de un servidor OptiCraft 1.5.2 con ids NF por el protocolo nativo
  (no `.ocproto` ni pre-Flattening) **no** se convierten. No hay un sitio único y barato para hacerlo; con
  servidores vanilla no pasa.
- `TexDlTables.h` dice "generado, no editar". La línea de `charcoal.png` está añadida a mano con comentario. Si se
  regenera la tabla, hay que volver a meterla (y en `texturas/convertir_pack.py` del PC, que no he tocado).
- Packs con versión 1.8 o posterior siguen fuera (límite 1.7.10). Se puede subir `kNewestOldFormat`, y el mismo valor
  en el script, si se ve que convierten bien.
- Cuando cambie la lista de Modrinth, hay que volver a pasar `hacer_cache_modrinth.py` y subir el txt.
- Punto 4 en la 1.5.2: decisión del usuario (ver arriba).
