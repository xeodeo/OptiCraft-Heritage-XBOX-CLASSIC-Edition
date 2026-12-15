# 201 — 1.6.4 FASE 2: bloques nuevos de la 1.6.4 (subagente de Claude)

Plan general: `buzon-xbox/196-PLAN-1.6.4.md` (punto 2). Fase 0 hecha por Claude: rama `port164`, worktree
`wt-164` (desde e6df4bfa de xbox-igualada-0612), textos "1.6.4", title id 0xFFFF4F46 (partidas propias),
script de compilación `C:\Users\xeodeo\AppData\Local\Temp\claude\s\931063037882\scratchpad\bx164.ps1`.

## Qué hacer (solo en `wt-164`, rama `port164`; NO tocar otros worktrees ni wt-152-codex/port152-data)
Bloques de Java 1.6.4 con SUS ids, igual que Java (fuente: `mcp-diff/src164/net/minecraft/src/` — BlockHay,
BlockCarpet, BlockColored, Block.java registro, ItemCloth/ItemMultiTextureTile, CraftingManager, RecipesDyes…;
compara con `mcp-diff/src152` para ver solo lo nuevo):
- 159 arcilla teñida (16 colores por metadata, `hardened_clay_stained_*`)
- 170 bala de paja (pilar con rotación por metadata 0/4/8 como los troncos; caída con menos daño NO existe en 1.6.4)
- 171 alfombra (16 colores, 1/16 de alto, texturas de la lana; se rompe sin soporte)
- 172 arcilla endurecida (`hardened_clay`)
- 173 bloque de carbón (`coal_block`; combustible 16000 en el horno como en 1.6.4)
- Sus ítems (con metadata/nombres por color, traducciones en/es), recetas 1.6.4 (paja 9 trigo y vuelta, alfombra
  2 lanas -> 3, carbón 9 y vuelta, arcilla endurecida = fundir bloque de arcilla, teñida = 8 endurecida + tinte),
  y en el inventario creativo (pestaña de bloques/decoración como Java; el creativo NO se rediseña, solo añadir).
- Que la generación del mundo NO cambie (la 1.6.4 genera arcilla endurecida en mesas? NO: eso es 1.7. No añadir
  nada al generador).
- Ojo: NewFeatures (ids 516..923) ya tiene coal_block, hay_block, terracotas. NO mover ni borrar sus ids (hay mundos
  guardados). Deja los de NewFeatures como están; anótalo en el informe como pendiente (mapear a los ids Java).

## Texturas
Primero entiende cómo la 1.5.2 carga iconos de bloque (`Texture152Atlas.h`, `TEX152_BLOCK_ICON`, cómo se
construye el atlas y desde qué carpeta/pak; el runtime prioriza `assets.pak` sobre `data/`). Saca las PNG de
`mcp-diff/src164/assets/minecraft/textures/blocks/` (nombres 1.6.4) y ponlas donde la 1.6.4 las lea SIN tocar el
data dir compartido de la 1.5.2 (`wt-152-codex/build/xbox-release/port152-data`): crea un data dir propio de la
1.6.4 (p. ej. `wt-164/build/port164-data`, copia del de 1.5.2 + lo nuevo) y apunta los presets de wt-164 ahí
(`-DXBOX_DATA_DIR`, ya configurados en `wt-164/build/xbox-release*`). Si hace falta regenerar un assets.pak,
genera el de la 1.6.4 en `C:/Users/xeodeo/Downloads/ClassicXboxLoader/downloads/OptiCraft_extracted/OptiCraft/1.6.4/assets.pak`
(guarda antes una copia con MD5 en `buzon-xbox/respaldo-paks/<fecha>-164/`; ver buzon-xbox/139-FLUJO-ASSETS-PAK-Y-LOGOS.md).

## Reglas
- Comentarios en el código explicando el PORQUÉ (origen Java 1.6.4, decisiones). Nada de /fp:fast.
- Compilar SOLO con el candado: si existe `buzon-xbox/BUILD.lock`, espera; si no, escríbelo ("subagente 201 build"),
  ejecuta `powershell -File <bx164.ps1>` (normal + exp) y bórralo al acabar. NO arranques xemu ni subas nada por FTP
  (eso lo hace Claude). No toques servidores.
- Commits en port164 con `git add <ficheros>` (nunca -a), mensaje en inglés con el porqué, terminando con la línea
  `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Guardado: el NBT de los bloques nuevos es el normal (id+meta), nada especial.

## Entrega
`buzon-xbox/201-INFORME.md`: qué se hizo (fichero:línea), commits, texturas y de dónde, compilación (exit de los
dos presets), y lo pendiente (NewFeatures duplicados, red/traductores para servidores 1.6.4 = fase 9).
