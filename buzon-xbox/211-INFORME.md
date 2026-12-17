# 211 — fps con lluvia/nieve e inventario + nubes negras (subagente Claude, 16-12)

## 1. Qué decía de verdad el log de la consola (netlog.txt)
- **La caída a 30 fps "con lluvia"** (líneas 766034-768513) fue con el **inventario creativo abierto y lloviendo**.
  Creativo sin lluvia: 48-52 fps (frame de 20 ms, present 0). Creativo con lluvia: 30,0 fps, y en los picos
  `display` = 5-14 ms (Present esperando a la GPU).
- En esos picos `render=48ms` y las secciones solo suman unos 13 ms. Los 35 ms que faltan son el **dibujo de la
  pantalla**: la ranura `screen` existía pero nadie la rellenaba. `weather` sí medía bien: 0,4 ms de CPU. El coste de
  la lluvia no es CPU: es **relleno de GPU** (cada anillo de columnas añade más o menos una capa más a pantalla
  completa, con mezcla, a 720p) y aparece después como espera en la siguiente llamada que espera a la GPU.
- **Lloviendo sin menú** (800318-800718): 60 fps con present 0,3 ms, o sea sin margen.
- **El tramo de 37 fps de la línea 801570 no era lluvia**: weather=0,0, no se dibujaba lluvia. Eran los caballos
  zombi/esqueleto recién sacados con huevos (ent sube de 1,5 a 7,5 ms) más esperas sueltas de unos 30 ms.
- `sfx decode 30-35ms`: decodificar cada .ogg la primera vez (lluvia1-4, caballos zombi y esqueleto). Son tirones
  sueltos, una vez por fichero. No lo he tocado (ver Pendiente).

## 2. Qué he hecho (los mismos cambios en las tres ramas)
1. **Medir**
   - `screen` medido.
   - Subcontadores dentro del inventario: `bg` (oscurecido + textura), `items` (ítems de las casillas), `fg` (título,
     tooltip, cursor y el panel TMI) y `tabs` (pestañas del creativo).
   - Línea nueva cada 5 s:
     `xbox.frame per frame: particles weather clouds screen [bg items fg tabs]`.
   - **Sonda de GPU** `xbox.gpu probe`: en un frame vacía la GPU antes y después de la lluvia y de la pantalla, y da
     su coste real (CPU+GPU).
     - Solo funciona en builds con log (en las públicas está apagada).
     - Solo salta si llueve o hay una pantalla abierta: como mucho una vez cada 10 s y 40 veces por sesión.
     - Cada vez cuesta un tirón de un frame.
2. **Inventario/contenedor abierto** (inventario, creativo, cofre, horno, caballo...).
   - Detrás no se construyen chunks (unos 4 ms por frame; sigue al cerrar), ni partículas, ni la cortina de lluvia.
   - El cielo, el terreno, los mobs y las nubes se siguen viendo detrás del oscurecido.
   - En pantalla partida no se aplica.
3. **Lluvia/nieve**
   - Fuera la columna de la propia cámara. En Java sale NaN y nunca se dibuja; aquí era una lámina que pasaba por el
     ojo.
   - En Fancy a 720p, radio 4 en vez de 5 (480p sigue con 5).
   - En total, unos 20 % menos de relleno. Cálculo de capas medias a pantalla completa: radio 5 = 4,4; radio 4 = 3,6;
     Java radio 10 = 7,8.
4. **Nubes negras** (encargo extra)
   - **Causa**: en Xbox las nubes se funden con la niebla a partir de la distancia de render. El color de esa niebla
     se oscurece con la luz donde está la cámara (bajo un árbol, junto a una pared, en un hoyo), y con lluvia todavía
     más. Resultado: nubes casi negras según dónde estés.
   - Java no lo enseña porque a distancia Corta/Mínima no dibuja nubes.
   - **Arreglo**: las nubes se funden con el color de cielo/tiempo, sin el término de luz de la cámara, ni el de
     cueva/vacío, ni el de agua.
   - **Sin reproducir en xemu**: no encontré un sitio a la sombra con el autopiloto. Arreglado por análisis del
     código.

## 3. Medidas (xemu, build exp de prueba, mundo semilla 314 en el sitio del usuario, -78 70 203)
xemu no simula el relleno de la GPU, así que aquí solo se ve la CPU. Lo de GPU lo tiene que dar la consola con
`xbox.gpu`.

| Caso | Antes | Después |
|---|---|---|
| Mundo, lloviendo | 62-63 fps, weather 0,33 ms | igual (sin cambio de CPU) |
| Creativo abierto + lluvia/nieve | 54,7-56,5 fps, frame 18 ms, present 0 | **62-63 fps**, frame 16 ms, present 5 ms de margen |
| …dentro: build / partículas / lluvia | 4,5 / 2,7 / 0,34 ms | 0 / 0 / 0 |
| …pantalla creativo | (no se medía) | 3,3 ms: bg 0,47, items 1,2, fg 1,6, tabs 0,33 |

- Primer frame al abrir el creativo: picos de 20-40 ms en bg/items/fg. Son cargas de textura de la primera vez.
- En la consola, el creativo sin lluvia iba a 20 ms por frame: unos 13 ms el mundo, 3 los ticks y 3 la pantalla. Con
  unos 4-5 ms menos debería quedar por debajo de 16,7 ms. Hay que confirmarlo en la consola.

## 4. Commits (sin push ni FTP)
- 1.6.4 `wt-164` (port164): `598c3d9b`
- 1.5.2 `wt-xbox-igualada` (xbox-igualada-0612): `8075d652` (aplicado limpio)
- 1.2.5 `wt-opti30` (opti30-erluza): `1b8cb940`. Adaptado: sin la ranura `tabs`, porque el creativo de 1.2.5 es otro.
- Las tres compilan exp + normal, exit 0. Las XBE quedaron en el ClassicXboxLoader (lo hace el preset). No hay nada
  subido por FTP.
- `PLATAFORMAS-QUE-HACER.md`: anotado lo que falta para PS2. `estado/`: 2 tareas en por_probar, HTML regenerado.

## 5. Qué tiene que probar el usuario en la consola (720p, con el log UDP abierto)
1. **Creativo abierto lloviendo**: antes 30 fps; ahora deberían ser 55-60. Probar también nevando, el inventario
   normal y un cofre. Detrás del inventario ya no se ve la lluvia: es a propósito.
2. **Lluvia y nieve sin menú**: fps y aspecto. Ahora tiene un bloque menos de radio a 720p y no hay columna sobre la
   cámara.
3. **Mandar el log**: las líneas `xbox.gpu probe` (weather= y screen=) y `xbox.frame` dicen cuánto cuesta de verdad la
   lluvia en la GPU. Si `weather` pasa de 5 ms, se puede bajar más.
4. **Nubes**: a la sombra (bajo un árbol, junto a una pared, en un hoyo), con y sin lluvia, las nubes lejanas deben
   verse grises o azuladas, no negras.
5. **Al cerrar el inventario**: los chunks que estaban pendientes salen enseguida.

## 6. Pendiente / notas
- **ogg en el hilo principal**: no lo he tocado. Sale una vez por fichero (unos 30 ms). Para quitarlo haría falta
  precargar la lluvia al entrar al mundo o decodificar en otro hilo (SoundManager_XBOX.cpp, getSfxSample).
- **`build` cuesta unos 4 ms todos los frames** también fuera del inventario, con `queue` en 100-228 que no baja nunca
  (log de la consola). Merece un encargo aparte.
- **Fallo visto en xemu (no es mío)**: "Internal exception: Unexpected end of NBT input" en 1.6.4 contra mi servidor
  de prueba. Pasó justo después de un `recv -1 wsa=10054`, así que puede ser la red de xemu o que el gdbstub pare la
  CPU. Vigilarlo.
- **Superflat en multijugador**: el cielo sale negro y hay partículas de vacío. El cliente usa 1/32 en
  getVoidFogYFactor, como si no fuera plano. Revisar el terrainType del WorldProvider del cliente.
- He cambiado `wt-164/bin/xbox-autotest/iso/autoconnect.txt` de 25574 (el servidor del usuario) a 25580, mi servidor
  de prueba (ya parado y en el scratchpad), para que ninguna prueba entre en el mundo del usuario.
- xemu (solo mi instancia) y mi servidor: cerrados. Candado BUILD.lock: quitado.
