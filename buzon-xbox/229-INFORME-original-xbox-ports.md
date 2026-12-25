# 229 - Informe: lista original-xbox-ports (GTTeancum)

Fecha: 25-12-2026. Solo investigación, no se ha tocado código.
Fuente: https://github.com/GTTeancum/original-xbox-ports (172 registros, revisados el 17-12-2026; nuestra OptiCraft ya sale en la lista como "Distributed", v1.3).

La lista solo recoge **juegos portados**: no trae emuladores, gestores de memoria ni librerías sueltas. De unas 70 entradas con código, solo una docena hacen algo que nos sirva. Casi todas las de nxdk (pbkit/XGU, lwIP, AC97 directo) usan otra pila que la nuestra (XDK + D3D8 + XNet + DirectSound), así que de ellas sirven las ideas, no el código.

Antes de buscar comparé con lo que ya tenemos en `src/platform/RenderAPI_D3D8_XBOX.cpp`: vértices compactos SHORT4/NORMSHORT2, swizzle con `XGSwizzleRect`, VertexPool con fences, QUADLIST, VS2022 con `/arch:SSE`, deflate `Z_BEST_SPEED` en regiones. Nada de eso hace falta copiarlo.

---

## Repos útiles

### 1. ClassiCube (cliente Minecraft Classic, Xbox con nxdk) - **BSD-3 (propia)**
- `src/xbox/Graphics_Xbox.c`: `TwiddleCalcFactors` + `Gfx_UpdateTexture` (unas 40 líneas). Escribe un trozo (p. ej. un tile de 16x16) **directamente en la memoria ya swizzleada** de la textura, con máscaras de bits. Sin copia lineal en la CPU, sin re-swizzlear el atlas entero y sin MMX.
- Para nosotros: en `renderTextureSubImageRgba` hoy guardamos una copia RGBA del atlas para siempre (`t.dynamic = true`; con el atlas de 1.5.2 son 0,25-1 MB) y, en cada tick con agua/lava/fuego/portal, `swizzleUpload` vuelve a swizzlear **el atlas entero** con `XGSwizzleRect` (que es MMX y por eso necesita el `_mm_empty()`). Con el twiddle de ClassiCube basta un `LockRect` y escribir solo los tiles animados. El orden de la Xbox es "YX" (lo dice el propio fichero). Ojo con los mipmaps: el nivel 0 sí, los demás habría que regenerarlos o no tenerlos.
- Ataca: tiempo de CPU por tick, memoria (se libera la copia del atlas) y el riesgo MMX/x87.
- Esfuerzo: bajo (medio día). Hay que comprobar en la consola si `LockRect` espera a la GPU; si hace falta, usar `D3DLOCK_NOOVERWRITE` y aceptar como mucho un frame con el tile a medias.
- El resto (pbkit, lwIP, shaders Cg, fog NV2A) no aplica: usamos D3D8 del XDK.

### 2. TheForceEngineXbox (Dark Forces, XDK 5558 + VC71) - **GPL-2.0**
- `TFE_RenderBackend/renderBackend_xbox.cpp:2400`: `SetPushBufferSize(1024*1024, 32*1024)` antes de crear el device. Perfect-Dark-X (pbkit, MIT) también usa un push buffer de 1 MiB y dice que eso les quitó un cuelgue al arrancar.
- Para nosotros: no llamamos a `Direct3D_SetPushBufferSize`, así que va con el valor por defecto. Todo lo que pintamos con `DrawVerticesUP` (entidades, GUI, Tessellator, partículas, pantalla partida) copia los vértices dentro del push buffer; si se llena, la CPU se queda esperando a la GPU. Habría que probar 1 MB y 2 MB y, por separado, el tamaño del kickoff (16 o 32 KB).
- Ataca: tirones de render en escenas con muchas entidades o en pantalla partida. Gasta entre 0,5 y 1,5 MB más de memoria contigua.
- Esfuerzo: muy bajo (una línea en `Display_xbox.cpp`, antes de `CreateDevice`); lo caro es medirlo en la consola.
- También usan `D3DFMT_P8` (texturas con paleta, 1 byte por píxel). No sirve para el atlas de terreno (tiene más de 256 colores); solo valdría para GUI o fuentes de 1 color. Su `filewriterAsync_xbox.cpp` en realidad es síncrono: no aporta nada para el autosave.

### 3. ioQuake3-Xbox (nxdk) - **GPL-2.0** (compatible con nuestra GPL-2)
- **Sonido en ADPCM** (`code/client/snd_adpcm.c`, en su README "mono sounds stored as ADPCM"). En el XDK es aún más fácil: DirectSound reproduce `WAVE_FORMAT_XBOX_ADPCM` (4:1) **por hardware**.
  - Para nosotros: `SoundManager_XBOX.cpp:getSfxSample` decodifica Vorbis con stb_vorbis **en el hilo del juego** cada vez que un sonido no está en la caché de 1 MB, y cada vez hace un `XPhysicalAlloc`/`XPhysicalFree` de tamaño variable, lo que fragmenta la memoria contigua. Si los sonidos van ya convertidos a XADPCM en el pak (igual que en PS2 con los .adp), no hay que decodificar nada, caben 4 veces más sonidos en la misma caché y se puede reservar un único bloque al arrancar.
  - Ataca: tirones sueltos al sonar algo nuevo (explosiones, mobs) y fragmentación de memoria.
  - Esfuerzo: medio. Hace falta una herramienta que convierta (el XDK trae `xbadpcmencode`/`XbAdpcm`, o un codificador IMA a mano) y otra rama del cargador. La música puede seguir en Vorbis por streaming.
- **Presupuesto de memoria medido** (`code/sys/xbox_boot.c` y la tabla del README: hunk 20 MB, zone 8, sonido unos 3, texturas 6, "retuned against measured heap reports on hardware"). La idea: un tope fijo por subsistema y un informe del heap en la consola real, no a ojo.
- Codificador DXT1/DXT5 al cargar (`xbox_nv2a_dxt.c`, basado en stb_dxt). Para el atlas pixel-art no vale (estropea los tiles de 16 px); solo serviría para packs HD o fondos de menú.

### 4. Perfect-Dark-X (nxdk) - **MIT**
- Ideas de memoria, no código: no tener datos enormes cargados en RAM (el instalador del PC saca un árbol suelto para no cargar la ROM de 32 MB) y una prueba de fragmentación: después de 5 pausas en 720p comprueban que todavía se pueden reservar **4 MiB contiguos**. Copiar esa prueba: tras N entradas y salidas del mundo o de dimensión, intentar un `XPhysicalAlloc` de 4 MB y apuntarlo en el log UDP.
- Ataca: presión de memoria y fragmentación (los cierres raros tras jugar mucho rato). Esfuerzo: bajo.

### 5. OpenJKDF2ogx (Jedi Knight, XDK con FakeGL) - **permisiva tipo 0BSD/ISC** (el código; los datos son de Lucasfilm)
- `src/Platform/Xbox/xbox_systemlink_probe.c`: System Link entre Xboxes con WinSockX: descubre partidas por `SO_BROADCAST`, `XNetCreateKey`/`XNetRegisterKey`, `XNetXnAddrToInAddr`, puertos fijos y timeouts.
- Para nosotros no es rendimiento: es una referencia por si algún día queremos "Abrir a LAN" y encontrar servidores entre Xbox, o Xbox con PC (la Java 1.5.2/1.6.4 anuncia las partidas por multicast 224.0.2.60:4445). Hoy no hay nada de esto en `XboxNetwork.cpp`. Esfuerzo: medio-alto.
- `xbox_splitscreen.c` (45 KB): por si interesa comparar con `XboxSplitScreen.cpp`; no lo he revisado a fondo.

### 6. XBCraft (clon de Craft, XDK/RXDK) - **sin licencia** (todos los derechos reservados: solo ideas, nada de código)
- `chunkcache.cpp`: un único fichero con una tabla hash dentro (p,q → offset) y chunks comprimidos con RLE escritos con `WriteFile` a pelo. Unos 4-8 KB por chunk y nada de zlib.
- Para nosotros: solo merece la pena si los 58-70 ms del autosave se van en el deflate. Romper el formato de región de Java no compensa; antes que eso, comprimir en el hilo de trabajo y dejar al hilo principal solo el `WriteFile`. Su `ftol2.cpp` (`_ftol2_sse` con FISTP para Pentium III) ya no nos hace falta con VS2022 `/arch:SSE`.
- Lo honesto: va a 60 fps con **distancia de visión 2** y una generación muy simple. No es un rival técnico ni nos da nada para generación, cuevas o decoración.

### Revisados y que no sirven
- **xMinecraft** (Beta 1.7.3 con JVM propia, RXDK): solo lee .class/.jar; el JIT está sin hacer. Nada útil.
- **Half-LifeX / D3DQuakeX** (brentdc, FakeGL sobre D3D8): sin licencia declarada; solo funciona en Xbox de 128 MB (la versión de 64 MB quitaba las texturas de los modelos). Nuestra capa D3D8 ya va más allá.
- **OpenRedFaction**: tiene presupuestos de memoria en `docs/ARCHITECTURE.md`, pero dice que son "initial, not proof of fit". Aún no aporta nada.
- **AssaultCube-nxdk, Neverball-nxdk**: lwIP y nxdk, otra pila. Sin licencia clara en el port.
- **OpenLara** (BSD-2, XDK D3D8): vértices SHORT4/NORMSHORT4/PBYTE4 y `XGSwizzleRect`, que ya tenemos. Su `main.cpp` reserva el buffer de audio con `XPhysicalAlloc` y usa `XLaunchNewImage` para volver al dashboard, que también hacemos ya.
- **Team-Resurgent (RXDK, ports de decomps N64)**: un XDK reconstruido con compilador moderno; nosotros ya compilamos con VS2022. Los ports de N64 no tienen nada de voxel.
- **Dethrace-X**: GPL-3, que no se puede mezclar con nuestra GPL-2 (solo v2).

### Lo que ningún repo de la lista resuelve
La decoración del Nether (112 ms), los ticks aleatorios (14-32 ms), la generación de cuevas y superficie (~30 ms por chunk) y el mallado de chunks son problemas propios de la lógica de Minecraft, y nadie en la lista tiene algo parecido a nuestra escala. Además estamos obligados a que el terreno sea idéntico al de Java para cada semilla (nada de `/fp:fast` ni de cambiar el ruido), así que el ruido simplex de Craft o ClassiCube no se puede usar. Una idea propia, sin ejemplo en la lista: grabar el dibujo de los chunks estáticos con los push buffers del XDK (`BeginPushBuffer`/`RunPushBuffer`) para gastar menos CPU por draw call. Nadie de la lista lo usa y está sin probar.

---

## Top 5 ideas (por beneficio/esfuerzo)

1. **Actualizar solo los tiles animados dentro de la textura ya swizzleada** (twiddle de ClassiCube, BSD-3). Deja de re-swizzlear el atlas entero en cada tick, libera la copia RGBA del atlas (hasta 1 MB) y quita el MMX de ese camino. Esfuerzo bajo.
2. **Probar `Direct3D_SetPushBufferSize` a 1-2 MB** (TFE, GPL-2; Perfect-Dark-X). Una línea; medir los ms de render en pantalla partida y con muchas entidades. Esfuerzo muy bajo.
3. **Sonidos en XADPCM dentro del pak** (idea de ioQuake3-Xbox; en el XDK lo decodifica el hardware). Quita el stb_vorbis síncrono del hilo del juego y la rotación de `XPhysicalAlloc`. Esfuerzo medio.
4. **Presupuesto de memoria medido y prueba de 4 MiB contiguos** (ioQuake3-Xbox y Perfect-Dark-X). Un tope fijo por subsistema, un informe del heap por UDP y una comprobación de fragmentación tras cambiar de mundo o dimensión. Esfuerzo bajo-medio.
5. **Autosave: comprimir fuera del hilo principal** (empujado por XBCraft, que guarda sin zlib; su código no se puede usar). Primero medir si los 58-70 ms se van en el deflate o en `WriteFile`; si es el deflate, comprimir en el worker. El RLE propio, solo como último recurso. Esfuerzo medio.

Extra, como función nueva y no como rendimiento: descubrir partidas en LAN con WinSockX broadcast, tomando como referencia el System Link de OpenJKDF2ogx (licencia permisiva).

## Resumen
La lista sirve poco para nuestros cuellos de botella grandes (generación, decoración, ticks): ningún port hace nada comparable y la paridad de semilla impide usar sus generadores. Sí deja tres arreglos baratos y concretos para el render, el sonido y la memoria: la actualización parcial de texturas swizzleadas de ClassiCube, el tamaño del push buffer y los sonidos en ADPCM. Además, dos costumbres de medición: un presupuesto de memoria por subsistema y la prueba de 4 MiB contiguos. Licencias: ClassiCube BSD-3, OpenLara BSD-2, Perfect-Dark-X MIT y OpenJKDF2 permisiva se pueden usar tal cual; ioQuake3-Xbox y TFE son GPL-2, compatibles con la nuestra; XBCraft, Half-LifeX y D3DQuakeX no tienen licencia (solo ideas); Dethrace-X es GPL-3 (no mezclar).
