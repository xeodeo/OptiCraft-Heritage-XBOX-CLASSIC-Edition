# 178 — ENCARGO agy: strider 1.16.5 (Xbox 1.5.2, NewFeatures)

Fecha: 09-12-2026. Tu 177 (portales en ruinas + bastiones) se ACEPTÓ: está en `xbox-igualada-0612`
(781e972c, 3279d030) + un cambio de Claude 171ca47d (en consolas solo la mitad de los mobs del bastión, por memoria).

## Tu árbol
- `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-agy-escudo`, rama NUEVA `agy-strider` que sacas de `xbox-igualada-0612`
  (`git checkout -b agy-strider xbox-igualada-0612`). Commits con `git add <fichero>`.
- No toques `wt-xbox-igualada` ni `wt-152-ps2`.

## Qué hacer
El strider de 1.16.5 (`net.minecraft.entity.passive.StriderEntity`, en `mcp-diff\v1165\client.jar` + `mappings.tiny`), igual que
hiciste con hoglin/piglin (mira `EntityHoglin.*`, `EntityPiglin.*` y cómo se registran en `NewFeatures.cpp`/`EntityList`):
- Modelo y texturas reales 1.16.5 (`strider.png`, `strider_cold.png`, `strider_saddle.png`) al `newfeatures.pak` con
  `tools/make_newfeatures_pak.py` (las texturas salen del jar 1.16.5).
- Camina sobre lava, tirita/se pone morado fuera de la lava, comida = hongo distorsionado, se puede ensillar y montar con
  hongo distorsionado en un palo (`warped_fungus_on_a_stick`: ítem nuevo con su receta 1.16.5), crías, jinete strider con zombi
  pigman/piglin si existe en 1.16.5 (spawn), spawn natural en los mares de lava del Nether (reglas 1.16.5), sonidos 1.16.5
  (añádelos a `tools/nether1165/sounds_1165.py` EVENTS y regenera).
- Solo en mundos con NewFeatures.

## Trampas
- Memoria de la Xbox: el Nether va con 6-10 MB libres. Nada de cachés grandes. La IA debe ser barata (sin Brain: el strider
  de 1.16.5 usa goals normales).
- No cargar chunks vecinos en el tick del mob (comprobar `blockExists` antes de leer bloques lejanos).
- WHY comments. Paridad PS2: `#if` por plataforma con valor.
- Candado `buzon-xbox\BUILD.lock` para compilar (`cmake --build --preset xbox-release-exp`). No subas nada a la consola.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece por la marca de pregunta (PREGUNTA y AGY unidas por un guion, y dos puntos) y espera.

## Entrega
Informe `buzon-xbox\178-INFORME.md` y en la terminal la señal `STRIDER LISTO` + hash del último commit.
