# 207 — 1.6.4 FASE 6: mundo (generación y estructuras)

Plan: 196-PLAN-1.6.4.md punto 6 + reglas del usuario. Árbol wt-164 (port164 = a663412c o posterior).
agy hará la fase 5 (mobs/pociones, encargo 205) en wt-agy-164: no tocar zombis/arañas/bruja (entidad)/pociones/HUD.
Ya hecho por la parte B de caballos: caballos en llanuras, sillas/armaduras en cofres, tabla ponderada de mazmorras
(la etiqueta la añadió 206).

- Comparar clase a clase con Java 1.6.4 (mcp-diff/src164 vs src152): ComponentScatteredFeaturePieces (casa de bruja,
  templos), MapGenScatteredFeature (bruja spawnea en la cabaña), MapGenStructureData/MapGenStructureIO (guardado de
  estructuras en data/*.dat como Java), mazmorras, aldeas, fortalezas, minas, y cualquier cambio de ChunkProvider*,
  BiomeGen*, WorldGen* entre 1.5.2 y 1.6.4.
- ⚠ Una semilla debe dar el MISMO terreno que Java 1.6.4 (y lo ya generado de mundos 1.5.2 no cambia). Nunca
  /fp:fast. Si hay forma barata de comprobarlo (p. ej. comparar alturas/bloques de unos chunks con un volcado de Java
  1.6.4 hecho en el PC con el jar de mcp-diff/mc164-named.jar o el servidor), hazlo y apunta el resultado.
- Memoria 64 MB: las estructuras guardadas no deben cargar todo en RAM; seguir el diseño de Java pero acotado.
- Lo que haya en NewFeatures duplicado con esto: gana Java 1.6.4 sin romper mundos.

Reglas de siempre (BUILD.lock, bx164.ps1 ambos presets, git add por fichero, comentarios con el porqué,
sin xemu/servidores del usuario/FTP/push). Informe 207-INFORME.md en español.
