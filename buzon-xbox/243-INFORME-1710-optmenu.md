# 243 - Informe 1.7.10: tirones en menús, guardado y picos de render (optmenu-1710, 26-12)

Rama `port1710-optmenu` (sale de port1710 2a29b860), push en `xbox`. Sin juntar en port1710 y sin subir a la Xbox.
Con `git merge-tree` se junta sin conflictos con port1710 local y con xbox/port1710.

| Commit | Qué |
|---|---|
| 93abae72 | medidas nuevas en el log (publish/frameGen, "slow publish", "chunk batch") y autotest `menu243` |
| 9ae2ca9b | HUD: iconos de guardado precargados (1f44a76d de port164-opt, tal cual) |
| 0823b4b2 | autoguardado sin pico (e6a16c65 de port164-opt, tal cual) |
| 8d915aef | pausa: un chunk cada 3 frames en vez de 4 por frame |
| 53f2d9e1 | exp: decorar los chunks del hilo de uno en uno, mismo orden |

## 1. Menús: en qué se va (log de la CONSOLA real, netlog.txt de hoy)
- **El dibujo de las pantallas no es el problema.** Sin efecto de Super Secret Settings, `screen` cuesta 1,4-2,7 ms y
  los menús van a 54-60 fps (creativo 58, crafteo 59,7, inventario 59,9, pausa 53,7).
- **Los 36-47 fps salen con un efecto de Super Secret Settings puesto** (outline/blur/blobs/antialias a 720p). El mundo
  sin menú también cae entonces (45-48). En el primer tramo del log no consta qué efecto había: ahí es suposición.
  No lo he tocado: es coste de los efectos.
- **Los `screen` de 30-80 ms son la pausa guardando**: 7-17 frames seguidos de 50-120 ms al abrirla. El menú llama a
  `isSafeToSave` en cada frame, y cada llamada montaba el NBT de 4 chunks en el hilo principal.
- Primera apertura de un cofre o del creativo: un frame con `bg` de 27-29 ms (cofre) o 112 ms (creativo). Lo atribuyo a
  la carga de su textura; no está medido aparte. **Sin arreglar**: precargar cuesta 256 KB por textura.

**Cambio:** mismos chunks y orden, uno cada 3 frames; en la exp level.dat va por el hilo de disco. Vale para exp y normal.
"Guardar y salir" sigue escribiendo todo.

**Contrapartidas:**
- "Saving level.." dura más: ~120 chunks son ~360 frames, unos 6 s a 60 fps (antes 30 frames).
- Una pausa muy corta deja menos en disco: en 1 s, 23-24 chunks en vez de 121. El resto lo guardan el autoguardado o
  "Guardar y salir". Solo importa si se apaga la consola a lo bruto justo después.

## 2. Autoguardado y HUD
- En la consola, antes: 44-97 ms por autoguardado. En xemu, después: 1,4-18 ms (uno de 30). No tengo el "antes" de
  autoguardado en esta misma prueba de xemu; el informe 235 daba 35-70.
- Añadido a e6a16c65: si falta memoria en el hilo de disco, el juego sigue y se conserva el level.dat anterior.
- HUD: comprobado que compila y arranca; no he medido el tirón que quita.

## 3. Picos de render sin explicar
**Causa, medida en xemu:** `serviceAsyncChunkStreaming` corre dentro de `renderWorld` sin temporizador. Al entrar un chunk
del hilo se decoran los vecinos que completa (hasta 4). En los "slow publish" casi todo el tiempo es `decorate`.
En la consola solo hay indicio, porque su log no tenía esa medida: 367 de ~700 picos con tiempo de render sin asignar, casi
todos en zona nueva, y la misma tarea en el tick con mediana 39 ms, p90 66 y máximo 135.

**Cambio (solo exp):** como mucho una decoración por llamada y ninguna en la siguiente; no entra otro chunk hasta vaciar la cola.

**Es una mejora parcial.** Quita los casos de varias decoraciones juntas, no el coste de una sola (~39 ms en consola). Para
eso hay que partir o acelerar el decorador (zona de optgen-1710).

**Terreno:** el orden de decoración es el mismo que daría el código anterior: 403 de 403 en la pasada final, comparado con un
simulador del código viejo. El hash de bloques NO sirve de prueba: cambia entre pasadas del mismo código (ticks al azar y
orden en que acaba el hilo). No hay comparación bloque a bloque antes/después.

## Números en xemu, misma escena (semilla 20261008)
Los ms de xemu no son los de la consola (y su reloj va ~1,75x); sirven para comparar entre sí.

| | antes | después (final2) |
|---|---|---|
| Pausa 1 s, 120 chunks por guardar: media / máx | 35,4 / 70 ms | 25,6 / 45 ms |
| ídem, frames > 45 ms | 5 de 29 | 0 de 69 |
| Vuelo 60 s: frame máx | 144 ms | 102 ms |
| ídem, publicación máx | 91 ms | 71 ms |
| ídem, publicaciones > 60 ms | 16 | 9 |
| ídem, con más de una decoración | 28 | 0 |
| ídem, frames > 45 ms | 222 de 3555 | 255 de 3357 (NO mejora) |

En las fases de pausa de 12 s, y en creativo/cofre/inventario/crafteo, la media no cambia (diferencias de ruido).
Dibujo por frame igual antes y después (upDraws/vértices): creativo 122/4128, cofre 158/4264, crafteo 304/4564,
pausa Legacy 39/3148, pausa Java 32/3112. No conté subidas de textura.

## Guardado: no pierde datos
Bloques y cofres en 49 chunks; hash de 81 chunks, inventario y posición.

| Pasada | salir = volver a entrar | pausa completa + corte = recargar |
|---|---|---|
| antes (exp) | sí | sí |
| **despues (exp), primera versión** | sí | **NO: 1 chunk** |
| despues2, final, final2 (exp) | sí | sí |
| normal | sí | sí |

El fallo era mío: daba el guardado por acabado, y un chunk que el hilo entregó con la pausa abierta cambió a un vecino ya
escrito. Ahora sigue mirando. final, final2 y normal cambian un bloque a propósito a los 20 s de pausa para cubrirlo.
El "corte" es cerrar el xemu, no un apagón real. No cubre Nether/End ni pantalla partida.

## Fotos
`243-capturas/`: 7 fotos Legacy y 5 Java, antes/después. antes frente a despues2: 0,00-0,47 % de píxeles distintos (ovejas y
"Saving level.."). `comparar-antes-despues.png` es antes (filas 1 y 3) frente a final2 (filas 2 y 4); en las Java de final2 y en
las de normal la cámara está algo movida, el jugador no quedó en el mismo sitio exacto.
La prueba va en creativo: "inventory" abre el creativo. **El inventario de supervivencia no está fotografiado.**
Logs: `log-<pasada>.txt` y `log-<pasada>-reload.txt`.

## Otras versiones con el mismo código
1.6.4 (wt-164), 1.5.2 (wt-xbox-igualada), 1.2.5 (wt-opti30) y PS2 (wt-152-ps2) tienen el mismo guardado en la pausa y
la misma llamada en `renderWorld`. No he portado nada. En PS2 el cambio de la pausa lleva guarda de Xbox: habría que adaptarlo.

## Falta probar en la consola real
1. Abrir la pausa tras construir y explorar: que no se trabe, y cuánto dura "Saving level..".
2. Autoguardado: línea `[save] autosave` por debajo de ~20 ms.
3. Volar por zona nueva: `publish=` en `xbox.spike` y líneas `slow publish`; que no se vean árboles aparecer tarde.
4. Menús con y sin efecto de Super Secret Settings, para confirmar lo de los fps.

## Cómo repetirlo
`scripts-claude/compilar/cola-optmenu.sh final <tag>` (exp + prueba + las dos release), `normal <tag>`, `scan <tag>`.
XBE compilados de 53f2d9e1: `wt-1710-optmenu/bin/xbox-exp/iso` y `bin/xbox/iso`.

## Al juntar con port1710-optgen (806998bf, d96e1e1e)
Hay UN conflicto, en ChunkProvider.cpp, dentro de `populate()`: hay que conservar las dos cosas, su SquareScope alrededor de
`chunkProvider->populate` y mis temporizadores `s_publishPopulate*`. La mezcla de las dos ramas NO está compilada ni
probada. optgen midió 21,7 -> 15,2 ms por decoración en xemu: se suma a lo de aquí. No he pasado Replay1710 contra el jar.
