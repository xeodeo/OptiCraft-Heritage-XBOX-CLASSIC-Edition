# 223 — Qué falta (24-12-2026): 1.6.4, Xbox frente a PS2, 1.2.5

## Ramas oficiales (todas con push a `xbox`)
- 1.6.4 `port164` (wt-164): bc99275e + cofres de Navidad 3a7d9ade (+ tanda 3 de la auditoría en marcha, informe 224).
- 1.5.2 `xbox-igualada-0612` (wt-xbox-igualada): 4f9085ba (cofres de Navidad).
- 1.2.5 `opti30-erluza` (wt-opti30): 9677b244.
- PS2 1.5.2 `port152-erluza-0612` (wt-152-ps2): 35bd680f (parada desde el 10-12).

## Confirmado por el usuario hoy (24-12)
Nubes negras, cristales tintados en inventario/mano/suelo, admin Wurst (de momento), caballos/burros/mulas en
servidores modernos (1.20.1), chunks tras teletransportarse, 1.6.4 en servidores 1.2.5 y 1.5.2, superplano en
multijugador.

## Probado y quitado hoy
- Hilo de chunks de la experimental a menos prioridad (9bb1ec47): el usuario lo notó peor, revertido (bc99275e).
  Lo que de verdad da los tirones grandes es decorar chunks nuevos en el hilo principal (chunkUnload genPop 30-100 ms):
  árboles, menas, lagos. Mejorarlo sin cambiar el terreno de la semilla = estudio aparte, medir antes.
- El zombi bebé no se quema al sol: correcto, Java 1.6.4 lo excluye (`!isChild()` en EntityZombie.java:88).

## 1.6.4: qué falta
1. Auditoría 210 contra Java: hecha. Arreglado tanda 1, 2 y menores (6487a0e8, 9510dac7, 35143806, 992c065e,
   404ce0db, a4c860b9, b58b425f). Tanda 3 HECHA (informe 224, fb899580 beeb7a03 ec7fbce3): barca y vagoneta como 1.6.4, cabeza de pistón en
   creativo se lleva la base; repetidores/comparadores era falso positivo. Por probar en consola. Se queda fuera a propósito: lava que se
   retira (medir en el Nether antes) y estadísticas de daño ×10 (cambian partidas guardadas).
2. Por probar en consola: zombis que te ven de lejos (fps con muchos de noche), lobo domado, tooltip "+N Daño de
   ataque" (tarjeta 164-auditoria-tanda2); mobs/pociones de la fase 5 (164-f5-mobs-pociones); cofres de Navidad.
3. Admin Wurst: pasarlo a 1.5.2 y 1.2.5 (el usuario dijo "bien de momento").
4. Traductores: claves de chat sin traducir (commands.summon.success), sin probar 1.9.x/1.12/1.12.1,
   PreFlattening ignora "Set Held Item", arenisca cincelada blanca en la tabla del pak, herramientas dañadas desde
   creativo sin NBT a 1.13+.
5. 1.6.4 no existe en PS2 ni en 1.2.5: todo lo de la 1.6.4 queda para cuando se empiece una PS2 1.6.4.

## Lo que tiene la Xbox y le falta a la PS2 1.5.2
Todo por cherry-pick desde `xbox-igualada-0612` (detalle y hashes en PLATAFORMAS-QUE-HACER.md, tabla del 15-12 y
resúmenes del 16-12 y 17-12):
- Red nativa 1.5.2 (protocolo 61) fase A y fase B+C; criaturas por versión 393-777; bichos que se mueven en 1.13+.
- Reaparecer en servidores 1.3-26.x; capas de aire (bad allocation 1.13+); chat y /comandos 1.19+; creativo con
  /gamemode en 1.13+; cofre que suena doble en servidor.
- Cristal de colores transparente (efa57d56) y cristales tintados como objeto (dd603c08).
- Semillas iguales a Java (5f3acfe7), espacios duros en la fuente (9d8243e8), manzana encantada (171a5f0d).
- fps lluvia/inventario/nubes (8075d652, cambiando las guardas a PS2), chunks tras teletransporte (93c34173).
- Traductor PreFlattening (214) y soltar objetos/creativo en traductores (217).
- Cofres de Navidad (4f9085ba).
- Nether y End generados por partes; tanda Xbox del 10-12; ELF nuevo a la USB.
- PS2 propio pendiente: ps2TcpConnect sin timeout, build experimental con hilo único de E/S, cuelgue en Paper
  1.12.2 (grave, para después), lag del inventario creativo, cuelgue del render al entrar a un mundo (en marcha).

## Lo que tiene la PS2 y no la Xbox
Nada de juego. Comparado commit a commit (últimos 25 de la rama PS2): todo está en la Xbox 1.5.2 salvo lo que es
solo de PS2 (sonidos del escudo, cambio de mano en la cruceta izquierda, lava sin cargar chunks vecinos: la Xbox lo
tiene en 567ab2cc), logo propio, atlas CT16, IOP.

## Xbox 1.2.5: qué falta
Portar lo de la 1.5.2 que aplica (PLATAFORMAS tabla 15-12: reaparecer, capas de aire, chat 1.19+, criaturas
adaptadas a formato 29, cofre doble, creativo 1.13+, rótulo 16:9). Por probar: colores en packs, huevo de dragón,
reverificación tras el merge. Cofres de Navidad no (Java 1.2.5 no los tiene).

## Servidores abiertos ahora (no apagar sin preguntar)
1.20.1 :25569 (15 caballos/burros/mulas en 216 101 -462, forceload, día fijo) y 1.2.5 :25565.
- 25-12: hallazgo del agente 1.7.10: en x87 (Xbox) una expresión float pasada a double se saltaba el redondeo a float y movía bordes de cueva (arreglado en Terrain1710 con rf()). REVISAR si MapGenCaves de 1.6.4/1.5.2/1.2.5 tiene lo mismo en la Xbox (semilla distinta a Java en cuevas).
- 25-12: hallazgo gen-1710-b: MSVC evalúa en otro orden 'x + nextInt(a) - nextInt(b)' (C++ no fija el orden) -> posiciones distintas a Java. En 1.7.10 arreglado (28 sitios). REVISAR en 1.6.4/1.5.2/1.2.5: ChunkProviderHell.cpp:157-159, WorldGeneratorBonusChest.cpp:35-37, World.cpp:8138 (cofre bonus), EntityBat.cpp:162 y WorldGen*.cpp (grep 'nextInt(...) - ...nextInt('). Sin tocar aún.
- 25-12: juego-1710 (6692cfea) halló: las texturas conectadas (CTM) solo se construían al cambiar pack/opción, con el pack por defecto NO salían tras arrancar. En 1.7.10 arreglado (se construyen con el primer mundo). Mismo fallo en 1.6.4 y 1.5.2: PORTAR.
- 25-12 18:45 POSIBLE FALLO REAL exp (1.6.4 y quizá 1.5.2/1.2.5): bloques del mundo normal dentro del Nether vistos en xemu con el hilo NUEVO APAGADO -> el planificador async del mundo normal tenía async=9 queued=10 al saltar al Nether (235 r1-sync línea 301); sus resultados se publican en el Nether. Arreglo propuesto: etiquetar resultados con el mundo y tirarlos si cambió. A las 21:02 agente para esto (prioridad). NO hibernar (usuario).
- 25-12 gen-1710-b (port1710 15769e39/484f8263) halló 3 fallos del motor que seguramente están en 1.6.4/1.5.2/1.2.5: (1) tabla de giro de ganchos/BlockDirectional en StructureComponent (rotaciones 1 y 3) -> templos de jungla con ganchos/trampas mal orientados; (2) gancho de cuerda que se empareja en onBlockAdded (Java no); (3) BlockReed NO acepta arena (en Java la caña de azúcar va sobre arena junto al agua) -> wt-164 confirmado sin arena. PORTAR a las 3 tras revisar.
