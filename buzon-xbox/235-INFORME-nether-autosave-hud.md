# 235 — Nether, autoguardado y tirón del HUD (1.6.4, wt-164-opt)

## TRASPASO 25-12 noche (leer primero)

**Verificado y en `port164-opt`:**
- e6a16c65: autoguardado. En el hilo principal, de 35-70 ms a 1,7-9 ms.
- 1f44a76d: HUD. El hud=49 era cargar el icono de guardado; ya no aparece.
- Más la medición: 81c1c794, 05c58bb8, 8019f6f4.

**NO verificado, sacado de `port164-opt`:** el hilo de terreno del Nether (b65fffd6) y `isBusy` (96a4e7aa) quedan en la rama **`port164-opt-nether-wip`**. Las medidas de abajo son de esa rama y siguen valiendo, pero no se mezcla hasta aclarar lo siguiente.

**Bloques del mundo normal dentro del Nether (lo vio el usuario en mi xemu, 16:58-17:16): SIN EXPLICAR del todo.**
- Lo que vio: raíles, tablones, piedra con minerales, agua, telarañas, un cofre. Es una mina abandonada o terreno del mundo normal dentro de chunks del Nether.
- Fue la ISO `OptiCraft_sync.iso`, o sea **con el hilo nuevo APAGADO** (camino viejo del Nether, más mis cambios de caché, del autoguardado y del arnés).
- Pista principal, en el log de esa pasada (r1-sync, línea 301): justo después de pasar al Nether, el hilo de chunks del **mundo normal** dice `async=9 queued=10 adopted=11`. Tenía peticiones en marcha cuando cambió la dimensión y adoptó 11 chunks ya estando en el Nether.
- **Hipótesis (a), la más probable:** esos chunks del mundo normal se publican en el ChunkProvider del Nether. El arnés manda al jugador al Nether a los 60 ticks de un mundo recién creado (`usePortal(-1)` sin portal real), justo cuando ese hilo va lleno. La revisión exp (236) ya avisó de "entradas viejas en la cola tras teletransporte". Si es esto, puede pasar en la consola al cruzar un portal en la build exp, y es un fallo de port164, no de esta rama.
- **Otras hipótesis:**
  - (b) el viaje del arnés no limpia cachés y renderizadores como el viaje por portal de verdad;
  - (c) mis cambios guardan chunks del Nether en las regiones del mundo normal. Lo veo poco probable: el level.dat va aparte y los chunks siguen el mismo camino.
- **Cómo probarlo mañana:**
  1. Mismo arnés con port164 SIN cambios (exp) y con esta rama, hilo encendido y apagado; captura del mismo sitio en cada caso.
  2. Esperar unos 600 ticks antes de `usePortal` (en `autopilotNetherTick`, Minecraft.cpp): si desaparece, apunta a (a).
  3. Cruzar un portal de verdad.
  4. Arreglo si es (a): etiquetar cada resultado de ChunkGenerationScheduler con el mundo o la dimensión y tirarlo si el mundo cambió. Que vaya en su propio commit, en port164.
- No llegué a mirarlo antes de cerrar porque los avisos me llegaron tarde (los leí al final); perdón por eso.

**Otros pendientes:**
- La prioridad baja del hilo del Nether repite la idea revertida en bc99275e. Aquí va acompañada de préstamo explícito de CPU, pero hay que medirla contra la referencia de 60 fps con niebla y nubes, y mirar que no haya más chunks tarde. Si molesta, quitar la prioridad baja y dejar solo el préstamo.
- Las builds de release exp y normal se compilaron al final (con la rama wip); no se ha subido nada.

Hecho por claude-opus-5-5. Rama `port164-opt` (sale de port164 e43095b5), worktree `wt-164-opt`.
**Sin push y sin subir a la consola.**

## Punto de partida (log de la consola, netlog.txt desde la línea 1172139)

1.6.4 experimental en el Nether: media de 51 fps, mínimo 23. Tirones:
- generación y decoración del Nether en el hilo principal: 21-112 ms;
- autoguardado: 35-70 ms;
- un `hud=49` y un `dynTex=39` al entrar al mundo.

## Commits

| commit | qué |
|---|---|
| 81c1c794 | (cherry-pick de 8427b830) `-DXBOX_NETLOG_PORT` para builds de prueba |
| 05c58bb8, 8019f6f4 | medición: log `nether.main`, prueba automática del Nether (autopilot `D:\nether.txt`) |
| 1f44a76d | HUD: precargar las texturas del icono de guardado |
| e6a16c65 | autoguardado: level.dat en el hilo de IO y chunks de uno en uno por tick (exp) |
| 96a4e7aa | `ThreadedFileIOBase::isBusy()` |
| b65fffd6 | Nether: terreno en un hilo aparte y decoración solo con sus vecinos listos (exp) |

## Cómo se ha medido

Una sola build de prueba (exp + autopilot) da dos ISO:
- la normal, con el hilo del Nether;
- `OptiCraft_sync.iso`, que lleva `D:\nether_sync.txt` y apaga el hilo (el camino de antes).

El autopilot crea el mundo `nether235` (semilla 2351225), cruza un portal y vuela en línea recta hacia el este a 6 bloques/s durante 120 s por Nether sin generar. El log va por UDP al puerto 9996.

Scripts en `scripts-claude/compilar/`: `at235.ps1`, `run235.sh`, `xemu235.ps1`, `escuchar235.py`. Hice 6 pasadas; la última (r6) es el código final.

## 1. Nether (b65fffd6)

**Por qué tironeaba.** Casi todo era generar terreno en el hilo principal:
- el terreno troceado costaba 25-35 ms por columna, y la etapa 3 sola 16-25 ms sin poder partirse;
- la decoración generaba los vecinos que le faltaban: dec=116 ms con 4 fallos de caché, 7 ms con 0.

**Qué hace ahora (solo exp, `XBOX_ASYNC_CHUNK_IO`):**
- **El hilo de terreno** tiene su propio `Nether1165::Generator` y precisión x87 de 53 bits, como el principal. Genera las columnas pedidas y además construye el Chunk. Al hilo principal solo le quedan las estructuras (inicio de fortaleza/bastión), publicar y decorar.
- **Decoración sin vecinos generados en el hilo principal:** un chunk se decora solo cuando sus 3x3 vecinos están cargados o en la caché.
- **Nada aparece tarde junto al jugador:** los 3x3 chunks alrededor del jugador se decoran de una vez.
- **Una sola CPU:** el hilo corre por debajo de lo normal y el principal le presta tiempo cada frame, hasta bajar a 60 fps o un mínimo de 2-4 ms. Se salta el frame si el hilo de IO está escribiendo: un Sleep(1) entonces costaba 100-120 ms.
  - Sin prestarle tiempo, en xemu el hilo no hacía nada: el principal iba a 90 fps sin soltar la CPU y una columna tardaba 48 s.
- **La caché de terreno** sube a 32 entradas (~1 MB). Cuando tiene que tirar entradas con escrituras de decoración, tira primero las más lejanas al jugador. Con 16 se llenaba y bloqueaba todo.

**Medidas en xemu (misma build, mismo recorrido; antes = sin hilo, después = con hilo):**

| | antes | después |
|---|---|---|
| ms del hilo principal por chunk | 76 | 29 |
| llamada más larga | 1734 ms | 88 ms |
| peor frame | 1765 ms | 153 ms |
| frames ≥ 60 ms | 73 | 31 |
| frames ≥ 100 ms | 8 | 3 |
| fps media / mínimo | 37 / 23 | 44 / 38 |
| chunks publicados / decorados | 439 / 380 | 410 / 344 |

xemu va más lento que la consola (allí la media era 51). Lo que cuenta es la comparación.

**Mismo mundo con la misma semilla:**
- **Terreno idéntico byte a byte:** 554 de 554 columnas iguales entre el hilo y el camino de antes, y entre pasadas.
- **Biomas e inicios de estructuras:** salen del mismo código y de la misma semilla.
- **Decoración:** cada chunk usa su propia semilla, como antes. Pero el resultado en los bordes depende de qué vecinos ya estaban decorados, y eso ya pasaba antes:
  - dos pasadas del camino viejo difieren en el 14 % de las decoraciones;
  - con el hilo, frente al camino viejo, en ~41 %.

  Es la misma dependencia del orden que tiene Java. En la práctica cambian detalles en los bordes de chunk (una seta, un trozo de glowstone), no el relieve ni dónde están las fortalezas.

**Build normal:** sigue con su camino. Solo gana que la caché tira primero las entradas limpias y conserva mejor las escrituras de decoración. Sin hilo no hay forma barata de bajarle el coste.

## 2. Autoguardado (e6a16c65)

**Qué cuesta:**
- escribir level.dat (level.dat_new más los renombrados): 54-81 ms;
- el gzip: 1-7 ms;
- el NBT: menos de 1 ms.

O sea, el WriteFile y los renombrados, no el deflate.

**Qué hace ahora (exp):**
- **level.dat:** el autoguardado solo arma el NBT; el gzip y la escritura se hacen en el hilo de IO (el mismo de los chunks). Todo guardado síncrono (salir, cambiar de dimensión, menú) espera antes a que acabe, así que un level.dat viejo nunca pisa uno nuevo.
- **Chunks sucios:** se guardan de uno en uno por tick en los ticks siguientes. Cada chunk sigue entero en un solo tick, así que no hay datos a medias.
- **Log:** cada autoguardado deja su desglose (`autosave X ms: level= chunks=` y `level.dat nbt= gzip= write=`).

**Medida:** en el hilo principal, de 35-70 ms a 1,7-9 ms. El level.dat tarda 54-81 ms, pero en el hilo de IO.

## 3. HUD (1f44a76d)

**hud=49:** el icono de guardado (`save_chest.png`, `save_arrow.png`) se carga la primera vez que se dibuja, en el primer autoguardado. En los siguientes autoguardados hud=1 ms. Ahora se cargan al entrar al mundo, detrás de la pantalla de carga (4-5 ms). En xemu, el frame del primer autoguardado da hud=0,4.

**hud=8-16 sueltos:** cuando el hilo principal se para un momento (espera a la GPU), el hilo de IO (prioridad normal) se queda la CPU hasta acabar su escritura. No lo he cambiado: bajarle la prioridad al hilo de IO lo dejaría sin CPU en el mundo normal, donde el principal no suelta la CPU.

**dynTex=39 y hud=52 al cargar:** caen en frames con screen=425 ms, es decir, todavía tapados por la pantalla de carga. Es la primera subida de las texturas animadas. No se ve jugando; no lo toco.

## Riesgos

- **Decoración dependiente del orden** (ver arriba). Ya pasaba, pero con el hilo el orden cambia más.
- **Escrituras de decoración perdidas:** si la caché tiene que tirar una entrada con escrituras, el trozo de decoración que caía en ese chunk se pierde. Ya pasaba antes con 8 entradas. Ahora ocurre menos (4 veces en una pasada) y se tiran primero las de chunks lejanos o laterales.
- **Hilos en una sola CPU:**
  - en 4 minutos, 12 veces un Sleep(1) duró 20-30 ms porque otro hilo de prioridad normal se quedó la CPU;
  - en la consola real el principal suelta menos la CPU (va a ~51 fps), así que el hilo recibe sobre todo los 2-4 ms mínimos por frame. Si en la consola el terreno llega tarde, eso es lo que hay que subir (`lendAsyncTerrainTime`).
- **Memoria:** caché de 32 entradas (~1 MB más los Chunks prearmados mientras esperan), más 64 KB de pila del hilo.
- **level.dat en el hilo de IO:** si la consola se apaga en mitad de la escritura, queda level.dat_old, igual que antes.

## Qué probar en la consola (build exp)

1. Entrar al Nether y andar o volar en línea recta por zona nueva 2-3 minutos:
   - ¿tirones?
   - ¿aparecen huecos o decoración tarde (setas, glowstone, basalto) cerca?
2. Esperar dos autoguardados: no debería notarse ningún tirón, ni el primero (el icono).
3. Salir al menú y volver a entrar: el mundo y la posición deben estar bien (level.dat).
4. Cambiar de dimensión varias veces seguidas (portal ida y vuelta).
5. Build normal: el Nether igual que antes (no debería ir peor).

## ¿Vale para las otras versiones? (no portado)

- **1.5.2 (wt-xbox-igualada):** sí a las tres. Tiene el mismo ChunkProviderHell con ModernTerrainCache y `drainPendingNetherGeneration`, el mismo autoguardado y SaveHandler, y el mismo icono `save_chest`.
- **1.2.5 (wt-opti30):** autoguardado y HUD sí, porque el SaveHandler y el icono son iguales. El Nether no: no tiene el generador 1.16.5 ni su caché.
- **1.7.10 (wt-1710):** sí a las tres. Mismo ChunkProviderHell con caché, mismo autoguardado e icono.

## TRASPASO 25-12 noche (escrito por el jefe; el agente se quedó sin crédito a las 18:38)

- Último commit b65fffd6. Se cortó con un build release exp+normal en marcha (BUILD.lock 18:37).
- **SIN EXPLICAR (prioridad 1):** el usuario vio en el xemu de esta prueba (OptiCraft_sync.iso, ~17:00 y 17:16) el Nether lleno de bloques del MUNDO NORMAL: raíles, tablones, piedra con mineral, agua, telarañas, un cofre (una mina abandonada) y sprites de objetos como bloques. Hipótesis: (a) el hilo async de la exp tenía chunks del mundo normal en cola al cambiar de dimensión y los publicó en el Nether (podría pasar en consola con portales; la revisión 236 avisó de entradas viejas en la cola tras tp); (b) el viaje del autopilot no limpia cachés como el portal real; (c) Nether y mundo normal mezclan ficheros de región (cambio del autoguardado). Probar con port164 SIN tocar y con port164-opt, hilo on/off, portal real. NO integrar port164-opt en port164 hasta explicarlo.
- Decoración: con el hilo cambia el 41 % de decoraciones de borde frente al camino viejo (el viejo ya variaba un 14 % entre pasadas). Valorar si es aceptable antes de integrar.
