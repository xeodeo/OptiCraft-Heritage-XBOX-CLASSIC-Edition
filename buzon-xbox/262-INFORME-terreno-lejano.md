# 262 - Terreno lejano barato (lejos-1710, 28-12) - PROTOTIPO HECHO, sin probar en consola
Marcas: **[M]** medido, **[C]** visto en código, **[K]** cálculo, **[S]** supuesto.
Log de la consola: `xbox-spike/netlog.txt` (el de la raíz, no el del repo) desde la línea 839027, build 8cb2c6df.

## 1. Por qué quedan ~540 secciones sin construir a 3 chunks
**No es el orden de la cola ni el presupuesto de malla: es la política de memoria.** De unas 550 en cola, 327-533 por cuadro se saltan por `off=` [M]: con `pressure=soft` no se construye nada fuera de cámara a más de 32 bloques (`XboxMeshMemoryPolicy.h`, `canStartRebuild`) [C].
- Entra por memoria libre (4676 KB < 5120), no por tamaño de malla (3859 KB) [M]. Para salir pide 8192 KB libres [C], y con 3 chunks no se llega ni tirando mallas: 4,4 MB de malla a 2 chunks bajan a 2,2-2,7 MB a 3 chunks y siguen libres 5,0-6,2 MB [M]. No sale nunca.
- La memoria se la comen las columnas cargadas, no la malla: `map=` pasa de 57-63 a 87-96 [M].
- Mientras dura, tira 6-30 mallas cada pocos cuadros y rehace otras (80-170 publicadas cada 5 s) [M]. Al girar se ven los huecos: 50-300 de las que faltan están en cámara [M].
- Cerca de la mitad de las que faltan son aire: a 2 chunks completos hay ~236 listas para 400 secciones [M], así que de 545 unas 250 no tienen nada que dibujar [K]. Pasan por la misma puerta aunque no gasten memoria [C].
- `missingCols=0` y `notQueued=0` siempre [M]: las columnas llegan y todo se encola.

## 2. Diseño (como quedó en el prototipo)

- **Una malla por columna** [C]: celdas de 2x2 bloques (4x4 en el anillo 4, casi todo niebla), una tapa por celda a la altura mayor de las cuatro, y paredes
  donde la altura baja. Textura superior del bloque y color de bioma. Sin cuevas, plantas ni caras interiores. Los árboles son cajas aparte, con tronco. Agua opaca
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

## 4. Prototipo y medidas

Rama `port1710-lejos`: `335c2e88` (secciones de aire) y `eb8c6fb3` (terreno lejano, `farTerrain:4` en options.txt; apagado
por defecto). Prueba automática sin commit: `262-datos/prueba-lejos262.patch`. Datos: `262-datos/r3.txt` (poca RAM) y `r4.txt`
(RAM de sobra); resumen con `resumen262.py`. xemu a 64 MB, semilla 20261008, bosque con cerros, misma posición.

**Con RAM de sobra** [M] (xemu arranca con 25,6 MB libres; la consola tenía 5-6):

| | fps quieto | fps andando | libre quieto | mallas |
|---|---|---|---|---|
| 2 chunks | 168 | 159 | 25,6 MB | 3,5 MB |
| 4 normal | 153 | 109 | 16,7 MB | 7,7 MB |
| 2 + lejano 4 | 176 | 141 | 18,3 MB (*) | 4,5 MB |

(*) Venía de 4 chunks. Tras andar: 20,0 MB, frente a 23,0 con 2 chunks: 3,1 MB más, porque ahí conserva los chunks.

**Con la RAM de la consola** [M] (lastre hasta dejar 5,7 MB libres a 2 chunks):

| | fps quieto | fps andando | libre quieto / mínimo | secciones sin hacer a la vista |
|---|---|---|---|---|
| 2 chunks | 165 | 120 | 5,7 / 5,0 MB | 0 |
| 4 normal | 137-151 | 147 (casi no dibuja) | 2,1 / 1,75 MB | 150 de 1296 |
| 2 + lejano 4 | 156 | 133 | 5,0 / 3,8 MB | 0 quieto, ~22 girando (las tapa la malla lejana) |

- Los 4 chunks normales **no caben**: la política entra en "hard" y se ve menos que con 2. Capturas `r3-cap-lastre-4-alto.png` y
  `r3-cap-lastre-lejos-alto.png` (misma escena).
- **Malla lejana** [M]: 72 columnas, 211 quads de media en esa escena (~13 KB cada una, ~0,95 MB en total [K]). 3,1 ms hacerla y
  0,9-1,3 ms leer el chunk, en frames distintos. Picos sueltos de 19-39 ms en xemu, sin explicar.
- La primera versión salía a 386 quads (1,7 MB) y rehacía mallas sin parar; corregido.
- **Secciones de aire** [M]: a 4 chunks siguen quedando ~175 sin hacer con RAM de sobra; esas tienen bloques. No comparé con y sin este cambio.

## 5. Límites

- **Nada probado en la consola.** xemu no sirve para los ms ni para el límite de 60 fps; los fps solo valen para comparar.
- El terreno lejano quita ~0,75 MB libres; al girar rozó los 3,8 MB y la política pasó a "hard" un rato [M].
- La niebla pasa de 32 a 64 bloques..
- 12 a 25 columnas del borde estaban sin decorar (sin árboles) con poca RAM [M]; se corrigen al acercarse.
- Sin probar: servidor, texture packs, desierto/nieve/océano, pantalla dividida (ahí se apaga).
- La generación no se tocó [C], pero no pasé la comparación de semillas.
- Falta el botón en Opciones de vídeo.

Compiladas exp y normal sin errores (28-12 21:49). Rama subida a `xbox`. No copiadas al lanzador ni a la consola.

## Revision de Claude (28-12, 21:55)
Aceptado como prototipo. Comprobado: diff entero, capturas r3 (misma escena, con y sin lejano) y tabla sacada otra vez con resumen262.py.
Matiz: andando con 4 normales el minimo fue 1.548 KB. No comprobado: el calculo de KB por columna. Sigue en 263-ENCARGO-terreno-lejano-2.md.

## 6. Árboles como muros de hojas (comentario del usuario, 20:52)

Era la primera versión (`r1`). Suelo y copa van aparte desde `eb8c6fb3`; la cara de abajo de la copa, en el commit siguiente.

| | quads/columna | KB/columna [K] | 72 columnas [K] |
|---|---|---|---|
| r1, muros hasta el suelo | 174 | 10,9 | 0,77 MB |
| r2, copa aparte, todo a 2x2 | 386 | 24,1 | 1,70 MB |
| r4, anillo 4 a 4x4 y caras unidas, sin cara de abajo | 211 | 13,2 | 0,93 MB |
| r5, lo mismo con cara de abajo (actual) | 236 | 14,8 | 1,04 MB |

- Quads medidos [M] en el mismo bosque; frente a los muros, +36 % y +0,27 MB. La cara de abajo sola: +0,11 MB.
- Capturas: `r5-cap-lejos.png` y `r5-cap-lejos-alto.png` junto a `r4-cap-4.png` y `r4-cap-4-alto.png`. En r5 no hay `cap-4`: mi xemu
  estaba minimizado y la captura falló (arreglado en `captura-lejos.ps1`).
- r5 tiene algún árbol en otro sitio. El orden de decorar los chunks cambia en todas las pasadas, antes de encender el
  terreno lejano [M]; que esa sea la causa es lo probable, no está demostrado [S].
- La prueba con poca RAM (r3) no se ha repetido con la cara de abajo.
