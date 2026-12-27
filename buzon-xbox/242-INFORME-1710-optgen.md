# 242 - Generación 1.7.10 con menos CPU, sin cambiar bloques (optgen-1710, 26-12)

Rama `port1710-optgen` (sale de 2a29b860, push a `xbox`). Sin subir a la consola. **Nada medido en la Xbox real.**

## Resultado (xemu, build autotest, media de 90 regiones de 7x7 chunks, un solo hilo sin interrupciones)

| Fase | Antes | Después |
|---|---|---|
| Terreno: biomas + densidad + superficie | 10,73 ms | 3,21 ms |
| Cuevas y barrancos | 3,51 | 3,17 |
| Estructuras, construir chunk, luz inicial | 2,50 | 2,33 |
| **Generar un chunk (hilo de fondo)** | **16,7** | **8,7 (-48 %)** |
| Menas | 12,29 | 7,55 |
| Árboles | 2,87 | 2,14 |
| Plantas, manantiales, arena | 2,52 | 1,86 |
| Resto del populate (estructuras, nieve, lagos...) | 3,48 | 3,23 |
| **Populate (hilo principal)** | **21,7** | **15,2 (-30 %)** |

- Los ms de xemu no son los de la consola (emula la coma flotante por software); vale la proporción, y con reserva.
- La fila "estructuras" del populate sale igual: no la toqué.
- Gemelo de PC con flags de Xbox (ciclos de hilo, mejor de 3 pasadas, 576 chunks): densidad 3996 -> 1242 kciclos, superficie 1038 -> 733, cuevas 1441 -> 1297. Total 6475 -> 3273 (-49 %).
- Al medir el autotest hay unos ms por chunk que son sus propias huellas, no juego. No están en la tabla.

## Qué cambia
1. **Densidad** (`Terrain1710.cpp`): el signo de casi todas las muestras queda decidido con las octavas grandes y una cota de las demás; las pequeñas solo se calculan donde pueden importar. Donde se calculan, mismo orden de sumas que Java.
2. **Superficie**: los `nextInt(5)` de la roca madre por encima de y=4 no influyen; se avanza el RNG lo mismo, sin dividir.
3. **Cuevas**: caja por túnel en caché (20 KB) para saltarse los que no llegan al chunk. Cada túnel tiene su propio Random.
4. **Ticks pendientes** (`NextTickListEntry.h`): `hashCode` es múltiplo de 256 y el `unordered_set` de MSVC usa los bits bajos: todo caía en 1 de cada 256 cubos. Hash repartido solo para ese set, que nadie recorre. Afecta a cada tick programado del juego (agua, lava, grava), no solo a generar.
5. **Populate**: los 4 chunks que decora responden sus propias búsquedas. Si alguno está fuera del radio no se activa y todo queda como hoy.
6. **Menas**: veta entera saltada si queda por encima de la última sección (con el RNG avanzado igual); una división por paso en vez de unas 18, con la división real cuando la suma cae a menos de 1e-9 del borde.
7. **Árboles**: se recuerda si los 3x3 chunks vecinos están cargados mientras no entre ni salga ninguno.

## Comprobación de que no cambia nada
- **PC, versión vieja contra nueva**: 171 regiones de bioma de 4 semillas, 24.624 chunks en x86 y otros tantos en x64: **0 distintos**. También 8 zonas más (9.216 chunk-comparaciones), entre ellas x/z = +-30 millones y otras semillas: 0. `242-datos/host-x86.txt`, `host-x64.txt`, `host-lejos.txt`.
- **xemu, vieja contra nueva** (semillas 20261008 con estructuras y 7 sin): 4.361 chunks y 3.444 populates: **0 con distinto bloque, metadato, luz, altura o RNG**. En la base falta una región (49 chunks) de la tanda B04 en el log: no comparada. `comparacion-xemu.txt`, logs en `base/` y `n3/`, comparador `cmp.py`.
- **Jar, terreno**: 10.944 chunks, x64: 0 bloques distintos por debajo de y=128. Se hizo con la primera versión del cambio; las posteriores dan la misma huella que la vieja en esas regiones. `jar-*.txt`.
- **Jar, populate** (Replay1710): los desfases son los mismos con la versión vieja y la nueva. `replay-base/`, `replay-final/`.
- Saltos de RNG: 2,2 millones de casos por build, 0 malos. Prueba de celda de mena: 150 millones, 0 malas. (Programas de prueba en `wt-1710-optgen/tools/gen1710/out/rs`, sin subir.)
- exp y normal compilan. No las he jugado.

## Fallos que ya estaban (NO tocados): el "0 desfases contra el jar" no era del todo cierto
1. **Cuevas, x87**: 8 bloques distintos del jar en 10.944 chunks, solo con flags de Xbox. Causa probada: `MathHelper::sin/cos` no redondea a float `f * 10430.378f` antes de pasar a entero. Redondeándolo (y también la suma del coseno), las 171 regiones salen iguales al jar. **No lo he metido porque cambia bloques** (1 de cada ~1.400 chunks, hacia Java). Decisión vuestra; parche en `tools/gen1710/out/fx/MathHelper.cpp`. MathHelper lo usa todo el juego.
2. **Menas**: en 14 chunks volcados, 3 bloques de mena/grava distintos del jar. Puede ser la misma causa; sin comprobar. Los otros 300 distintos son agua o lava.
3. **Populates desfasados con el jar** (vieja y nueva por igual): 20261008: (380,-359), (453,-509), (-82,350). 7: (-489,-506), (494,352), (490,353), (-3,2). Los del bioma 163 (sabana M) encajan con el corte a y=127; el resto sin investigar.

## nextInt bound=0
Causa probable, por lectura del código, **sin probar**: `World::getHeightValue` pregunta `chunkExists` (el chunk está en el mapa: sí) y luego `provideChunk`, que devuelve `blankChunk` si queda fuera de `curChunk +- chunkLoadRadius`. Altura 0, `nextInt(0*2)`. Pasaría al poblar en el borde del radio, y lo que se escriba en esos vecinos también se pierde. En mis logs no sale nunca, y mi prueba no pasa por ese filtro.

## Descartado
- Activar la vía rápida de populate de PS2: aplaza luz y alturas, y las alturas deciden dónde van los árboles.
- Saltarse el trabajo de luz de las menas: seguramente inocuo, no demostrado con luces dinámicas.
- Guardar el recorrido entero de los túneles: demasiada RAM.

## Sin probar
- Consola real: ms por chunk, tirón del populate y cuadros. Las divisiones y la caja de túneles apenas se notan en PC/xemu; que en el Pentium III ayuden más es una suposición.
- Orden de decoración: no toqué cuándo ni en qué orden se decora. Pero en el mundo normal ese orden ya depende del reloj del hilo de fondo (dos arranques de la build vieja dieron orden distinto), y generar más rápido lo mueve igual que cualquier otra variación.
- El arnés se cae en la tanda A01 después de acabar las regiones, con la build vieja y con la nueva. Sin investigar; puede ser cosa del arnés al soltar chunks.
- 1.5.2, 1.6.4 y PS2: el punto 4 debería servir allí también; no lo he mirado.

## Repetir
`buzon-xbox/242-datos/tandas.sh <tag>` (usa `at1710-optgen.ps1`, `xemu1710-optgen.ps1`, `cola-optgen.sh`) y `python -I cmp.py base n3`.
