# 204 — 1.6.4 FASE 3: caballos, burros y mulas

Plan: 196-PLAN-1.6.4.md punto 3 + reglas del usuario (al final del plan). Árbol `wt-164` (port164).
DEPENDE de la fase 1 (agy, encargo 202: EntityLivingBase + atributos). Se hace en DOS partes:

## Parte A (ya, sin esperar a la fase 1): todo lo que no es la entidad
- ModelHorse (Java 1.6.4 ModelHorse: todas las piezas, silla, armadura, cofres del burro, orejas de mula, animación
  de cola/cabeza/patas, encabritarse, comer), RenderHorse (texturas en capas como Java: base + marcas + armadura;
  cachea la textura combinada por combinación, que en 64 MB no se puede crear una por caballo).
- Texturas de `mcp-diff/src164/assets/minecraft/textures/entity/horse/` al data dir de la 1.6.4 y al pak 1.6.4
  (respaldo + MD5 en respaldo-paks/<fecha>-164; comprobar ChocoCraft y blocks164.png tras regenerar).
- Ítems: silla ya existe; armaduras de caballo (hierro 417, oro 418, diamante 419 en 1.6.4), con icono y nombre en
  todos los idiomas (.lang 1.6.4). Huevos de generar caballo (id de entidad 100).
- Sonidos de caballo/burro (mob.horse.*) en el formato que usa la Xbox (mirar cómo están los demás sonidos).
- Interfaz de inventario del caballo en las DOS interfaces: Java (GuiScreenHorseInventory) y Legacy
  (`lce-tu19/.../IUIScene_HorseInventoryMenu`, `UIControl_MinecraftHorse`): silla, armadura, cofre de burro.
  ContainerHorseInventory.
## Parte B (tras integrar la fase 1): EntityHorse
- EntityHorse completo como Java 1.6.4 (tipos 0-4, variantes, domar, montar, saltar con carga, velocidad/salto/vida
  por atributos, cría y herencia, mulas, comer, cofre del burro, guardado NBT, aparecer en llanuras en la generación y
  en SpawnerAnimals), controles con mando (saltar = mantener A y soltar), barra de salto y vida de la montura en el
  HUD (fase 7, en las dos interfaces).
- Si NewFeatures tiene algo de caballos, sacarlo de NewFeatures (regla del usuario).

Reglas: comentarios con el porqué, nada de /fp:fast, BUILD.lock, sin xemu/servidores/FTP/push si eres subagente.
Informe `204-INFORME.md`.
