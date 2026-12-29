# 258 - Sodium 0.4.10 y Nvidium 0.1.15: ¿ayudan a usar mejor la GPU? (28-12)

Descompilados con `mcp-diff/tools/vineflower.jar` en `mcp-diff/sodium-0410` y `mcp-diff/nvidium-0115`. Solo lectura: nada cambiado en el juego.

## Dónde se va el tiempo (netlog de la consola, medianas)
| | 1.7.10, por debajo de 55 fps | 1.2.5, por debajo de 55 fps |
|---|---|---|
| ticks | 3,9 ms | 3,8 ms |
| construir trozos (build) | 3,0 ms | 3,6 ms |
| luz (lighting) | 1,8 ms | 2,5 ms |
| visibilidad | 3,0 ms | 2,7 ms |
| repetir listas (replay) | 1,5 ms | 1,1 ms |
| **esperar en present** | **0 a 0,1 ms** | **0,3 ms** |

Cuando baja de 60, la CPU casi no espera a la GPU en `present`: **frena la CPU**. No es una medida directa de la GPU
(podría haber esperas dentro de un Lock) y falta repetirla con el shader completo.

## Nvidium
Todo va por mesh/task shaders de NVIDIA (`GL_NV_mesh_shader`), que la NV2A no tiene. Nada que portar.
Su idea de dejar que la GPU diga qué trozo se ve existe en la Xbox (`BeginVisibilityTest`), pero la respuesta llega tarde,
hay que dibujar cajas de más, y la caché de secciones visibles (render-oldgen, port1710-vis) ya quita casi todo ese coste.

## Sodium
Ya lo tenemos: trozos descartados por visibilidad (grafo), vértice compacto (16 bytes; el suyo 20), buffers compartidos
(sus "arenas"), trozos ordenados de cerca a lejos.

Ideas que sí valen:
1. **Animar solo las texturas que se ven** (`RenderSection.java:112`, `SpriteUtil.markSpriteActive`). Quita CPU. `dynTex` en los
   tirones del registro: 1,8 ms (1.7.10, 7 muestras) y 0,9 ms (1.2.5, 36 muestras) por tick; son pocas, medir antes. OJO: al
   volver a verse, la animación debe ir por el fotograma que toca, no por donde se paró.
2. **Caras agrupadas por dirección** (`RegionChunkRenderer.java`): no manda las caras que miran al otro lado. Menos vértices
   para la GPU, pero más llamadas para la CPU. PS2 y Wii ya lo hacen aquí (`PLATFORM_FACE_CULL_EYE_MARGIN`).
3. **Bloques macizos aparte de los recortados** (`BlockRenderPass`: SOLID sin prueba de alfa). La GPU podría descartar antes los
   píxeles tapados. Hoy van juntos.

## Recomendación
Orden: 1, después 3 y 2 solo si la medida con shader enseña que la GPU frena. La 2 y la 3 son la base para un shader más pesado.
Después de la release. Licencias: las dos LGPL-3; usar la idea con código propio.
