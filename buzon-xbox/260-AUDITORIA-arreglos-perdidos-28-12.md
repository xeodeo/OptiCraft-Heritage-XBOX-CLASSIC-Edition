# 260 - Arreglos que no pasaron a todas las versiones (28-12)

Pedido del usuario tras probar el End de la 1.7.10. Metodo: `scripts-claude/auditar-arreglos-entre-versiones.py` mira cada commit
desde el 18-09 y cuenta, por fichero, cuantas de sus lineas vivas faltan en las otras tres. Solo marca candidatos: no ve un arreglo
reescrito con otras lineas (sale como falta) ni uno con pocas lineas. Lista en bruto: `260-auditoria-lineas.txt`.

## Faltaban de verdad
- Dragon del End (`96297410`, 21-11, solo en la 1.2.5): faltaba en 1.5.2, 1.6.4 y 1.7.10. Consola 1.7.10 `1c10137f`: el dragon
  gasta 31-64 ms en los ticks lentos (3-4 cambios de chunk cada vez), mediana 42.7 fps; la 1.2.5 con 95 entidades, 59.9.
- Tiles animados directos (`e43095b5` y sus iguales, 25-12): faltaba en la 1.7.10.

## Revisado, no es una perdida
- Random `nextInt(0)`, DNS publico, TLS entre hilos, musica Opus, candado de cofres: estan en las 4.
- Creativo de la 1.2.5, mods, generacion y funciones propias: distintos a proposito.
- Pendiente ya anotado: generacion rapida a 1.5.2/1.2.5, shader, OCPROTO, autoguardado repartido.
- Sin decidir: el enderman de la 1.2.5 carga su chunk al perseguir (prueba del 28-11, nunca portada).

## Sol y cielo del End
- El halo del shader llega a 188 bloques y la camara corta a max(distancia*2, 128): borde recto. Arreglo en `SunGlare.cpp`.
- El cubo del cielo del End llega a 173: mismo corte, en las 4. Arreglo en `RenderGlobal.cpp`. Que sea la "niebla" es hipotesis.
- Todo SIN commit en los 4 arboles. wt-1710 lleva ademas interruptores de prueba (g_testOldSky): quitarlos antes del commit
  (parche limpio: scratchpad `fix1710.patch`). `cola-end1710.sh` compila y captura en `260-capturas`.

## Segunda vuelta (17:05): arreglos de la 1.5.2 en adelante que faltan en la 1.2.5
Mirado por lineas y grep, sin medir en la 1.2.5: memoria del sonido con poca RAM (aa74addf), lava que se redecodifica (d9438715),
ticks pendientes empaquetados al guardar (5cd88cab), lava que carga el chunk vecino (b33a31f4), columnas lejanas comprimidas en
servidores (5e19ff79, 93c34173), y revisar la reaparicion en servidores (ae8c9049). Portar DESPUES de la release, uno a uno.
Solo en 1.7.10: autoguardado repartido (0823b4b2), pausa que guarda poco a poco (8d915aef), decorado de uno en uno en exp
(53f2d9e1), OCPROTO (a40d3965), shader. Solo en 1.6.4 y 1.7.10: barco moderno, populate con un tercio menos de CPU (806998bf).
