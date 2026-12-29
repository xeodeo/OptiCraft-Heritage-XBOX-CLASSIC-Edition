**¿12x12? Sí, pero es el máximo opcional en Xbox y PC, son chunks de lado (unos 6 a cada lado del jugador), por defecto usa 6x6 en Xbox, se encoge solo si falta memoria y en Xbox sus autores solo lo han probado en xemu.**

# Render de OldGenCraft: ¿nos sirve? (28-12-2026)

Solo lectura. No se compiló, ni se ejecutó, ni se cambió código. Clon: `oldgencraft-ref\`, commit `ed9097f`.
Marcas: **[C]** visto en código, **[M]** medido por nosotros, **[D]** declarado por ellos, **[K]** cálculo mío, **[S]** supuesto.
Rutas de ellos desde `oldgencraft-ref\`; las nuestras desde `wt-1710\src\` (49fb1ef1) salvo que se diga otra cosa.

## Conclusión
**No migrar el render.** Su distancia sale de gastar menos memoria (640x480, mundo de 128 de alto, bloques comprimidos, 20 MB fijos para mallas), no de dibujar más rápido. En CPU y GPU no tienen nada que nos falte y sea claramente mejor. Sí valen dos ideas de memoria. La mejora más clara salió al compararlos, y es nuestra: no recalcular en cada cuadro qué secciones se ven (2,8 ms).

## 1. Los 12x12
- Opciones, en chunks de lado [C] `src/client/gui/screens/screen_options.cpp:277-310`; valor por defecto en `:129-142`:
  - Xbox: 3, 4, 6, 8, 12. Por defecto 6. PC: las mismas, por defecto 8.
  - Wii: hasta 8, por defecto 6. 3DS: hasta 8, por defecto 3 (New 3DS, 4).
  - PSP y Android: hasta 6, por defecto 3. PS2 y GameCube: hasta 4, por defecto 3.
- La niebla con 12x12 acaba a 88 bloques [C].
- Si se quedan sin sitio 8 o más secciones visibles, el cuadrado baja un paso, hasta 4x4, y avisa "low memory" [C] `src/client/renderer/level/worldrender.cpp:304`.
- Con 12x12 carga hasta 15x15 = 225 columnas y dibuja como mucho 144, menos las que quedan fuera de cámara [C] `chunk_cache.cpp:~392`.
- Mundo finito de 54x54 chunks (864x864 bloques) y 128 de alto [C] `world.h`, `chunk.h:10-15`.
- Xbox: 640x480 fijo, sin 720p [C]. **No declaran fps en ningún sitio que haya encontrado.** Solo xemu en Xbox [D] `README`, `packaging/readme/xbox.txt`.
- **Nosotros:** 9x9 por defecto (64 bloques). El deslizador llega a 128 bloques, pero solo cargamos radio 5: tope real 11x11 [C, sin probar] `xbox/XboxTuning.h:41`. Su máximo son 1,8 veces nuestras columnas por defecto y 1,2 veces nuestro tope [K].

## 2. Cómo dibujan [C]
- **Vértice:** 16 bytes, 4 por cara. Igual que el nuestro.
- **Malla:** secciones de 16x16x16, una cara por bloque visible, no junta caras. Luz suave incluida.
- **Visibilidad:** solo cámara. No descarta secciones tapadas (cuevas).
- **Caras por dirección:** agrupa las caras en 6 direcciones y no envía las que miran al otro lado (`chunk_draw.cpp:399`, `src/render/nv2a/render_nv2a.cpp:433`).
- **LOD:** solo mipmaps y hojas sin caras interiores desde 28 bloques en Xbox.
- **Agua:** secciones de atrás adelante, con una pasada previa de profundidad. No ordena cara a cara.
- **Luz:** cielo y bloque en el vértice; el día y la noche no rehacen mallas. Nosotros ya lo logramos con el lightmap.
- **Hilos y presupuesto:** un hilo de mallas y otro de generación/disco; unos 2 ms de malla y 4 ms de carga por cuadro.
- **Memoria de mallas:** 20 MB reservados al arrancar en Xbox; en PS2, 9 MB.
- **GPU:** pushbuffer directo con pbkit. **La CPU espera a la GPU al acabar cada cuadro** (`render_nv2a.cpp:1028`). PS2 usa la VU1.

## 3. Nuestros números [M]
Consola real, 1.7.10, `238-netlog-1710-consola-26-12.txt`, 166 muestras con mundo:
- 59 fps de mediana, 49 en el 10 % peor. Render 10,9 ms.
- **Recorrido de secciones visibles: 2,80 ms de mediana (2,99 cuando baja de 58 fps).** Enviar terreno, 0,54 ms.
- En `netlog.txt`, las otras versiones dan 2,7-2,9 ms de mediana. Ese archivo mezcla consola y xemu: es orientativo.
- El límite es la CPU (informes 68 y 234). Los tirones grandes son de decorar chunks (243, 250), y esto no los arregla.

## 4. Ideas, de mejor a peor

**1. Guardar el resultado de secciones visibles (idea nuestra).**
- Hoy se borra y se recorre todo en cada cuadro: `pc/minecraft/RenderGlobalPcLegacyVisibility.cpp:54`, llamado en `net/minecraft/src/RenderGlobal.cpp:1431`.
- El resultado solo depende de la sección de la cámara, de la posición de las secciones y de por dónde deja ver cada una. Basta rehacerlo cuando cambie algo de eso (`pc/minecraft/WorldRendererPcLegacy.cpp:299`; `WorldRenderer.cpp:138, 669, 807`).
- Gana hasta 2,8 ms de CPU por cuadro [M el coste, K la ganancia]. Con chunks cargando ganará menos, porque se rehace más.
- Dificultad baja-media. Riesgo bajo: misma imagen si se avisa de todos los cambios; si falta uno, saldría un hueco.
- Vale para 1.2.5, 1.5.2, 1.6.4 y 1.7.10. PS2 no: allí está apagado.

**2. Distancia que se ajusta a la memoria libre (idea de `squareFit`).**
- Encoger el borde anillo a anillo, con la niebla, y crecer despacio. Permitiría ofrecer 11x11 sin huecos; 12x12 o más exige cargar más chunks.
- Iría en `xbox/tuning/XboxMeshMemoryPolicy.h`, `platform/chunks/ChunkMemoryPolicy.h` y `xbox/XboxTuning.h:41-43`.
- Gana alcance y estabilidad, no fps. Dificultad media. Riesgo medio: ya tuvimos un vaivén de memoria (183, 220).
- Vale para las 4 de Xbox. En PS2, solo la idea y con sus propios límites.

**3. Guardar los bloques y la luz comprimidos, sin pérdida.**
- Ellos: sección de un solo bloque, gratis; hasta 16 tipos, medio byte por bloque (`src/world/level/block_store.cpp`).
- Nosotros: cada sección creada ocupa unos 10 KB fijos (`net/minecraft/src/ExtendedBlockStorage.cpp:20`): 4 KB de bloques y 2 KB por cada una de metadatos, luz de bloque y luz de cielo.
- Con 5 secciones por columna, 121 columnas son unos 6 MB y 225 unos 11 MB [K; las 5 secciones son un supuesto].
- Es lo que de verdad daría más distancia. Dificultad alta. Riesgo alto: lo usan generación, luz, guardado y red, y leer costaría más CPU. Exige huellas de semilla con 0 bloques distintos.
- Vale para las 5. Empezar solo por la luz uniforme, que es lo menos invasivo.

**4. Caras por dirección en Xbox.**
- Quita vértices a la GPU, como mucho cerca de la mitad en secciones lejanas [K]. Pero nos frena la CPU y habría más llamadas por sección: hoy podría salir peor.
- Iría en `platform/RenderAPI_D3D8_XBOX.cpp:1513, 2195` y `platform/RenderTerrainAPI_D3D8_XBOX.cpp:13-16`, que hoy está vacío.
- Dificultad media, riesgo medio (plantas de dos caras, shader de olas). Solo si se mide que la GPU frena a 720p. **PS2 ya lo tiene** (`wt-152-ps2\src\ps2\tuning\Ps2MeshTuning.h:34-35`).

**No hacer:** hojas lejanas sin caras interiores (cambia el aspecto), su pushbuffer directo (enviar no es nuestro problema), la pasada previa del agua (dibuja más) y nada de su PS2 (llega a 4x4).

## 5. En qué vamos mejor
- Descartamos secciones tapadas; ellos no [C]. **Corregido tras medir (sección 9): en superficie apenas descarta nada.**
- La CPU no espera a la GPU en cada cuadro como ellos [C]. Tenemos 720p, mundo sin su límite de 864 bloques y 256 de alto en el almacenamiento.
- PS2: juntamos caras y el deslizador llega más lejos que su 4x4 [C].
- Medimos en consola real; ellos dicen que no la han probado.

## 6. ¿Nos cabría 12x12?
Hoy no, en la 1.7.10 a 720p [K]. Quedan unos 5 MB libres [M]. Las mallas ocupan 1,9 MB de mediana y 4,1 de máximo en ese log [M]; pasar de 81 a 144 columnas pediría entre 1,5 y 3 MB más. Lo caro es cargar los chunks: harían falta unos 13x13. Son 48 columnas más que hoy, y a unos 300 KB por chunk con su malla (1.6.4, informe 250) serían unos 14 MB, mallas incluidas.

## 7. Qué medir antes
1. Idea 1: cuántos cuadros por segundo cambia de verdad el resultado, quieto, andando y volando. Después, `visibility=` antes y después en consola.
2. KB por columna (bloques, luz, malla) con 9x9 y 11x11.
3. Misma escena a 480p y 720p: si no cambian los fps, la GPU no frena y la idea 4 sobra.
4. 1.5.2 a 80 bloques, con niebla y nubes, contra la referencia de 60 fps.

## 8. Límites y licencia
- Las ideas 1, 2 y 4 no tocan la generación, así que no cambian la semilla. La 3 sí pasa por sus datos. Ninguna necesita SSE2 ni `/fp:fast`.
- **Licencia: no propongo copiar ningún archivo tal cual; se rehace la idea.** Su `LICENSE` pone GPL-3.0 solo al motor original (`block_store.cpp`, `chunk_draw.cpp`, `render_nv2a.cpp` entrarían ahí [S]: los archivos no llevan cabecera); la lógica portada de MCPE queda fuera. Nuestro `LICENSE` es el texto de la GPL v2: copiar código GPL-3.0 podría ser incompatible.

## 9. Idea 1 hecha: `port1710-vis`, commit `b3f74153` (28-12, sin juntar)
El recorrido se repite solo si cambia la sección de la cámara, la ventana vertical o el contador de cambios de las secciones (`WorldRenderer::pcLegacyVisibilityRevision`: sección movida, creada, reciclada, expulsada por memoria o con otras caras abiertas). Cambiar mundo, dimensión o distancia lo invalida siempre.

**Todo lo de abajo es de xemu (64 MB), build de prueba experimental con 96 bloques (13x13). Los ms son orientativos; falta la consola.**

**Cuántos cuadros necesitan recorrido** (repetidos / cuadros):
- Quieto: 11 de 1015 (1 %). Cargando el mundo: 62 de 2709 (2 %).
- Andando: 152 de 1516 (10 %). Volando a 11 bloques/s: 342 de 1630 (21 %). Nether: 318 de 2171 (15 %).
- El resultado cambió de verdad aún menos: 4, 7, 36, 29 y 11 cuadros.
- **Pantalla dividida con los jugadores separados: 2100 de 2102. Ahí no se gana nada**, porque cada vista tiene su cámara. Juntos en la misma sección: 7 de 1008.

**Seguridad:** recorrido completo detrás de cada cuadro y comparación sección a sección: **35841 cuadros, 0 diferencias.** Incluye quieto, andar, volar, subir y bajar, excavar y tapar un túnel, poner y quitar muros, puerta, cambiar la distancia (96 a 64), ir al Nether y volver, segundo mundo y pantalla dividida.

**Antes y después, mismo XBE y mismo sitio** (mediana de `visibility=`):
- Quieto: 15,1 a 0,03 ms; de 54 a 119 fps.
- Andando el mismo tramo: 14,1 a 1,2 ms; de 50 a 101 fps. La segunda pasada tenía los chunks ya cargados, así que esos fps favorecen al "después".
- En consola el recorrido cuesta 2,8 ms, no 15: la ganancia máxima allí son esos 2,8 ms.

**Capturas:** antes y después difieren en 609 de 1.228.800 píxeles, todos en el muñeco animado de la esquina. Dos capturas del "después" difieren entre sí en 688, en el mismo recuadro.

**Compilación:** exp y normal limpias, desde el commit y sin el código de comparación (buscado en los XBE). No las arranqué: lo probado en xemu es la build de prueba.

**No probado:** consola real; jugador real con mando (la prueba mueve al jugador y cambia bloques por código); viewer nulo; End; servidores; presión de memoria a propósito.

**Otras versiones:** `wt-164`, `wt-xbox-igualada` y `wt-opti30` tienen el mismo código. El parche no entra con `git apply` normal por una línea de contexto en `loadRenderers`; con `git apply --check -C1` entra en las tres. No aplicado ni compilado allí.

**Visto de paso, sin tocar:**
- El descarte de secciones tapadas casi no descarta: en superficie da por visibles 2693 de 2704 (99 %), porque se propaga en cualquier dirección. Limitar la dirección, como hace Java 1.8, podría ahorrar dibujo de verdad. Es otra tarea.
- Al volver del Nether sin portal cercano, la build de prueba se queda parada unos 2 minutos en un solo tick (`main still stuck 112000ms`, `vis4.txt`). No sale de este cambio, que no toca los ticks. La causa no está mirada; sospecho de la búsqueda o creación del portal (`Teleporter.cpp`). Conviene probarlo en consola.

**Registros** en `buzon-xbox/255-datos/`: `vis1.txt` (casi todo), `vis2.txt` (pantalla dividida), `vis5.txt` (vuelta del Nether); `vis3.txt` y `vis4.txt` son intentos con el reloj de la prueba mal puesto (3 cuadros tras volver, también 0 diferencias). `prueba-vis255.patch` es el código de prueba, `resumen.py` saca las medianas y `vis1-cap-*.png` son las capturas.
