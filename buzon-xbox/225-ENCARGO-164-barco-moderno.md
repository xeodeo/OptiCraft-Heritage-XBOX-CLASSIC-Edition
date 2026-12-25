# 225 — Barco moderno (1.9-1.13) en la 1.6.4 (25-12-2026)

Pedido del usuario: "el barco cambió como en la 1.13, quiero ese tipo de barco que deja montar mobs". Va en la
1.6.4 (`wt-164`, rama `port164`, HEAD 167ac7ab). Carga antes la skill `opticraft` (o lee
`C:\Users\xeodeo\.claude\skills\opticraft\SKILL.md`) y `buzon-xbox/196-PLAN-1.6.4.md` (reglas de la 1.6.4).

## Qué tiene que hacer el barco (como Java 1.9+/1.13)
1. **Dos asientos**: el que conduce delante y otro detrás. El 2º puede ser el jugador 2 en pantalla dividida o un mob.
2. **Recoge mobs**: al chocar con un mob que quepa (no jugadores, no acuáticos, no los que ya montan) lo sienta en el
   barco, como Java. Al bajar el jugador, el mob se queda. Romper el barco o "bajar" con el jugador suelta a quien toque.
   Correa y barco: si Java lo permite en esa versión, igual.
3. **Control moderno**: adelante/atrás con remos (atrás sí retrocede), izquierda/derecha GIRA el barco (no sigue la
   cámara). Remos visibles y animados en el modelo. Velocidades, fricción, hielo y la flotación de Java.
4. **No se rompe al chocar** contra la orilla a velocidad (Java 1.9+). Se rompe a golpes y suelta el objeto barco.
5. Mobs y jugador sentados más bajos (posición de pasajero de Java), cámara bien.

## Referencias (portar, no inventar)
- Java 1.16.5 descompilado: `mcp-diff/src1165*` (BoatEntity / EntityBoat, su renderer y modelo con remos). Es la
  fuente de verdad para la física y los asientos.
- LCE Wii U Reborn 1.13 (C++): `lce-wiiu-reborn/source/game/core/Boat.cpp`, `client/render/BoatModel.cpp`,
  `BoatRenderer.cpp`, `item/BoatItem.cpp`, `entity/ai/FollowBoatGoal.cpp`.
- Nuestro barco actual: `src/net/minecraft/src/EntityBoat.cpp` (tocado el 24-12: fb899580 control 1.6.4 y ec7fbce3
  interpolación en servidor; léelos).
- Texturas: si hace falta la textura de barco moderna (con remos), sacarla de recursos permitidos
  (`Downloads\minecraft` LCE, sin modificarla) y meterla en el data dir/pak de la 1.6.4; mira
  `buzon-xbox/139-FLUJO-ASSETS-PAK-Y-LOGOS.md`. Si no hay, los remos con la textura de madera actual.

## Lo que NO se puede romper
- **Multijugador**: un servidor 1.6.4 solo admite un jinete (Packet39 attach). En servidor el barco tiene que seguir
  funcionando como hoy (montar, moverse sin temblar). Con servidores modernos por traductor (1.9+: lista de pasajeros),
  si es fácil, que se vea el pasajero; si no, que no rompa nada. Los caballos en servidores modernos están PROBADOS
  BIEN: no tocar su camino.
- **Partidas guardadas**: barcos ya guardados cargan; nada de ids nuevos que choquen con NewFeatures (516..923).
- Mismo terreno para cada semilla (nunca /fp:fast). Nada de SSE2 nuevo en la Xbox (x87).
- No tocar `BlockFlowing.cpp` (acabo de cambiar la lava, 167ac7ab).

## Compilar y probar
- Candado `buzon-xbox/BUILD.lock` mientras compilas o usas xemu (bórralo al acabar).
- Script: `buzon-xbox/scripts-claude/compilar/` (LEEME.md; `bx164.ps1` compila exp y normal). No subas a la Xbox
  ni toques el lanzador: eso lo hago yo.
- Si puedes, prueba en xemu (skill opticraft, capturas con autopilot): barco con un cerdo dentro, girar, retroceder.
  NUNCA cierres un xemu que no hayas abierto tú.
- Commits pequeños por parte (física/control, asientos+mobs, modelo con remos), `git add` por fichero, mensaje en
  inglés con el porqué y `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. No hagas push.
- Comentarios WHY en el código (origen Java 1.16.5/LCE, por qué la guarda de multijugador).

## Entrega
Informe en `buzon-xbox/225-INFORME-barco-moderno.md`: qué hiciste, commits, qué probaste y qué no, y lo que quede
para multijugador moderno. Corto y en español.
