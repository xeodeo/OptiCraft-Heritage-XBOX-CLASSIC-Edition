# 262 - Terreno lejano barato (lejos-1710, 28-12) - EN CURSO
Marcas: **[M]** medido, **[C]** visto en código, **[K]** cálculo, **[S]** supuesto.
Log de la consola: `xbox-spike/netlog.txt` (el de la raíz, no el del repo) desde la línea 839027, build 8cb2c6df.

## 1. Por qué quedan ~540 secciones sin construir a 3 chunks
**No es el orden de la cola ni el presupuesto de malla: es la política de memoria.** De unas 550 en cola, 327-533 por cuadro se saltan por `off=` [M]: con `pressure=soft` no se construye nada fuera de cámara a más de 32 bloques (`XboxMeshMemoryPolicy.h`, `canStartRebuild`) [C].
- Entra por memoria libre (4676 KB < 5120), no por tamaño de malla (3859 KB) [M]. Para salir pide 8192 KB libres [C], y con 3 chunks no se llega ni tirando mallas: 4,4 MB de malla a 2 chunks bajan a 2,2-2,7 MB a 3 chunks y siguen libres 5,0-6,2 MB [M]. No sale nunca.
- La memoria se la comen las columnas cargadas, no la malla: `map=` pasa de 57-63 a 87-96 [M].
- Mientras dura, tira 6-30 mallas cada pocos cuadros y rehace otras (80-170 publicadas cada 5 s) [M]. Al girar se ven los huecos: 50-300 de las que faltan están en cámara [M].
- Cerca de la mitad de las que faltan son aire: a 2 chunks completos hay ~236 listas para 400 secciones [M], así que de 545 unas 250 no tienen nada que dibujar [K]. Pasan por la misma puerta aunque no gasten memoria [C].
- `missingCols=0` y `notQueued=0` siempre [M]: las columnas llegan y todo se encola.

## 2. Diseño (implementado en el prototipo; sin medir todavía)

- **Una malla por columna** [C]: celdas de 2x2 bloques, una tapa por celda a la altura mayor de las cuatro, y paredes
  donde la altura baja. Textura superior del bloque y color de bioma. Sin cuevas, plantas ni caras interiores. Agua opaca
  a su altura; nieve encima = textura de nieve. Luz de cielo fija a 15.
- **Se hace una vez con el chunk de verdad y ya no lo necesita** [C]: el chunk puede irse de RAM y el cerro sigue.
  No genera nada nuevo por su cuenta: usa los mismos chunks, así que no cambia el terreno.
- **Unión con lo cercano** [C]: cada columna de la rejilla enseña sus secciones o su malla lejana, nunca las dos (se
  pelearían). La lejana se queda hasta que todas las secciones con superficie están hechas; sirve también de relleno
  cuando la política de memoria tira secciones. Junto al jugador (1 chunk) siempre detalle completo.
- **Entre columnas** [C]: faldón de hasta 16 bloques hacia abajo en los 4 bordes, para no ver rendijas.
- **Coste estimado antes de medir** [K]/[S]: 130-320 quads por columna, unos 8 KB (máximo 20), 1-2 ms por malla en consola,
  una por frame como mucho.
- Solo mundo normal y un jugador. Opción `farTerrain:N` en options.txt, 0 = apagado. No hay botón en el menú.

## 3. Memoria (cálculo previo)

- **4 chunks normales** [K]: obliga a tener ~121 columnas cargadas (carga 5) a 72-80 KB = 8,7-9,5 MB solo de chunks, frente a
  las 57-63 (4,1-5 MB) medidas a 2 chunks. En la consola quedaban 5,0-6,2 MB libres: no cabe.
- **2 + lejano hasta 4** [K]: 72 mallas x 8 KB = ~0,6 MB. Con poca RAM libre (<7 MB) los chunks del anillo exterior se
  sueltan en cuanto tienen malla, y ese es todo el gasto. Con RAM de sobra se quedan (+~20 columnas, ~1,6 MB).
- **A cambio** [C]: esas columnas se cargan otra vez al acercarse, y se guardan al soltarlas.
