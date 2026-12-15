# Encargo 191 (agy) — Wither con menos tirones (Xbox 1.5.2)

## Para qué
Última falta jugable de la 1.5.2 (tarjeta 152-wither-tirones): pelear contra el Wither da tirones en la Xbox.
Idea apuntada: limitar búsquedas de camino y recalcular la luz de la explosión una sola vez.

## Árbol
`wt-agy-escudo`, rama `agy-wither-tirones` (desde 2827de0b). BUILD.lock, cp850, normal+exp. `git add <fichero>`.

## Qué
1. Medir primero: añade log `MC_LOG_WARN("wither", ...)` (solo `MC_LOG_LEVEL > 0`) con el coste de: tick del Wither
   (EntityWither), sus calaveras (EntityWitherSkull), explosiones (Explosion::doExplosionA/B: bloques, luz,
   partículas, entidades afectadas), pathfinding de mobs cercanos, y generación de esqueletos wither si aplica.
2. Arreglar lo caro SIN cambiar el comportamiento de Java (mismos bloques destruidos, mismo daño, misma IA):
   p. ej. actualizar la luz de los bloques rotos en lote al final de la explosión, limitar partículas en consola,
   cachear búsquedas de objetivo por tick, no reconstruir mallas de chunk varias veces en el mismo tick.
3. Igual que el resto: comentarios WHY citando Java 1.5.2, guardas de plataforma solo donde haga falta.

## Aceptación
Compila normal+exp. En el informe: qué era caro (con números de tu medición en xemu o razonados del código) y qué
cambiaste. Cómo lo pruebo en consola (invocar el Wither: 4 bloques de arena de almas en T + 3 calaveras de esqueleto wither).

## Informe y señal
`buzon-xbox\191-INFORME.md`. Al acabar escribe en tu terminal: WITHER LISTO <hash>

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece con la marca de preguntas (PREGUNTA y AGY unidas por un guion, y dos puntos), y espera.

## NOTA DE CLAUDE (14-12 15:40)
agy se quedó SIN CUOTA tras commitear 5a1fa524 (4 commits: medición, luz en lote de explosiones/Wither, menos
partículas, menos repath/escaneos). Revisado por encima, compilado por Claude (normal+exp OK), fast-forward en
xbox-igualada y subiendo. Sin informe 191. Si el usuario ve luz rara tras explosiones -> sospechar 2c572ba8 (Chunk.cpp).
