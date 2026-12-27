# 244 — 1.7.10: RAM con secciones del XBE que se cargan cuando hacen falta (mem-1710, 26-12)

Rama `port1710-mem` (wt-1710-mem), ya al día con port1710 7e43498a (fast-forward).

## Cómo se ha medido
- `.map` de la exp de port1710 actual (`wt-1710/bin/xbox-exp/OptiCraft.exe.map`, 15:43).
  Tamaño de cada símbolo público = distancia al siguiente; sumado por objeto (.obj → fuente).
  Es una estimación: los símbolos static no salen en el .map y se suman al público de antes, así que
  el reparto de `.rdata` por fichero es aproximado. El de `.text` es fiable a ±pocos KB.
- Totales del XBE: `.text` 6 304 KB (código del juego ~4 964 KB en net/minecraft/src), `.rdata` ~950 KB,
  `.data` ~330 KB, `.bss` 870 KB.
- Script: `scratchpad/mapsize.py` (copiado abajo si hace falta repetirlo).

## Lo que dice la ayuda del XDK (XboxSDK.chm)
- Una sección se crea con `#pragma code_seg("X")` (y `const_seg`/`data_seg`). Con `/NOPRELOAD:X` en imagebld
  no se carga al arrancar; `XLoadSection("X")` la carga (cuenta de referencias) y `XFreeSection` la libera.
- Una sección precargada empieza con cuenta 1 y también se puede liberar con `XFreeSection`.
- Se carga por páginas de 4 KB: no fiarse de que algo "funcione" sin cargarla.
- `code_seg` NO mueve plantillas instanciadas ni funciones generadas por el compilador (siguen en .text),
  así que lo de la STL compartida no acaba dentro de la sección.

## Tabla de candidatos (KB de código + rdata en el XBE)
| candidato | KB | cuándo hace falta |
|---|---|---|
| Protocolos de servidores modernos (protocol/*, ProtocolTranslator189/340*, Bedrock, RakNet, Netty) | ~480 (452 código) | solo en multijugador / lista de servidores |
| Otros mods (ChocoCraft, Rei minimapa, Herobrine, TMI, ModManager…) | ~355 | dentro del mundo (entidades, HUD): no es opcional |
| Descarga de packs y skins (texdl/, skin/) | ~305 | solo en esas pantallas |
| Comandos (commands/) | ~227 | en el mundo al usar el chat; se registran al cargar el mundo |
| mbedTLS + zlib + HTTP | ~216 | HTTPS (packs, skins, tienda) y zlib también en partidas/red |
| NewFeatures | ~184 | en todo el juego |
| Modo admin / Wurst | ~80 | menú admin |
| WebP | ~35 | solo al convertir packs |
| Super Secret Settings / postfx | ~17 | poco (los shaders son datos) |
| Restos de autotest / profiler | ~9 | — |

Total de lo opcional de verdad (protocolos + packs/skins + admin + webp): ~900 KB.
Supera los 500 KB → se sigue con el más grande: **protocolos** (~450 KB de código).

## Plan del candidato elegido (protocolos)
- Los 17 ficheros con código de verdad del protocolo, con `#pragma code_seg("OCPROTO")` puesto DESPUÉS de
  los includes (así las funciones inline de las cabeceras compartidas siguen en .text).
- Datos y vtables siguen en .rdata/.data (solo se mueve código): los punteros que los hooks dejan en
  globales apuntan al código del juego o al de la sección y solo se llaman con la red activa.
- Constructores estáticos dentro de la sección (`g_hookInstaller`, `g_translatorHookInstaller`,
  `g_preFlatteningBlockHookInstaller`, `g_horseKinds`): por eso la sección se deja **precargada** y se libera
  con `XFreeSection` ya en el menú, después de la inicialización estática; no se usa /NOPRELOAD.
- Se carga (`XLoadSection`, cuenta de referencias) al abrir la lista de servidores / conectar, y se libera
  solo cuando no queda NetworkManager ni hilos de ping (vuelta al menú tras borrar PlayerControllerMP).
- Si `XLoadSection` falla: no se entra al multijugador y se avisa en el log, sin saltar a código sin cargar.

## Implementación (commit a40d3965, port1710-mem, push a xbox)

- Sección **OCPROTO** solo con código: `#pragma code_seg("OCPROTO")` bajo `#if PLATFORM_XBOX`, puesto después de los includes en los 19 .cpp de protocolos (ModernJava, PreFlattening, PreNetty, Bedrock, RakNet, Netty, Factory, OcProtoTable, BedrockCrypto, Mappings, Legacy29, EntityTables, DnsSrv, Items164, Translator189/189IO/340/340Packets/340IO). ProtocolRegistry.cpp se queda en .text porque lo llaman la GUI y ServerNBTStorage.
- Los datos, las vtables y las tablas siguen en .data/.rdata, así que ningún puntero a datos se queda colgando.
- En el .map nuevo, OCPROTO ocupa 0x5c19a + 0x43b1 ($x) = **395 KB**, con 1.841 símbolos, todos de esos 19 objetos.
- Desde fuera de la sección solo llaman 10 funciones (dumpbin sobre todos los demás .obj): NetworkManager, que va dentro del handler; ThreadConnectToServer y GuiMultiplayer::pollServer, que van dentro del hilo de ping; NetClientHandler::resetLocalOpLevel, que va dentro del handler; y AdminMode horseKindOf, que va con tryAddRef.
- `platform/NetCodeSection.h` y `xbox/system/XboxNetCodeSection.cpp` llevan un contador bajo CRITICAL_SECTION, con XLoadSection/XFreeSection.
  - Empieza en 1 porque la sección está precargada: los constructores estáticos (instaladores de hooks) corren antes de main.
  - `dropBootReference()` se llama al final de startGame.
  - Un miembro `NetCodeSection::Ref` en NetClientHandler (es el primero, así se construye antes del cuerpo y se destruye después de borrar el NetworkManager).
  - Otro Ref en ThreadConnectToServer::run.
  - `acquire/release` en ThreadPollServers::run.
- Si falla la carga:
  - el ping marca "Can't reach server";
  - la conexión lanza una excepción, que se ve como "Not enough memory for the network code" en GuiConnectFailed;
  - horseKindOf responde false.
- Riesgos descartados:
  - Los constructores estáticos corren con la sección precargada.
  - Los destructores estáticos solo corren al salir del proceso, cosa que la Xbox no hace (XLaunchNewImage).
  - Los punteros a función de los hooks (g_nativeBlockExists, g_gzip*) apuntan a OCPROTO y solo los llama código de OCPROTO.
  - Los hilos de ping y conexión toman su propia referencia.

## Prueba (xemu 64 MB, autotest, misma build)

| momento | free |
|---|---|
| menú, antes de soltar la sección (startGame end) | 40848 KB |
| menú, sección liberada | 41236 KB (**+388 KB**) |
| mundo creativo nuevo (seed 20261008), mínimo en 150 s | 16120 KB, con la sección liberada todo el rato |
| conectar 192.168.0.18:25599 (puerto cerrado): sección cargada | se cargó en GuiConnecting (free 34680 KB, con la GUI ya abierta) |
| tras el fallo | "tcp connect failed", sección liberada (+384 KB, 35064), GuiConnectFailed, sin cuelgue |

- En la conexión, pollServerUnified + autodetección corrieron desde la sección recargada: ping auto falló, eligió el 78 y luego "Connection refused".
- Logs: scripts-claude/compilar/netlog-244-mundo.txt, netlog-244-conectar2.txt.
- Ganancia real: **388 KB** (páginas de 4 KB). Va por debajo de los ~480 KB de la tabla porque .rdata y .data de los protocolos se quedan fuera.
- "Antes/después" en el mundo: no hice una build aparte sin el cambio. La diferencia se mide en la misma ejecución, al soltar la sección, y en un jugador la sección no vuelve a cargarse (en el log no hay "loaded"). Por eso el mundo tiene los mismos +388 KB.
- exp y normal compilan (18:23 / 18:26); el .map de las dos trae la misma sección OCPROTO.

## Pruebas pedidas por el lead (commit de pruebas 4b218cc5, solo para autotest)

Servidor propio: `servidor-1.6.4-mem244`, en el puerto **25644** (los de 25565 y 25569 no se han tocado). Autotest con `D:\autoseq.txt`: menú, lista de servidores (pings), menú, mundo de un jugador, menú, entrar al servidor y menú; en cada paso se apuntan los KB libres y las referencias a OCPROTO. `D:\keepsection.txt` deja la sección cargada para comparar con la misma build, y `D:\failsection.txt` hace que todas las cargas fallen.

**1. KB libres con la sección liberada y con ella cargada (xemu 64 MB, misma build, misma semilla)**

| paso | liberada (seq/seq2) | cargada (keep) | diferencia |
|---|---|---|---|
| menú, al arrancar | 35316 | 34928 | **+388** |
| lista de servidores (cargada en los dos) | 34416 | 34416 | 0 |
| menú tras la lista (seq2, el ping ya acabó) | 35060 | 34416 | +644 (en keep seguía el ping) |
| mundo, meseta | 21872 (seq2) | 22112 | -240, ver nota |
| menú tras el mundo | 32964 / 32864 | 32516 | **+448 / +348** |
| en el servidor (cargada en los dos) | 32024 | 31928 | +96 (ruido) |

Nota sobre la meseta del mundo: en seq2 se cargó una piscina de vértices más (8 contra 7, 512 KB cada una) y 60 KB más de listas que en keep, porque cada vez se cargan cosas distintas; entre dos ejecuciones con la sección cargada ya había 100 KB de diferencia. Descontando eso salen unos +330 KB. Nada en el juego ajusta sus cachés a la memoria libre por encima de 4 MB (solo hay umbrales de 3 y 4 MB), así que esos KB quedan libres para el montón: dwAvailPhys sube en cuanto se llama a XFreeSection.

**2. Lista, un jugador, servidor, dos veces en un arranque (netlog-244-seq.txt)**
- Ronda 1: la lista hace ping a mem244 (bien, 46 ms) y a un agujero negro 10.255.255.1, y se sale de la lista mientras el ping sigue. El mundo se juega con netRefs=1, porque el hilo del ping sigue dentro. Cuando ese ping falla: "freed" y netRefs=0. Al entrar en :25644 carga la sección, se juega 40 s y al salir se libera (+2604 KB contando el mundo del servidor).
- Ronda 2: igual (otra vez carga, el ping se alarga, se libera durante el mundo). Luego conecta al agujero negro; a los 500 s seguía conectando.
- Conexión que no llega (netlog-244-seq2.txt): la autodetección falla, luego "tcp connect failed", la sección se libera, sale "Connection refused" en GuiConnectFailed y vuelve al menú. Antes hubo un puerto cerrado (netlog-244-conectar2) con el mismo resultado.

**3. Ningún XFreeSection con un hilo dentro**
- Los hilos de ping son detached y pueden durar más que su pantalla, pero toman su propia referencia; el log lo enseña (netRefs=1, pings=1 tras salir de la lista, y se libera cuando acaba el ping).
- El hilo de conexión lleva un Ref en run(), y además GuiConnecting::~ hace cancel + join.
- Los hilos de NetworkManager se juntan (join) en su destructor; lo borra ~NetClientHandler, antes de que se destruya su miembro Ref.

**4. Si XLoadSection falla (netlog-244-fallo.txt)**
- Lista: "load refused" y el servidor sale como inalcanzable; ni se cuelga ni se cae.
- Conectar: "Not enough memory for the network code" en la GuiConnectFailed de siempre, y vuelve al menú.
- El mundo de un jugador funciona normal.

**5. System Link y pantalla partida**
- System Link no existe en el código de 1.7.10.
- La pantalla partida (XboxSplitScreen.cpp) es local y no llama a nada de OCPROTO.
- El volcado de símbolos de todos los .obj de fuera de la sección solo encuentra las 10 llamadas cubiertas.

**6. Builds**
- Las presets exp y normal compilan con a40d3965 (y otra vez con 4b218cc5, abajo).

**Solapamiento con net-1710**
- En `protocol/` y en los traductores solo he añadido el bloque de 7 líneas tras los includes (include + pragma); no he cambiado ni movido código.
- El resto va en ficheros fuera de `protocol/`.

## Pruebas finales pedidas tras aceptar a40d3965 (netlog-244-final2.txt, commit de pruebas 399019c2)

Servidor: copia propia en `servidor-1.6.4-mem244`, escuchando solo en 127.0.0.1:25645; xemu (NAT) lo ve como 10.0.2.2. Al acabar lo cerré por su PID. El de net-1710 y los del usuario no se han tocado. Todo en un solo arranque, xemu 64 MB.

**1. Servidor real, 3 vueltas de unos 60 s, y luego un jugador**

| vuelta | menú antes | sección | en el servidor (5 s) | al salir | tras liberar |
|---|---|---|---|---|---|
| 1 | 33904 | ya cargada por los pings (netRefs=3) | 32132 | 32668 | freed → **35628** |
| 2 | 34196 | loaded → 33552 | 32832 | 32596 | freed → **35528** |
| 3 | 34124 | loaded → 33480 | 32520 | 32520 | freed → **35448** |
| 4, un jugador | 34052 | sin cargar todo el rato (netRefs=0) | 28804 | 23168 | — |
| 5, menú | 32812 | | | | |

- En cada vuelta se ve la pareja "loaded" y "freed", y netRefs vuelve a 0.
- Entre vuelta y vuelta el menú baja unos 70-80 KB (34196 → 34124 → 34052). No viene de la sección, porque cada "freed" recupera lo mismo; no lo he investigado.
- Al salir del servidor sale "recv returned -1 / badbit" en el log. También pasa con la sección siempre cargada (keep), así que ya estaba antes de este cambio.

**2. Lista con 5 servidores** (vivo :25645, dos puertos cerrados y dos agujeros negros)
- Hubo 4 pings a la vez (pings=4, netRefs=4) y salí de la lista a los 5 s con todos a medias.
- Los hilos siguieron vivos durante la conexión al servidor (netRefs=4 con pings=3). Acabaron cuando les tocaba, y la sección se liberó solo al salir del servidor, cuando ya no quedaba ningún hilo.

**3. XLoadSection fallando de verdad** (solo autotest, objetivo "hog")
- Justo antes de la llamada se reservan bloques de 64 KB y 4 KB hasta dejar 68 KB libres (507 bloques).
- XLoadSection devuelve NULL con **error 8** (sin memoria). Se devuelve la memoria y sale "Not enough memory for the network code" en GuiConnectFailed; vuelve al menú y no se cierra el juego.

## No probado

- Que la conexión al agujero negro acabe por tiempo (más de 90 s en xemu): en las pruebas no llegó a pasar; se fue por "refused" o seguía esperando.
- Consola real.

