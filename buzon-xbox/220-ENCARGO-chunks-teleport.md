# 220 — Chunks que no cargan tras teletransportarse (1.6.4, servidor)

Usuario 17-12: en su servidor 1.6.4 (:25574), al teletransportarse a veces algunos chunks no aparecen y hay que
volver a teletransportarse. Además (buzon 211) la cola de chunks por construir nunca baja: ~4 ms por frame
construyendo y la cola no se vacía. Tarjeta `estado/todas-chunks-cola*.json`.

## Qué averiguar
1. ¿Llegan los chunks? Paquetes 51 (MapChunk) / 56 (MapChunks bulk) tras el tp: ¿el servidor los manda y el cliente
   los descarta (p. ej. chunk "ya cargado", unload 51 con flag, orden unload/load cruzado), o no los manda?
2. ¿Se cargan en el ChunkProvider pero no se marcan para construir malla (RenderGlobal / WorldRenderer dirty)?
3. ¿Por qué la cola de construir nunca baja (100-228)?

## Dónde
- wt-164 (rama port164). Red: NetClientHandler (handleMapChunk*, handlePreChunk/unload), ChunkProviderClient,
  WorldClient. Render: RenderGlobal (cola de WorldRenderer, markBlocksForUpdate), lo que diga el informe 211.
- Servidor de prueba propio para reproducir: copia aparte de `servidor-1.6.4-prueba` en otro puerto (NO tocar el
  del usuario :25574 ni el 1.20.1 :25569). xemu con BUILD.lock. Comandos tp por RCON del servidor de prueba.

## Reglas
- BUILD.lock antes de compilar/xemu. Comentarios WHY. Commits por fichero, sin -a. Nunca /fp:fast.
- Si el arreglo aplica a 1.5.2 (wt-xbox-igualada) y 1.2.5 (wt-opti30), portarlo y anotar hashes.
- Informe en `220-INFORME.md`: causa, arreglo, commits por rama, cómo se probó.
