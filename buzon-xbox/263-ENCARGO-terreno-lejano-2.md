# 263 - Terreno lejano, segunda parte (lejos-1710)

Revisado por Claude: diff de 335c2e88 y eb8c6fb3, capturas r3 y numeros de r3 con resumen262.py: aceptado como prototipo.
Sigue en `wt-1710-lejos`, rama `port1710-lejos`. No juntar con port1710 ni copiar al lanzador ni a la consola.

Por orden:
1. **Boton en Opciones > Video** (Java y Legacy): "Terreno lejano: No / 3 / 4 chunks", con el cambio al momento y guardado
   en options.txt. Apagado de serie. Textos en todos los idiomas que ya tiene el juego.
2. **Tirones de 19-39 ms** al hacer una malla lejana: averiguar que parte es (leer, montar, reservar memoria, pedir chunk)
   y repartirla en varios cuadros. Meta: ningun paso lejano de mas de 4 ms en xemu.
3. **Bajo tierra** no dibujar ni pedir terreno lejano si la superficie no se puede ver (ahora se dibuja siempre).
4. **Rendijas claras** en las copas y bordes sin arboles.
5. **Probar** oceano, desierto, nieve, noche, un pack de texturas y un servidor. Los servidores del usuario (25565 y 25569)
   NO se tocan: si hace falta uno, levanta el tuyo en otro puerto y cierralo al acabar.
6. Semillas: comparar el terreno con la opcion encendida y apagada (misma semilla, mismos chunks, 0 bloques distintos).

Reglas: candado BUILD.lock; solo tu xemu, 64 MB, puerto 9998; nada de /fp:fast ni SSE2; comentarios del porque;
git add por fichero; push solo a `xbox`. Que cada prueba dure lo justo.
Ojo: en `port1710-vis` se esta cambiando PcLegacyMeshScheduler.cpp (turnos para las secciones del borde); no lo toques.
Informe: `263-INFORME-terreno-lejano-2.md`, separando lo medido de lo calculado y lo que no se probo.
