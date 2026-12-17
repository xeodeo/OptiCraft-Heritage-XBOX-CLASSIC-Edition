# 210 — Auditoría 1.6.4 frente a Java 1.6.4, clase por clase (subagente de Claude)

## Para qué
El usuario quiere saber qué le falta a la 1.6.4 frente a Java 1.6.4. Lista FIABLE de lo que falta o se comporta
distinto. NO implementes nada: solo audita y escribe el informe. Mismo método que la auditoría 1.5.2
(`buzon-xbox/187-ENCARGO-agy-auditoria-152.md` y su informe `187-INFORME-auditoria-152.md`: léelos para el formato).

## Árbol
- `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-164` (rama port164). Solo lectura, no hace falta compilar.
- Java 1.6.4: `mcp-diff\src164` (y `mcp-diff\cambiadas164`, `solo164`, `solo152v164` para ver lo cambiado/nuevo
  frente a 1.5.2). Java 1.5.2 en `mcp-diff\src152` por si hace falta comparar.
- Nuestro código: `src\net\minecraft\src` (+ `src\mods`, `commands\`, `protocol\`, `legacy\`).

## Lo ya sabido (no lo repitas como hallazgo)
- Lo que la 187 ya dio como "a propósito" (servidor dedicado, Realms, demo, snooper, LAN, Rcon, Ban*, una
  dimensión cargada a la vez).
- Hecho en 1.6.4 (informes 201-209 y 205 en buzon-xbox): atributos, bloques nuevos, caballos, correas/etiquetas,
  mobs/pociones/absorción, mundo/estructuras (verificado con semillas), comandos /playsound /spreadplayers, red 78,
  packs (lector de packs 1.6 sobre nuestro motor, a propósito no el gestor de recursos de Java), HUD e idiomas.
  Revisa igualmente si algo de eso quedó a medias (los informes listan lo que "se deja").
- Pendiente conocido: traductores 1.8-1.21 siguen en protocolo 61 y no traducen caballos (tarjeta 164-f9c).
- Si una tarjeta de `buzon-xbox\estado\164-*.json` está en "probado", no la listes salvo diferencia clara en el código.

## Qué auditar (prioriza lo jugable)
1. Bloques y su comportamiento (todos los Block*.java de 1.6.4, sobre todo los cambiados en 1.6).
2. Ítems, recetas y hornos (tablas completas, no solo que exista la clase).
3. Mobs: IA, atributos, drops, sonidos, spawn por bioma; aldeanos y comercio 1.6.4.
4. Generación y estructuras (y botín).
5. Mecánicas: encantamientos, pociones, logros/estadísticas, comandos 1.6.4 (todos), scoreboard/equipos, gamerules,
   hambre/XP, redstone, daño/combate con atributos.
6. Interfaz: pantallas nuevas o cambiadas en 1.6.4, en las dos interfaces (Java y Legacy).
7. Red 78: paquetes de Java 1.6.4 que no leemos o leemos distinto.
8. Sonidos: nombres de sonido 1.6 que se piden y no existen en el pak 1.6.4.

Para cada hallazgo: qué es, fichero Java:línea, nuestro fichero:línea (o "no existe"), gravedad (rompe / visible / menor).

## Método
- No te fíes de nombres: abre ambos lados. Para recetas, drops y comercio compara tablas.
- Puedes usar scripts propios (en el scratchpad `C:\Users\xeodeo\AppData\Local\Temp\claude\s\931063037882\scratchpad`)
  para listar clases que faltan o comparar tablas.

## Informe
`buzon-xbox\210-INFORME-auditoria-164.md` en español: resumen arriba (N graves / visibles / menores), lista por
secciones y al final una propuesta de orden para arreglar (en tandas).
