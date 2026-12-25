# 231 — Texturas animadas escritas directamente en la textura swizzleada (25-12-2026)

Idea #1 del informe 229 (ClassiCube, `Graphics_Xbox.c`, BSD-3). Hecho por Claude (claude-opus-5-5).

## Qué había antes
- Lo que veía el 229 ya estaba medio arreglado: `renderTextureSubImageRgba` **no** re-swizzleaba el atlas entero en
  cada tick. Guardaba hasta 4 rectángulos sucios y, al hacer bind, `swizzleUpload` swizzleaba solo esos rectángulos con
  `XGSwizzleRect` y `D3DLOCK_NOOVERWRITE`.
- Lo que sí seguía igual: cada textura que recibía un tile animado guardaba **para siempre una copia RGBA lineal entera**
  (`t.dynamic = true`), y el swizzle pasaba por `XGSwizzleRect`, que es código MMX y obliga a hacer `_mm_empty()`.

## Qué cambia (solo `src/platform/RenderAPI_D3D8_XBOX.cpp`)
- Nuevas funciones `twiddleMasks`, `twiddleSpread` y `twiddleWrite`: el swizzle de la NV2A es un entrelazado de bits
  (bit 0 = x, luego y, alternando; cuando se acaba el lado corto, el resto de bits son del largo). Cada texel se escribe
  en `(spread(x) & maskX) | (spread(y) & maskY)`. El avance en x usa el truco de ClassiCube `(X - maskX) & maskX`.
  Va citado en un comentario (ClassiCube, BSD-3). Es solo código entero: nada de MMX/SSE2, x87 intacto.
- `writeSubImageInPlace`: `LockRect(0, D3DLOCK_NOOVERWRITE)` + escribir solo el tile + `UnlockRect`.
- En `renderTextureSubImageRgba`, se usa el camino directo cuando todo esto se cumple:
  existe la textura D3D, no es una textura reescalada (no potencia de dos), no hay ninguna subida pendiente
  (`t.dirty`), el rectángulo cae dentro de la imagen y **no es la imagen entera**. Al usarlo, se libera la copia de
  la CPU (`t.pixels`) y `dynamic` vuelve a 0.
- Todo lo demás sigue por el camino viejo, sin cambios: la lightmap 16x16 (sub-subida de la imagen entera, con su anillo
  de 3 texturas que necesita la copia), los mapas 128x128, los TextureFX que tienen textura propia, las subidas de
  imagen completa (`renderTextureImageRgba`: packs de texturas, recargas del atlas) y lo que llega antes de que exista
  el device.
- Red de seguridad: `twiddleMatchesXdk()` compara una sola vez, al primer uso, mi twiddle con `XGSwizzleRect` en
  16x16, 64x16 y 8x32. Si no cuadran, se queda el camino viejo y lo apunta en el log
  (`twiddle self-test FAILED`). En xemu sale `twiddle self-test ok`.

### Mipmaps
En Xbox no hay niveles de mip: `CreateTexture(..., 1, ...)` y tanto `renderTextureImageRgba` como
`renderTextureSubImageRgba` ignoran `level > 0`. `updateTextureSubImageRegion` calcula los mips del tile y los manda,
pero el backend los descarta, ahora y antes. Así que basta con escribir el tile del nivel 0.

### ¿LockRect espera a la GPU?
Un `LockRect` normal en la Xbox llama a `BlockOnResource` y espera a que la GPU suelte la textura. Con
`D3DLOCK_NOOVERWRITE` no espera, igual que el camino parcial de antes. Riesgo aceptado (el mismo que antes): un tile
que la GPU esté leyendo en ese mismo frame puede salir medio viejo durante un frame. En una animación no se nota.
Ahora hay un `LockRect` por tile (unos 13 por tick con todo animado) en vez de uno por bind. Con NOOVERWRITE solo
calcula un puntero, y en xemu no se nota en el tiempo (ver medidas).

## ¿Se siguen animando? Sí
- Probado en xemu: con las animaciones activadas, el agua, la lava, el fuego, el portal, la brújula y el reloj escriben
  unos 260 tiles/s por el camino nuevo. El agua se ve bien (sin texels revueltos) y cambia entre capturas.
- **Ojo, no es de este cambio:** en Xbox el perfil de rendimiento (`GameSettings.cpp:310`) arranca con
  `ofAnimatedWater/Lava = 2` (apagado), y también con fuego y portal apagados. Con las opciones por defecto solo se
  animan la brújula y el reloj. El agua y la lava se animan si el jugador las activa en Opciones (las dos pasan por el
  mismo camino nuevo). Esto ya era así antes; no lo he tocado.

## Commits (uno por rama, mismo parche; en las 3 ramas el código era idéntico)
- 1.6.4 `port164` (wt-164): `e43095b5` Xbox: write animated tiles straight into the swizzled texture
- 1.5.2 `xbox-igualada-0612` (wt-xbox-igualada): `48fcbd22` (mismo mensaje)
- 1.2.5 `opti30-erluza` (wt-opti30): `adfee829` (mismo mensaje)
- En cada rama, `git apply --check` y luego `git add` solo de ese fichero. Sin push y sin subir nada a la consola ni al
  lanzador. wt-1710 no lo he tocado.

## Medidas (xemu, 1.6.4, build con log y autopilot, mundo del barco 225, animaciones forzadas solo en esta prueba)
Un mismo XBE con un interruptor temporal (`D:\old231.txt`: camino viejo o nuevo). El interruptor y el forzado de
animaciones eran temporales y no están commiteados. Línea `xbox.tex` del Profiler:

| | camino viejo | camino nuevo |
|---|---|---|
| subidas/s | ~20 (1 por bind, rects juntados) | ~260 (1 por tile) |
| tiempo por frame (lock + escribir) | 0,00 + 0,01 ms | 0,00 + 0,01 ms (algún pico de 0,03) |
| memoria de texturas (`xbox.mem`) | 2759 KB | 2239 KB (**−520 KB**) |
| fps | 92-98 | 93-97 |

- El tiempo ya era casi nada antes (gracias a los rectángulos parciales), y en xemu el `rdtsc` no da números de una
  Pentium III, así que en tiempo no se puede decir que gane ni que pierda: los dos salen en ~0,01 ms/frame. La mejora
  medible es la **memoria**: se liberan las copias RGBA de terrain.png e items.png (256 KB cada una con el pack por
  defecto; con packs HD es 4-16 veces más). Además, ese camino ya no tiene MMX.
- Con las opciones por defecto (agua y lava apagadas), solo sube la brújula/reloj: 0-15 subidas/s.

## Qué se probó
- El twiddle, en el PC contra el algoritmo de swizzle de xemu (`generate_swizzle_masks`), escribiendo por tiles en
  16x16, 256x256, 512x256, 256x512, 64x16, 8x32 y 1024x512: cuadra en todos.
- La autoprueba contra `XGSwizzleRect` dentro del juego (xemu): ok.
- xemu 1.6.4: mundo cargado, en barco sobre agua, agua animada y bien dibujada, HUD/inventario bien, sin cuelgues
  (2 sesiones de 120 s y 2 de 75 s).
- Compilación de los presets `xbox-release-exp` y `xbox-release` con `bx164.ps1`, `bx.ps1` y `bxopti30.ps1`: las 6
  terminan con exit 0, sin errores. Los XBE de `bin/xbox*` de los 3 worktrees ya llevan el cambio, pero no los he
  copiado al lanzador ni subido.
- En 1.5.2 y 1.2.5 no lo he probado en xemu: el fichero y los callers (`RenderEngine::updateTextureSubImageRegion`,
  lightmap, `MapItemRenderer`) son los mismos que en 1.6.4.

## Riesgos en la consola real
1. Si el layout real no fuera el que creo, la autoprueba lo detecta al primer tile y vuelve al camino viejo. No se ve
   nada roto; solo sale `FAILED` en el log UDP. Es lo primero que hay que mirar en el log de la consola.
2. La memoria de texturas de la Xbox es write-combined. Las escrituras salteadas del twiddle van peor que las
   secuenciales, pero un tile de 16x16 alineado ocupa 1 KB contiguo en orden Morton, así que en la práctica se escribe
   seguido. Con packs HD (tiles de 32/64) pasa lo mismo.
3. Con NOOVERWRITE puede salir un tile medio viejo durante un frame (igual que antes).
4. Si algún código leyera `t.pixels` de una textura animada para otra cosa, ahora estaría vacío. Solo lo leen
   `swizzleUpload` (que solo corre si hay algo pendiente, y entonces se restaura de la GPU con `restorePixels`) y la
   lightmap (que no pasa por el camino nuevo).
5. Un tile que llegue mientras hay una subida completa pendiente va por el camino viejo. El siguiente ya va directo y
   libera la copia. Esto está pensado así para no pisar nada.

## Resumen
Los tiles animados se escriben directamente en la textura swizzleada con el twiddle de ClassiCube (BSD-3, citado). Ya
no se guarda la copia RGBA del atlas (−520 KB en 1.6.4 con el pack por defecto) y ese camino ya no usa MMX. El tiempo
por tick no cambia de forma medible en xemu (ya era ~0,01 ms). Las animaciones se siguen viendo igual, pero en Xbox el
agua y la lava vienen apagadas por defecto en Opciones (ya era así). Commits: 1.6.4 `e43095b5`, 1.5.2 `48fcbd22`,
1.2.5 `adfee829`. Falta probarlo en la consola real y mirar en el log UDP que sale `twiddle self-test ok`.
