# 215 — Cielo negro en servidores (subagente Claude, 17-12)

## Causa (encontrada y reproducida)
- El cliente de multijugador no se enteraba de que el mundo era **superplano**.
- `WorldClient` copia el tipo de mundo que manda el servidor (Packet1Login/Packet9Respawn) a `worldInfo`, pero
  **después** de que el constructor de `World` haya llamado a `worldProvider->registerWorld()`. El provider se
  quedaba con DEFAULT.
- Con DEFAULT en un mundo plano:
  - niebla de vacío `Y * 1/32`: a Y=4-5 la niebla se multiplica por 0,016, o sea negra;
  - horizonte en 64: se dibuja la mitad oscura del cielo (estás "por debajo del mar");
  - partículas de vacío.
- Con las distancias cortas de la consola todo el cielo es niebla, así que **cielo negro a mediodía**.
- En Java no pasa porque `WorldClient` pasa los `WorldSettings` al constructor de `World` y el provider ya ve FLAT.
- Afecta a todos los servidores planos: el nativo 1.6.4 y los traductores. El cielo negro del 214 en 1.10/1.11 era
  esto: aquellos servidores eran planos, y en la captura del 1.7 del 214 también sale negro.
- El servidor 1.6.4 del usuario estuvo con `world_flat` (FLAT) todo el 16-12 hasta las 21:00. Ahí se vio el cielo
  negro.

## Arreglo
- En `WorldClient(queue, settings, ...)`: si el tipo de mundo del provider no coincide con el del servidor, borra el
  `worldChunkMgr` y vuelve a llamar a `registerWorld`.
- Así quedan bien la niebla, el horizonte, el color del cielo y la fuente de biomas plana.
- Comentario WHY en el código.

## Commits (sin push ni FTP)
- 1.6.4 `wt-164` (port164): `c138fce2`
- 1.5.2 `wt-xbox-igualada` (xbox-igualada-0612): `df9f9ad8`
- 1.2.5 `wt-opti30` (opti30-erluza): `3d328ef7`
- El mismo cambio en las tres, porque el código era idéntico.
- Compilan exp + normal en las tres (exit 0). Las XBE quedaron en el lanzador (lo hace el preset).

## Pruebas (xemu propio, servidores propios en 25590/25592, ya borrados)
- **1.6.4 plano, time 6000**
  - Antes: cielo negro con bandas y partículas (`215-capturas/antes-164-superplano.png`).
  - Después: cielo azul (`despues-164-superplano.png`).
  - Lluvia en plano, bien.
- **1.2.5 plano** (build autotest de wt-opti30): cielo azul (`despues-125-superplano.png`).
- **1.5.2**: compilada, pero no la he probado en xemu (no hay build autotest montada en wt-xbox-igualada). El código es
  el mismo.
- **1.6.4 normal** (copia de `mundo-usuario`): cielo y nubes bien, mirando en todas direcciones, en la costa y junto a
  colinas.

## Lo que queda
- **Nubes negras en algunos ángulos con mundo normal en servidor: NO reproducido.**
  - Probé en una copia del mundo del usuario (semilla 314), girando la cámara, de día, con y sin lluvia.
  - Sale bien con el arreglo del 211 (`598c3d9b`).
  - En un servidor plano (como estaba el del usuario el 16-12) las nubes no se ven: quedan más allá de la niebla de
    nubes. Lo negro era el cielo y la banda inferior, que con esto ya se arregla.
  - Si vuelve a pasar en `mundo-usuario`, hace falta una foto y la posición (`xbox.player` del log).
- **Pequeña diferencia con Java (no tocada)**: `renderSky` usa `getSeaLevel()` (64, plano 4) como horizonte; Java usa
  `getHorizon()` (63, plano 0). Solo cambia algo con el ojo entre 63 y 64.
- **livepad**: después de `hold`, a veces xemu se queda parado en el gdbstub. Se arregla mandando otro `$c`
  (`scratchpad/215/cont.py`). Puede que sea lo que en el 211 parecía un corte de red (`wsa=10054`).
- **Tarjetas**: `164-superflat-mp` debería pasar a por_probar en las 3 versiones. `todas-nubes-negras` sigue
  pendiente de que el usuario lo confirme en la consola.

## Limpieza
- `wt-164/bin/xbox-autotest/iso/autoconnect.txt` devuelto a `10.0.2.2 25574 78`.
- El de `wt-opti30` devuelto a `10.0.2.2 25566 340`.
- Mis servidores parados y sus carpetas borradas. Mi xemu cerrado. BUILD.lock quitado.
- No toqué los servidores del usuario (:25569/:25574).
