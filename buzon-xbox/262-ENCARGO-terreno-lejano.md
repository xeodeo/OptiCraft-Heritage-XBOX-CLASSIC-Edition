# 262 - Terreno lejano barato en la Xbox (28-12-2026)

**Pedido del usuario:** "yo lo que quiero es ver mas lejos, si toca reinventar el motor grafico... se hace peor, solo 2 chunks fuerte, por ahi hasta 4 ya pro". Es decir: 2 chunks a cada lado con todo el detalle y de ahi hasta 4 (o mas) dibujado mas simple. Idea de partida: Distant Horizons / Sodium (informe 258), sin copiar codigo.

## Medido en su consola (1.7.10 8cb2c6df, 720p, netlog.txt desde la linea 839027)
| Distancia | fps (mediana) | visibility= | libre (mediana) | secciones sin construir |
|---|---|---|---|---|
| 2 chunks (32 bloques, 5x5 columnas) | 56,5 | 2,8 ms | 9,9 MB | 0 |
| 3 chunks (48 bloques, 7x7) | 43 | 6,4 ms | 5,5 MB (min 4,9) | 541 de 784 |
- Con 3 chunks entra "pressure=soft" casi siempre: la malla lejana casi no llega a salir. Lineas 842150 a 842530.
- `visibility=` ya esta arreglado en port1710 (`port1710-vis` juntado hoy, ce2c7748). NO medido aun en consola.

## Que hacer
1. Encontrar por que se quedan ~540 secciones sin construir (memoria, presupuesto de malla, orden de la cola, secciones vacias que se cuentan). Con numeros. Puede ser lo mas rentable.
2. Disenar el terreno lejano: por columna y a partir de N chunks, una malla simplificada (p. ej. mapa de alturas de 2x2 o 4x4 bloques con color/textura por celda, sin cuevas, plantas ni caras interiores). Decir KB por columna, triangulos, ms de CPU para hacerla y como se une con lo cercano (sin huecos ni parpadeos).
3. Decir de donde salen los datos: columnas ya cargadas (radio 5) o algo guardado mas compacto. RAM total antes y despues con 4 chunks.
4. Prototipo en worktree propio `wt-1710-lejos`, rama `port1710-lejos` desde `port1710` ce2c7748, detras de una opcion apagada por defecto. Medir en xemu a 64 MB: 2 chunks, 4 chunks normal, y 2 + lejano hasta 4. Capturas de la misma escena.

## Reglas
- No cambia el terreno de ninguna semilla. x87, sin SSE2 ni /fp:fast. Guardas `PLATFORM_XBOX`. Comentarios WHY en ingles.
- Candado `buzon-xbox/BUILD.lock` para compilar y xemu, uno a la vez. **La release va primero**: si el candado lo tiene "claude principal", esperar. Solo el xemu propio, por id. Logs al 9998, nunca al 9999.
- No tocar otros worktrees, servidores, firewall ni la consola. No publicar nada. `git add` por fichero; push solo a `xbox`.
- Separar medido, visto en codigo y supuesto. Los ms de xemu son orientativos.
- Informe: `buzon-xbox/262-INFORME-terreno-lejano.md`. Parar tras los puntos 1 a 3 si el diseno no cabe en memoria, y decirlo.

## Comentario del usuario (28-12 20:52), con foto de tu xemu: "vi unos loads raros"
Es el terreno lejano. En `r1-cap-lejos.png` cada arbol lejano sale como un muro de hojas estirado desde la copa hasta el suelo, y tapa la ladera de tierra que se ve bien en `r1-cap-4.png` (mismo sitio).
Corregir: el suelo se hace con la altura del terreno SIN contar hojas ni troncos, y la copa va aparte como una caja flotante (cara de arriba, lados solo de la altura real de las hojas y cara de abajo), con un tronco simple si cabe. Las paredes del suelo llevan la textura del lado del bloque (tierra, piedra), no la de arriba. Decir cuanto suben los quads y los KB por columna, y repetir las capturas del mismo sitio junto a `cap-4`.
