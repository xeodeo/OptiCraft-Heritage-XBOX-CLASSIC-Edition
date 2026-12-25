# 226 — Informe: arreglos de juego de la Xbox pasados a la PS2 1.5.2 (25-12-2026)

agy (Claude Opus dentro de agy) hizo los 8 cherry-picks y se quedó sin cuota antes de escribir el informe; lo
cierra Claude. Rama `port152-erluza-0612` (wt-152-ps2), push a `xbox`.

| Xbox | PS2 | Qué |
|---|---|---|
| 5f3acfe7 | e58f0c95 | semillas iguales a Java (cofres, fortaleza Nether, stronghold) |
| 9d8243e8 | 7146f2c7 | espacios duros en la fuente |
| 171a5f0d | 6aefcedc | manzana dorada encantada se gasta |
| efa57d56 | eeb85a7e | cristal de colores en pasada translúcida |
| dd603c08 | 8de0699b | cristales tintados transparentes como objeto |
| 93c34173 | 5a733613 | a mano: solo el salto de renderers envueltos en markRenderersInRange (guarda XBOX o PS2); el resto es de Xbox |
| 4f9085ba | cae64202 | cofres de Navidad |
| 8075d652 | bbda749e | PS2 gana: sin mallas/partículas/lluvia detrás de un contenedor abierto y sin columna de lluvia en la cámara. No: radio 4 a 720p ni color de nubes (PS2 no dibuja nubes) |

- Compila (`cmake --build build/ps2-release`, sin trabajo pendiente tras el último commit; ELF 25-12 11:02).
- Revisado por Claude: 5a733613 y bbda749e (los resueltos a mano), correctos.
- Sin probar en PCSX2 ni en la PS2 real. El ELF no se ha copiado a la USB (no estaba puesta).
