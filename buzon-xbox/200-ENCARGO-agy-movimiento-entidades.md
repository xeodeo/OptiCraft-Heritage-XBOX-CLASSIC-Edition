# 200 — ENCARGO agy (PRIORIDAD, antes de seguir con el 199): movimiento y golpes de entidades en servidores 1.13–26.x

Árbol `wt-agy-escudo`. Guarda lo que lleves del 199 (commit en agy-red61-faseB o `git stash`, lo que prefieras; apúntalo
en el informe), y crea la rama **agy-movimiento** desde `e6df4bfa` (xbox-igualada-0612: tu 198 + chat + gamemode/abilities
+ columnas aparcadas de Claude). Luego vuelves al 199 rebasando sobre lo que salga de aquí.
Mismas reglas: BUILD.lock, no tocar servidores del usuario (:25569 :25570 :25571), un Java a la vez.

## Estado medido (usuario 15-12, Xbox real, 1.20.1)
"no puedo hacerles daño, o se lo hago pero se demora mucho". Causa (Claude, leyendo ModernJavaAdapter.cpp): el adaptador
moderno NO traduce NINGÚN paquete de movimiento ni de estado de entidades. Solo hay AddEntity/AddMob/SetEntityData/
RemoveEntities. Las criaturas se quedan congeladas donde aparecieron; el golpe sí llega al servidor, pero el cliente no ve
ni el empujón ni el daño ni la muerte hasta que desaparecen.

## Qué traducir (clientbound, ids por protocolo 393..777 como hizo Claude en `gameEventIdsForProto`, de minecraft-data
## protocol.json y de 193-datos/26.x/generated/reports/packets.json)
- move_entity_pos / move_entity_pos_rot / move_entity_rot (delta short /4096 en 1.14+, /128 en 1.13? compruébalo) → Packet31/32/33
  (bytes /32). Lleva la posición absoluta por entidad (como hace Java) y si el delta no cabe en un byte emite Packet34.
- teleport_entity (y en 1.21.2+ entity_position_sync / el teleport nuevo) → Packet34.
- rotate_head → Packet35.
- set_entity_motion → Packet28 (velocidad, mismas unidades 1/8000).
- entity_event (status 2 hurt, 3 death, 6/7 taming, 10 eating, etc.) → Packet38; y en 1.19.4+ hurt_animation / damage_event
  → Packet38 status 2 (destello rojo + sonido).
- animate (swing 0, hurt 1, crit 4/5) → Packet18.
- set_equipment → Packet5 (mano + armadura; ítems con table_.mapItem como en el resto).
- set_passengers / set_entity_link (montar) si es sencillo; si no, apúntalo.
- Lo mismo para los JUGADORES (otros jugadores también estaban congelados).
Las entidades con kind Skip no se mandan; las Item/ExpOrb diferidas deben recibir el movimiento cuando ya existan.

## Aceptación (xemu, tu copia 1.20.1 :25572 y 26.2 :25568)
Mobs andando con suavidad, girando la cabeza; al pegar: destello rojo, empujón, sonido, muerte con animación;
ítems tirados caen y se mueven; un bot/segundo jugador se mueve y pega. Fotos/vídeo antes/después.
freeKB, nan/X87, watchdog. Mide coste por paquete (hay muchos: 20 por segundo por mob).

## Informe y señal
`buzon-xbox\200-INFORME.md`. Señal: MOVER y LISTO seguidas del commit (palabra espacio palabra espacio commit).
Paridad: qué llevar a PS2 1.5.2 y a 1.2.5 (wt-opti30, formato 29).

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Línea que empiece por la marca PREGUNTA y AGY unidas por un guion, y dos puntos; espera en el prompt.
