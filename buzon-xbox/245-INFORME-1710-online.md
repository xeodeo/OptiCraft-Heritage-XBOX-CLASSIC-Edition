# 245: online de la 1.7.10 (revisión del protocolo y de los traductores)

Agente net-1710, worktree `wt-1710-net`, rama `port1710-net` (sale de port1710 7e43498a). 26-12-2026.
Todo lo de la Fase 1 es **lectura de código** contra `mcp-diff/src1710` salvo donde pone "datos" (lo miré en las tablas
`.ocproto`). En la Fase 1 no se compiló ni se probó nada. Las pruebas citadas son de informes anteriores, hechas con la
1.5.2 o la 1.6.4: **ninguna versión de servidor está probada con el cliente 1.7.10**.

Rutas: `P/` = `src/net/minecraft/src/protocol/`.

## 1. Versiones de servidor y camino que siguen

| Protocolo | Versión | Camino | Prueba que existe (antes de la 1.7.10) |
|---|---|---|---|
| 14, 17, 22, 23, 28, 39, 51 | b1.7.3, b1.8.1, 1.0, 1.1, 1.2.3, 1.3.2, 1.4.7 | PreNettyLegacyAdapter | solo código |
| 29 | 1.2.5 | PreNettyLegacyAdapter | xemu (199) |
| 60, 73, 74 (no salen en la lista, sí si se detectan) | 1.5.0/1, 1.6.1, 1.6.2 | PreNettyLegacyAdapter | solo código |
| 61 | 1.5.2 | nativo 61 | xemu (199) |
| 78 | 1.6.4 | nativo 78 | xemu (208) |
| 4 | 1.7.2 a 1.7.5 | PreFlatteningAdapter, rama 1.7 | solo código |
| 5 | 1.7.6 a 1.7.10 | PreFlatteningAdapter, rama 1.7 | xemu, solo caballos (214) |
| 47 | 1.8.x | ProtocolTranslator189 | xemu (199, 214) |
| 107, 108, 109, 110 | 1.9.x | PreFlatteningAdapter, rama 1.9 | solo código |
| 210, 316 | 1.10.2, 1.11.2 | PreFlatteningAdapter, rama 1.9 | xemu, caballos (214) |
| 315, 335, 338 | 1.11, 1.12, 1.12.1 | PreFlatteningAdapter, rama 1.9 | solo código |
| 340 | 1.12.2 | ProtocolTranslator340 | xemu (199, 212) |
| 763 | 1.20.1 | ModernJavaAdapter + `java_763.ocproto` | xemu (199, 200, 212) |
| 776 | 26.2 | ModernJavaAdapter + `java_776.ocproto` | xemu (199, 200) |
| 393 a 775 (resto) y 777 | 1.13 a 26.1, 26.3 | ModernJavaAdapter + su tabla | solo código |
| 100000, 102193 | Bedrock | BedrockAdapter | solo código |

## 2. Servidor 1.7.10 frente al Java 1.7.10

El traductor (`P/PreFlatteningAdapter.cpp`, handlePlay17 :902, writePlay17 :1527) habla con el cliente en el dialecto
1.5.2 (61), aunque la 1.7.10 es casi igual que la 1.6.4 (78), que el cliente ya sabe leer.

### Paquetes del servidor que se tiran sin avisar (caen en el `default` de handlePlay17)
0x09 ranura en la mano, 0x0A cama, 0x0B animación (brazo, golpe crítico), 0x0D recoger objeto, 0x10 cuadro,
0x11 orbe de XP, 0x1D/0x1E efectos de poción, **0x1F barra de XP**, 0x24 acción de bloque (cofre, pistón, nota),
0x25 grietas al romper, **0x27 explosión** (sin sonido, humo ni empujón), 0x28 efecto (puertas, discos),
**0x29 sonidos**, 0x2A partículas, **0x2B estado del juego (lluvia y /gamemode)**, 0x2C rayo, 0x34 mapas,
0x35 tile entity (generador, faro, calavera, maceta), 0x36 abrir editor de cartel, 0x37 estadísticas y logros,
**0x39 habilidades (volar)**, 0x3A autocompletar, 0x3B a 0x3E marcador, **0x3F canales (ofertas del aldeano)**.
Son 28 de los 65 paquetes de juego.

### Paquetes que llegan recortados
| Qué | Dónde | Efecto |
|---|---|---|
| Metadatos 0x1C, 0x0C y 0x0F: solo se leen los de caballo y objeto en el suelo | :1093, :1193, :1276 | Sin color de oveja, bebés, profesión, tamaño de slime, nombres, agachado, fuego, marcos vacíos |
| 0x0E tipo 50 (TNT encendida) no está en mapObjectType :540 | :1097 | TNT invisible (también en 1.9 a 1.12.1) |
| 0x0E tipo 73 (poción lanzada) se guarda y no se emite nunca | :1118, :1300 | Pociones invisibles |
| Objeto del suelo sin NBT | appendGroundItem61 :482 | Pierde encantamientos y nombre a la vista |
| 0x06 vida: float redondeado a entero y tope 20 | :1007 | Con vida menor de 0,5 sale "has muerto" estando vivo; sin vida extra |
| 0x20 atributos: solo caballos | :1273 | La velocidad del jugador no se aplica |
| 0x2D ventana tipo mayor que 5 se ignora | :1425 | Aldeano, faro, yunque, tolva y soltador no abren y el servidor los cree abiertos |
| 0x01/0x07: aventura pasa a supervivencia y se pierde "hardcore" | :915, :1013 | Menor |
| 0x21 sin secciones y sin `groundUp` descarga la columna | convertChunkSections17 :662 | Raro; Java solo descarga con `groundUp` |

### Del cliente al servidor
No se envían 0x14 (autocompletar) ni 0x17 (canales: elegir oferta, nombre en el yunque, faro, libro). 0x15 se manda fijo
(en_US, distancia 6). El resto coincide campo a campo con el Java: 0x00 a 0x13 y 0x16.

### Bloques, objetos y biomas (`P/PreFlatteningMappings.cpp`): el cliente ya los tiene y se siguen rebajando
| 1.7.10 | Hoy se ve | Línea |
|---|---|---|
| 160 panel tintado | panel normal, sin color | :820 |
| 174 hielo compacto | hielo normal | :860 |
| 175 planta doble | flor o hierba, sin mitad de arriba | :863 |
| 38:1 a 38:8 flores | amapola | :780 |
| 6:4 y 6:5 brotes, 125/126:4 y :5 losas | roble, abeto | :769, :804, :808 |
| 163/164 escaleras | acacia/roble oscuro, **todas mirando al mismo lado** | :826 |
| 161/162 hojas y troncos | bien el tipo, sin eje del tronco ni bits de caída | :822 |
| 422 vagoneta con bloque de comandos | vagoneta normal | :523 |
| biomas 24 a 39 y 129 a 167 | biomas de la 1.2.5 (color de hierba y agua) | :675 |

El cristal tintado (95), la arcilla, la alfombra, el heno, los tablones 5:4/5:5, la arena roja y el podzol salen bien.

### Login, estado, cifrado y compresión
Handshake, login, cifrado (longitudes cortas de la 1.7), estado, ping y chat JSON coinciden con el Java por lectura.
La 1.7.10 no tiene compresión y el adaptador no la activa. El modo online con cuenta **no está probado** con 1.7.x.

## 3. Regresiones hacia las demás versiones al pasar a la 1.7.10

1. **Escaleras de acacia y roble oscuro, servidores 1.7 a 26.x** (datos: las tablas traen los metadatos 0 a 7).
   `remapPackedToJava164` (`NewFeatures.cpp:170`) devuelve 163/164 con metadato 0. La carga de chunks propios sí lo
   conserva (`remapSectionToJava164`), la red no. Funcionaba en la 1.6.4.
2. **Objetos de esas escaleras en 1.13+**: las tablas dan 512:0 y 512:6 y no se pasan a 163/164
   (`P/OcProtoTable.cpp`, bucle de `items_`). Al revés, 163/164 sale como un número crudo, otro objeto.
3. **Objetos 1.7 en creativo hacia 1.13+**: 160, 174, 175 y otros no están en `ModernItems164` ni en las tablas;
   `ModernJavaAdapter.cpp:1489` manda el id crudo (otro objeto) o piedra. Las flores 38:n acaban en amapola.
4. **Servidor 1.2.5 o anterior con NBT (22 a 29)**: `Packet.readItemStack` de la 1.2.5 hace `Item.itemsList[id].isDamageable()`
   sin mirar null. Un objeto que esa versión no conoce corta la conexión. Ya pasaba con los de 1.5/1.6; ahora hay más.
5. **1.5.2 y 1.6.4 nativos**: sin riesgo de corte. El servidor ignora el objeto que no conoce en la ranura de creativo.
6. **1.8.9 y 1.12.2**: usan la misma tabla del punto 2, así que rebajan los mismos bloques. Hacia el servidor los ids
   160 a 175 pasan tal cual y son correctos. La vagoneta con generador (423, id nuestro) allí es cordero crudo.

## 4. (Anulada) Recomendación de la Fase 1

Aquí recomendaba seguir traduciendo y no hacer un protocolo 5 nativo. **El usuario decidió lo contrario** (26-12): la
1.7.10 hablará su propio protocolo. El diseño está en la sección 6. El adaptador de la Fase 2 queda como reserva.

## 5. Fase 2: lo hecho y lo probado (rama `port1710-net`, 11 commits, juntados en port1710 ab73b477)

| Commit | Qué arregla |
|---|---|
| 2fd1d4dd | escaleras de acacia/roble oscuro con su orientación, servidores 1.7 a 26.x |
| e8ded50f | bloques 1.7 tal cual en servidores 1.7 a 1.12.2; vagoneta 422 |
| dcf1e5c7 | biomas 1.7 |
| 9aa4524a | servidores 1.2.5 y anteriores: un objeto que no conocen sale como ranura vacía |
| 77097584 | 42 objetos más por versión hacia 1.13+ (46 a 88) |
| eb4b930f | TNT encendida y objeto palanca |
| 95abb052 | adaptador 1.7 en dialecto 78: vida, velocidades y metadatos |
| 3446b73f | los paquetes de la 1.7 que se tiraban (sonidos, partículas, explosiones, marcador, mapas...) |
| 34e5fb36 | ventanas de aldeano, faro, yunque, tolva y soltador; canales de salida |
| dab3f594 | columnas de chunk vacías |
| 2cfa0297 | dueño de las cabezas |

Compila en autotest, exp y normal.

### Probado
- **Adaptador 1.7 en el PC** contra el servidor 1.7.10 oficial (`servidor-1.7.10-prueba`, :25610): 8501 paquetes de 48
  tipos nativos, 0 mal formados. Abrió yunque, tolva, soltador, faro, cofre y aldeano (2 ofertas). Nueve objetos puestos
  desde creativo llegaron bien al servidor (160:3, 175:5, 164, 422, 349:2, 38:4, 174, 145 y nuestro 423 como 328).
- **Tablas** (`mapas.cpp`): 231 comprobaciones en 26 tablas `.ocproto`, 0 fallos.
- **xemu, autotest**: entra solo, recibe órdenes y sigue dentro unos 100 s. Una entrada por servidor y fotos en `245-capturas/`.

| Servidor | Entra | Sigue dentro | Visto en la foto |
|---|---|---|---|
| 1.7.10 | 22 s | 115 s | ovejas de color y nombre, bebé, creeper cargado, marco, yunque, maceta, paneles, escaleras, hielo, marcador, XP |
| 1.6.4 | 22 s | 98 s | terreno, antorchas, XP |
| 1.5.2 | 21 s | 97 s | Nether, marcador, antorchas |
| 1.2.5 | 21 s | 97 s | terreno |
| 1.8.9 | 21 s | 97 s | panel tintado y rosal en la mano; **corazones estando en creativo** (ver abajo) |
| 1.12.2 | 22 s | 97 s | vitrina de bloques bien, panel, cordero, rosal |
| 1.20.1 | 21 s | 96 s | vitrina de bloques bien, panel, rosal, escalera de acacia |
| 26.2 | 22 s | 98 s | bloques; de noche pese a `time set` (ya pasaba en las fotos del 199) |

La primera pasada de 1.12.2, 1.20.1 y 26.2 salió con hormigón y terracota esmaltada cambiados por TNT y ladrillo: a mi ISO le
faltaba `newfeatures.pak`. Con el fichero, 1.20.1 y 1.12.2 salen bien. 26.2 **no** la repetí con él. La carpeta del
lanzador sí lo tiene.

### Lo que NO está probado
- Desde la consola: poner y romper los bloques nuevos y mirar en el servidor qué recibió (paneles, hielo, planta doble,
  escaleras en las 4 direcciones y boca abajo). Sin hacer en ningún servidor.
- En la 1.2.5, que un objeto desconocido ya no desconecte: solo leído.
- Abrir ventanas y comerciar en xemu (solo con el bot), modo online con cuenta en 1.7, servidor 1.7.2, consola real.
- La 1.9 a 1.12.1 solo con tramas al azar (abajo), ningún servidor real.

### Diferencias a propósito con los otros protocolos (`245-datos/`)
`fuzz.sh <commit viejo> <árbol>` repite la comparación: 60 000 rondas por versión, semilla = número de protocolo, base 7e43498a.
Tramas distintas: 107: 8, 108: 6, 109: 10, 110: 12, 210: 10, 315: 12, 316: 11, 335: 11, 338: 14 (de unas 71 000 líneas cada una).
`diferencias-1.7-1.12.2.txt` es la lista completa, no una muestra: 116 bloque:meta (ids 6, 38, 125, 126, 160, 161, 162,
174, 175), 136 objeto:daño (los mismos más 69 y 422) y 38 biomas. Vale para 1.8.9 y 1.12.2, que usan esas tablas.
`diferencias-1.13-26.3-objetos.diff` son las filas nuevas de objetos. La grabación base de los
demás traductores está en 6.10; Bedrock sigue sin ella.

### Encontrado y sin arreglar
- **1.8.x** (`ProtocolTranslator189`): ignora cambio de modo de juego y lluvia (0x2B), rayo (0x2C), marcador y equipos
  (0x3B a 0x3E) y mapas (0x34). Por eso salen los corazones. Ya era así antes de mis cambios.
- **Un chat JSON mal formado colgaba el hilo de red** (`chatJsonToLegacy`, 4 bucles de listas que no avanzaban). **Arreglado**
  en `87d655ae`, y `657f07cc` corta los JSON con más de 64 niveles (se comían la pila). Prueba: `245-datos/json_roto.cpp`,
  306 865 cadenas rotas y cortadas, ninguna se cuelga. **El mismo fallo está en `wt-164`, `wt-xbox-igualada` y `wt-opti30`**
  (`ProtocolRegistry.cpp`); `wt-152-ps2` no tiene ese fichero. La recursión sin tope de `AuthJson.cpp` está en los cuatro. Sin tocar.
- **1.9 a 1.12.1** (`handlePlay19`): no trata sonidos, partículas, explosiones, XP, efectos ni marcador. También anterior.

## 6. Diseño: protocolo 5 nativo (aprobado; pasos 0 a 8 hechos, ver 6.10 y 6.12 a 6.14)

### 6.1 Idea
Un lector y un escritor propios de la 1.7.10 que van **de los bytes a los objetos `Packet`**, sin pasar por bytes 61/78.
Los objetos `Packet` y `NetClientHandler` siguen siendo la forma interna, y los traductores los usan como hoy.
No meto ramas de la 5 en los `readPacketData/writePacketData` de las 88 clases: con varint y UTF-8 cambian casi todas y son
las que leen los traductores. Con ficheros aparte, sus bytes no pueden cambiar.

### 6.2 Ficheros nuevos (`src/net/minecraft/src/protocol/java17/`)
| Fichero | Contenido | Sección |
|---|---|---|
| `Connection17.{h,cpp}` | estados handshake/status/login/play, marco varint sin compresión, cifrado, login online | OCPROTO |
| `PlayIn17.cpp` | los 65 paquetes del servidor, bytes a `Packet` | OCPROTO |
| `PlayOut17.cpp` | los 24 del cliente (0x00 a 0x17), `Packet` a bytes | OCPROTO |
| `Data17.{h,cpp}` | ranura, NBT, metadatos y perfil, con los límites de Java | OCPROTO |
| `Packets17.{h,cpp}` | clases para lo que las viejas no pueden llevar: estadísticas por nombre, lista de autocompletar, chat JSON, jugador con UUID y propiedades | .text (pequeño) |

- Reutiliza `WireCodec.h`, `readNettyFrame/writeNettyFrame` con umbral -1 y `EncryptionAdapter_189`.
- `Packets17` va en .text para que ningún objeto en cola apunte a código descargado.
- Las clases nuevas llevan ids internos de 300 en adelante: por un cable viejo el id es un byte, así que no pueden llegar.
  Ojo: `NetworkManager` cuenta bytes en tablas de 256 por id (:105, :441, :474, :595). Hay que acotarlas antes.

### 6.3 Cómo conviven los tres cables
- `NetworkManager` gana una tercera vía junto a "nativo 61/78" y "adaptador": si el protocolo es 5 y la opción está
  activa, usa `Connection17`. Las otras vías no se tocan.
- `Packet::wireProtocol()` vale 5 en esa conexión. `isWire78()` pregunta en realidad "¿metadatos y chat como la 1.6.4?", y
  `hasHorseWire()` "¿hay caballos?": las dos deben decir que sí también con 5. Con 61 y 78 dan lo mismo que hoy.
- Opción de CMake `OPTICRAFT_NATIVE17` (0 de fábrica): 0 = adaptador actual, 1 = nativo.
- 1.7.2 (protocolo 4) sigue en el adaptador hasta que se decida.
- Los objetos que solo existen aquí (423, 512 en adelante, mods) salen como ranura vacía, como ahora.

### 6.4 Sitios donde pesa `kNativeProtocol` (hecho en el paso 8: ahora son `kNative164Protocol` = 78 y `kDefaultProtocol` = 5)
| Sitio | Hoy | Propuesta |
|---|---|---|
| `NetworkManager.cpp:204` | elige cable 78 o 61 | añadir 5; el 78 sigue para la 1.6.4 |
| `ProtocolRegistry.h:20` `isNativeWireProtocol` | 78 y 61 | no meter el 5: decide SRV, el saludo y la vía de lectura |
| `ProtocolAdapterFactory.cpp:286` | byte 78 en el ping antiguo | **fijarlo en 78**: lo reciben los servidores viejos |
| `ProtocolAdapterFactory.cpp:480` y `ProtocolRegistry.cpp:629` | valor por defecto | 5 en el último paso |
| `ProtocolRegistry.cpp:21` | etiqueta "1.6.4 (Native)" | "1.7.10 (Native)" para el 5, "1.6.4" para el 78 |
| `ProtocolRegistry.h:47`, `ProtocolVersion.h:20` y :74 | versión por defecto | 5 en el último paso |
| `ThreadConnectToServer.cpp:147` | si la detección falla, 78 | 5 en el último paso (Java 1.7.10 haría eso) |
| `ThreadConnectToServer.cpp:180` | manda `Packet2ClientProtocol` | con 5: C00Handshake y C00LoginStart seguidos |
| `GuiScreenAddServer.cpp:205` | versión al desmarcar Auto | 5 en el último paso |
| `ServerNBTStorage.cpp:37` | versión de cada servidor guardado | sin cambio; un 78 guardado sigue siendo 1.6.4 |

- **Pantalla partida**: es local, no pasa por la red.
- **System Link / LAN entre consolas**: busqué en `src` de port1710 y **no hay código**: ni servidor, ni `listen`, ni XNet. No
  hay nada que conservar; haría falta un servidor dentro del juego, que es otro proyecto.

### 6.5 Momentos y orden: diferencias de nuestro cliente con Java 1.7.10
Van solo con cable 5, para no cambiar lo que mandan los demás protocolos.
1. Al entrar: 0x15 y 0x17 `MC|Brand`, en ese orden. Ya se hace, pero con `en_US` fijo y la distancia vieja; debe ir el idioma
   y los chunks reales, y repetirse al guardar opciones (`GameSettings.java:929`).
2. 0x07: falta el estado 1 (dejar de picar) en `PlayerControllerMP::resetBlockRemoving` y al cambiar de bloque.
3. Movimiento: Java solo manda posición si se movió más de 0,03 bloques (9e-4 al cuadrado) o cada 20 ticks. Nosotros, con
   cualquier cambio.
4. 0x14 (autocompletar) y 0x16 con 1 (pedir estadísticas) y 2 (inventario abierto): no se mandan.
5. 0x17: faltan `MC|BEdit`, `MC|BSign` y `MC|AdvCdm`.
6. Al salir, Java cierra la conexión sin mandar nada; nosotros mandamos Packet255 (hoy el adaptador lo descarta).
7. Al tirar un objeto, quitamos uno en local (arreglo para 1.17+); Java 1.7.10 espera al servidor.
8. Efectos que recibimos y no aplicamos: grietas de otros jugadores (0x25) y autocompletar (0x3A), las dos vacías en
   `NetClientHandler`. El modo aventura solo se distingue de creativo sí/no.

### 6.6 Pasos (un commit cada uno, todos compilables)
| Paso | Qué | Prueba |
|---|---|---|
| 0 | Grabación base de 4, 5, 47, 110, 316, 340, 763, 776 y los anteriores a la 1.7 | dos pasadas iguales |
| 1 | `Data17` y `Connection17` (marco, estados, status, login offline), sin enganchar | ida y vuelta en el PC; status y login del bot |
| 2 | `PlayOut17`, 24 paquetes | bytes comparados con el Java 1.7.10; el servidor los acepta |
| 3 | `PlayIn17`, los que caben en las clases actuales | la misma sesión grabada por adaptador y nativo da los mismos objetos |
| 4 | Enganche en `NetworkManager` con la opción a 0; tablas de 256 acotadas | base idéntica; xemu con la opción a 1 contra 1.7.10 |
| 5 | Cifrado y modo online | cifrado en el PC; una entrada con cuenta real la tiene que hacer el usuario |
| 6 | `Packets17`: estadísticas, autocompletar, chat, perfiles | bot y xemu |
| 7 | Momentos de 6.5, uno por commit | registro de la sesión comparado con el orden de Java |
| 8 | Opción a 1 y versión por defecto 5 (6.4) | los 8 servidores en xemu y consola real |
| 9 | Traductores, una versión cada vez, para llevar lo propio de la 1.7.10 | su servidor y la base |

La base se repite en cada paso: si cambia un byte de otro protocolo, no se hace el commit.
Los 8 servidores en xemu, en los pasos 4 y 8; en los demás basta el 1.7.10 si la base sale idéntica.

### 6.7 RAM y tamaño (estimado, se medirá)
- Hoy, exp: `PreFlatteningAdapter` ocupa 73 KB de código (1.7 y 1.9 a 1.12.1 juntas) y todas las clases `Packet`, 61 KB.
- Nuevo: calculo 40 a 60 KB en OCPROTO, que en un jugador se descarga, y 3 a 6 KB fijos en .text.
- Por conexión: sin tablas `.ocproto`. El chunk se descomprime una vez y se entrega; los ids ya son los nuestros.
- Al retirar la mitad 1.7 del adaptador se recupera parte de sus 73 KB.
- Medida: mapa del enlazador de exp y normal en cada paso, y `freeRamKb` al entrar y al salir en xemu, con la opción a 0 y a 1.

### 6.8 Riesgos
- Un byte mal leído corta la conexión: por eso los pasos 1 a 3 van fuera del juego.
- Tres vías en `NetworkManager`: el cifrado cambia con hilos en marcha. Se copia el orden de Java (respuesta en claro, luego cifrar).
- Los momentos de 6.5 tocan código común. Van con guarda de cable 5 y se vigilan con la base y los 8 servidores.
- El modo online no lo puedo probar sin la cuenta del usuario.

### 6.9 Decisiones que pido
1. ¿Vale leer de bytes a objetos `Packet` en ficheros aparte, en vez de ramas dentro de las clases? Lo recomiendo.
2. ¿1.7.2 también por el nativo? Propongo mirarlo tras el paso 8 y dejarla en el adaptador hasta entonces.
3. System Link: no existe hoy. ¿Lo saco del alcance?

### 6.10 Pasos 0 a 3: hechos (26-12)

**Paso 0, la base.** El juego entero compilado en el PC (`245-datos/pc/`, clases Packet de verdad, sin tocar el árbol).
Para 31 protocolos (`protos.txt`: 1.2.5 a 26.2, Bedrock no) guarda todo lo que recibe el cliente y todo lo que sale por el cable:
- 8 sesiones grabadas de 45 s contra servidores reales: 1.2.5, 1.5.2, 1.6.4, 1.7.10, 1.8.9, 1.12.2, 1.20.1 y 26.2;
- 20 000 tramas al azar o estropeadas y 20 000 paquetes de salida por protocolo.
Dos pasadas seguidas salen idénticas en las 31. Guardado en `245-datos/base/` (sesiones, objetos y `md5.txt`).
Repetir: `bash 245-datos/pc/compara.sh <carpeta>` (unos 4 min). Los protocolos sin servidor propio (107 a 110, 210 a 338, 404 a
578) solo tienen la parte al azar; 4, 17 a 28, 39, 51, 60, 73 y 74 usan la sesión de la versión vecina.
La comparación `fuzz.sh` de la 338 ya termina entera: las mismas 14 diferencias.

**Pasos 1 a 3, `protocol/java17/`** (sin enganchar: el juego todavía usa el adaptador; ninguna clase Packet tocada).

| Prueba | Resultado |
|---|---|
| Sesión real grabada, por el adaptador y por el nativo | 8 503 objetos iguales; el nativo da 1 más (la marca del servidor, que el adaptador tira) |
| El bot jugando 45 s con el código nativo en el servidor 1.7.10 | 7 926 paquetes, sigue dentro; colocar, romper, inventario, creativo y chat aceptados |
| 24 paquetes de salida (19 776) leídos y vueltos a escribir por las clases de Minecraft 1.7.10 | 0 rechazados, 0 bytes distintos |
| 64 paquetes de entrada (58 585, 40 % estropeados) por Java y por el nativo | mismo veredicto salvo en 389, todos estropeados (abajo) |
| Otros 29 324 de entrada, todos sanos | los dos aceptan todos |
| 20 000 tramas válidas inventadas, adaptador frente a nativo | 43 de los 63 tipos comparados iguales; en el resto, diferencias queridas |
| Login: expulsión, id malo, bytes de más o de menos, nombre largo, corte | corta con mensaje, como Java |

Las 389: en 298 Java rechaza un UUID, un chat JSON o un chunk comprimido roto y nosotros no al leer (el chunk se
mira al descomprimir); en 91 rechazamos nosotros: NBT con el CRC estropeado, metadato de tipo 7, listas de bloques cortadas.

Diferencias queridas con el adaptador: los números de bloque y objeto van tal cual; nombres de equipo de 40; los estados, ranuras y
atributos que el adaptador filtraba llegan; los objetos que no existen en la 1.7.10 (423, 512 en adelante) salen como ranura vacía;
203 (autocompletar) y 204 (ajustes) se mandan; al entrar van los ajustes y luego la marca, el orden de Java.

**Cambios respecto al diseño:** la elección de idioma, distancia y marca la hace ya `handleLogin`, no la conexión.
Quedan para el paso 6, porque no caben en las clases actuales: 0x37 estadísticas, 0x2B con motivo 5, 7 y 8, y UUID y skin de 0x0C.
Los sonidos `game.*` y las partículas `blockcrack_` se traducen al nombre que usa el cliente hoy.

**Tamaño:** unos 33 KB de código en la sección OCPROTO, más lo que compartan de `.text`. Hoy ocupa 0: al no llamarlo nadie, el
enlazador lo quita. La cifra real, y la RAM, saldrán en el paso 4.
XBE de `5757ebb2`: exp 8 384 512, normal 8 364 032 y autotest 8 421 376 bytes. Suben frente a los de antes (8 331 264 y 8 318 976)
por lo juntado de port1710 y los dos arreglos del chat.
Commits: `05794cfb` datos, `7b37041b` escribir, `3a46e6e0` leer, `5757ebb2` conexión. Compilé la Xbox una sola vez para los cuatro.

**No probado:** el cifrado y el modo online (paso 5), el status (es el código de siempre, y en el PC no hay sockets del juego),
la 1.7.2, y nada de `java17/` dentro del juego en la Xbox: solo compila (autotest, exp y normal), y no lo he arrancado en xemu.

### 6.11 Huecos de los traductores, para el paso 9
- **1.8.x** (`ProtocolTranslator189`): 0x2B modo de juego y lluvia (por eso salen los corazones en creativo), 0x2C rayo, 0x34 mapas,
  0x3B a 0x3E marcador y equipos.
- **1.9 a 1.12.1** (`handlePlay19`): sonidos, partículas, explosiones, XP, efectos de poción, marcador y equipos.

### 6.12 Pasos 4 a 6: hechos (27-12). Parado antes del 7

| Paso | Commit | Qué |
|---|---|---|
| 4 | `c7be8a81` | contadores por id de `NetworkManager` acotados a 256 |
| 4 | `aac379c9` | opción `OPTICRAFT_NATIVE17`, **a 0 de fábrica**, y la sesión automática del autotest |
| 5 | sin commit | el cifrado funciona sin tocar código |
| 6 | `efbdbe75` | `Packets17`: estadísticas, fuerza de lluvia y truenos, respuesta de autocompletar, skin de otros jugadores |
| aparte | `14c1ef87` | el chat enseñaba la clave en los mensajes con números ("Teleported Player to commands.tp.success.coordinates"), con las dos vías |

**Base con la opción a 0:** 31 de 31 grabaciones idénticas, con el código del 4, con el del 6 y con el arreglo del chat.

**xemu contra el servidor 1.7.10 real** (`245-datos/sesion17.py`, fotos y registros en `245-capturas/17-*`). Comprobado en el servidor:

| | Opción a 0 (adaptador) | Opción a 1 (nativo) |
|---|---|---|
| colocar tierra, romperla, sacar 5 diamantes del cofre | bien | bien |
| morir y reaparecer, al Nether, morir allí y volver | bien | bien |
| tiempo dentro | unos 165 s | unos 165 s |
| RAM libre al conectar | 34 564 KB | 34 540 KB |
| RAM libre antes de salir | 15 376 KB | 13 964 KB |
| RAM libre en el menú, 20 ticks después de salir | 27 532 KB | 27 308 KB |

Una sesión por columna: la RAM dentro depende de los trozos cargados y varía entre sesiones (13 964 y 10 628 KB en dos con el nativo, la
segunda saliendo desde el Nether). No es una medida fina de la diferencia.

- **Nativo, además:** aviso de logro, y tormenta y cielo despejado mandados por el servidor, vistos en pantalla.
- **Arreglo del chat, con el nativo:** ya pone "Teleported Player to 6.5,101.5,6.5". En esa pasada xemu iba a medio ritmo desde el menú (el PC
  acababa de salir de suspensión): el guion marcó pasos como no llegados, pero el registro del juego los tiene todos.
  Las fotos 1 y 2 de `17-ON-leave` son de esa pasada y salieron negras. La tabla es de la pasada anterior.
- **Libro enorme** (60 000 caracteres): pantalla "Connection Lost", "Internal exception: NBT payload is outside protocol limits",
  vuelve al menú y el juego sigue. El adaptador, en el PC, tira el libro y sigue conectado.
- **Con la opción a 1, otras versiones:** 1.5.2 y 1.12.2 entran y aguantan unos 75 s. Las demás solo por la base del PC.

**Cifrado (paso 5), en el PC:** con el `NetworkManager` de verdad y un intermediario que usa el `CryptManager` de Java delante del
servidor real, adaptador y nativo, con y sin cifrar: entran, 121 columnas, testigo correcto. Hash de sesión: 12 de 12 iguales a Java.

**Tamaño:** OCPROTO pasa de 387 338 + 17 841 a 418 383 + 20 785 bytes (unos 33 KB más, solo con la opción a 1; se descarga fuera del
multijugador). XBE de autotest: 8 429 568 con 0 y 8 474 624 con 1. Con 0: exp 8 392 704 y normal 8 372 224, 8 KB más que en el paso 3.

**Paquetes en cola (paso 6):** `245-datos/vtables.py` sobre los mapas de exp, normal y autotest con 1: ninguna vtable, destructor ni método
de `Packet` en OCPROTO, y ninguna función inline. Las 87 vtables están en la sección 0008.

**No probado:** entrar con cuenta real (lo hace el usuario); skins de otros jugadores en vivo; 1.7.2; las otras seis versiones en xemu
con la opción a 1; nada en la consola. Autocompletar recibe la respuesta, pero el chat aún no la pide: es del paso 7. Tampoco se piden las
estadísticas; las que no son logros se tiran. 0x2B con motivo 5 (demo) se tira a propósito.

### 6.13 Paso 7: hecho (27-12). Parado antes del 8

Todo solo con cable 5; la opción sigue a 0 de fábrica. Commits en `port1710-net`, uno por punto:

| Punto de 6.5 | Commit |
|---|---|
| 1 ajustes (idioma y chunks reales, y otra vez al guardar) | e40c68a5; a36d4e37 los repite con el logro del inventario, como Java |
| 2 dejar de picar (0x07 con estado 1) | 11492079 |
| 3 movimiento 0,03 o 20 ticks; nada si falta el trozo propio | e1882274 |
| 7 objeto tirado: espera al servidor | ba01b289 |
| 4 autocompletar / estadísticas, logros e inventario | 22ae0904 / 1ce9c4e3 |
| 5 libros y bloque de comandos | 56d58b85 |
| 8 grietas de otros y modo aventura | 6e451ac9 |
| 6 salir sin mandar nada | sin cambios: visto en el cable |
| arreglos | b5f86640 (compila en la Xbox), 701e1a66 (contenedor borrado dos veces) |
| solo autotest | 06c70ddc, 9e19faef |

De 22ae0904 a 6e451ac9 no compilan sueltos con el compilador de la Xbox (dos comparaciones en `GuiChat.cpp`); sí en el PC. Desde b5f86640, todo.

**Cómo se comparó con Java.** `245-datos/paso7/`: el cliente Java 1.7.10 de verdad (`Ref17.java`) y el nuestro en xemu obedecen el mismo guion,
y un intermediario (`puente.py`) apunta lo que manda cada uno. `python compara7.py A-cable.txt B-cable.txt` los pone lado a lado.
Guion `todo`, 83 tramos: mismos paquetes, en el mismo orden y con los mismos datos, menos:
- nombre del servidor, idioma y distancia (cada cliente tenía los suyos) e identificadores de entidad;
- cuántos `brazo` y paquetes de movimiento caben en cada tramo (xemu da menos ticks por segundo de reloj);
- BEdit, BSign y AdvCdm: Java rellena con ceros hasta 256 bytes y nosotros mandamos lo justo. El servidor guarda lo mismo.

**Comprobado en el servidor o en pantalla:**
- Cavar: soltar, girar y cambiar de herramienta a medias, y romper del todo.
- Movimiento: quieto, andando, cayendo, en barco y a caballo (salto e inventario del caballo incluidos).
- Libro escrito y firmado, y comando en bloque y en vagoneta: guardados.
- Estadísticas y logros en sus pantallas; un solo aviso de logro.
- **Tirar con 400 ms por sentido:** 5, 4, 3, 2 en la mano; cada objeto aparece una vez en el suelo, con su número propio, y el servidor cuenta 2 y 3.
- **Autocompletar con 400 ms por sentido:** cambiando el texto o cerrando el chat antes de la respuesta, no escribe nada. Con 6 s por sentido:
  pulsar otra vez mientras espera no pide nada, a los 100 ticks se puede volver a pedir, y las respuestas viejas no tocan la palabra nueva.
  En ese caso la nueva tampoco se escribe si antes llegó una vieja: hay que pulsar otra vez.
- **Aventura:** sin herramienta no cava, con pico sí, igual que Java. **Grietas:** se ven las de otro jugador y se quitan cuando lo deja.
- **Al salir:** ningún paquete antes de cerrar.

**Fallo encontrado, también en las otras ramas.** `~EntityPlayer` borraba el contenedor abierto, que ya borra su pantalla. Al salir tras cerrar el
inventario del caballo desde el guion, el juego se cayó. Arreglado en 701e1a66. Por el código, también pasaría si el servidor te echa con un cofre abierto;
con el arreglo eso se probó y sale el mensaje sin caída (no pulsé "Back to title screen"). wt-164, wt-xbox-igualada y wt-opti30 tienen las mismas dos líneas.

**Base del PC:** 31 de 31 en cada uno de los 13 commits, de e40c68a5 a 9e19faef (`245-pruebas/por-commit7*.txt`).
**Compilado limpio en 9e19faef:** exp 8 404 992 y normal 8 388 608 bytes con la opción a 0, autotest con 1 8 491 008. Vtables de `Packet`: ninguna en OCPROTO.

**Sesiones con build limpia y xemu a ritmo normal** (`17-OFF-leave-*`, BUILD 06c70ddc; `17-ON-leave-*`, BUILD 9e19faef; entre los dos solo cambia una
línea de registro del autotest). Poner, romper, cofre, morir, Nether, morir, volver y salir: todo BIEN en las dos, sin caídas y con las seis fotos buenas.

| KB libres | al conectar | antes de salir | en el menú |
|---|---|---|---|
| opción a 0 | 34 564 | 20 544 | 28 112 |
| opción a 1 | 34 508 | 18 828 | 27 588 |

**Sin tocar, para decidir:**
- Con los demás servidores, libros y bloques de comandos no mandan nada (como antes). Y `writeItemStack` no manda la etiqueta de los objetos que no
  se gastan (`Item::func_46056_k` da siempre falso).
- Java manda 0x08 después de usar el bloque y no lo manda si el bloque no cabe; nosotros lo mandamos antes.
- El arreglo del chat (14c1ef87) no entra en 1.6.4, 1.5.2 ni 1.2.5: no tienen `ChatComponent.cpp`. Su chat pasa por `ProtocolRegistry.cpp`; la 1.6.4 ya
  resuelve %d y %.2f; 1.5.2 y 1.2.5 solo %s y %N$s, así que ahí un %d podría salir tal cual (sin probar).

**No probado:** consola real, cuenta real, 1.7.2 con la opción a 1, y los otros servidores en xemu en este paso (solo la base del PC).

### 6.14 Paso 8: hecho (28-12). Nativo encendido, solo en `port1710-net`

| Commit | Qué |
|---|---|
| 22c5fe4a | un logro cuenta si vale más de 0, como Java. Los locales solo suben de uno en uno, así que no cambian |
| 843faa95 | versión por defecto 5 (detección fallida, número desconocido, botón de versión). 78 sigue siendo 1.6.4 y el byte del ping antiguo sigue en 78 |
| e82cdd73 | `OPTICRAFT_NATIVE17` a ON de fábrica; con `-DOPTICRAFT_NATIVE17=OFF` vuelve el adaptador. 1.7.2 sigue en el adaptador |
| 1effc979 | solo autotest: volver a entrar tras la expulsión y servidor guardado |

**OJO al juntarlo:** CMake guarda la opción en cada carpeta `build`. Una carpeta que ya la tenga en OFF seguirá en OFF aunque cambie el valor de fábrica:
hay que configurar con `-DOPTICRAFT_NATIVE17=ON`. `bx1710-net.ps1` ya lo hace siempre. Se nota en el registro: `adapter=Connection17`.

**Base del PC:** 31 de 31 en los 4 commits (`245-pruebas/por-commit8.txt` y `por-commit8b.txt`). Logros (`p_logro.cpp`, solo PC): con 0 no cuenta, con 1 sí, y uno local sí.

**Compilado limpio en 1effc979:**
| | opción a 0 | opción a 1 | diferencia |
|---|---|---|---|
| exp, fichero | 8 404 992 | 8 441 856 | +36 864 |
| normal, fichero | 8 388 608 | 8 425 472 | +36 864 |
| imagen cargada (las dos) | 9 301 376 / 9 284 992 | 9 338 240 / 9 321 856 | +36 864 |

De eso, 33 496 están en OCPROTO.

**xemu, opción a 1:**
| Servidor | Entrada | Resultado |
|---|---|---|
| 1.7.10 | detección; guardado como 5; detección fallida (servidor que no contesta al estado) | dentro por `Connection17` las tres |
| 1.6.4 | detección; guardado como 78 | dentro, protocolo 78 |
| 1.5.2, 1.8.9, 1.12.2, 1.20.1, 26.2 | detección | dentro |
| 1.2.5 | fijo 29 | dentro |
| 1.2.5 | detección | **no entra, y antes tampoco** (ver abajo) |
| 1.7.10 guardado como 4 | adaptador | el servidor lo echa: "Outdated client! Please use 1.7.10" (es lo correcto) |

Los guardados se crean con los botones de "Agregar servidor", se leen de `servers.dat` y se borran al acabar.

**Expulsión con el cofre abierto:** sale el mensaje, "Back to title screen" lleva al título, vuelve a entrar y el cofre se abre y se cierra. Sin caída.

**Memoria** (xemu, autotest de 1effc979, mismo servidor 1.7.10 y mismo mundo):
| KB libres | al conectar | mínimo dentro (113 s) |
|---|---|---|
| opción a 0 | 34 556 | 12 396 |
| opción a 1 | 34 524 | 12 344 |

Las primeras fotos de 1.7.10 salieron oscuras: el jugador de prueba estaba guardado en el Nether, dentro de un bloque. Aparté su fichero
(`245-pruebas/jugador-nether`) y la foto repetida es buena. Las de "detección fallida" no salieron (ventana sin tamaño): ahí solo vale el registro.

**1.2.5 en automático: fallo anterior, sin tocar.** Su servidor no contesta a nuestro ping antiguo largo y la detección falla. Con el XBE anterior
(por defecto 78) tampoco entraba; ahora prueba con 5 y tampoco. Poniendo la versión 1.2.5 a mano sí. Arreglo posible: repetir con el FE solo si falla el largo.

**No probado:** consola real, cuenta real, un servidor 1.7.2 de verdad, Bedrock, y las versiones intermedias en xemu (solo la base del PC).

## 7. Lista de paquetes del protocolo 5

**Nativo** (`java17/`, con `OPTICRAFT_NATIVE17` a 1): 24 de 24 de salida y 65 de 65 de entrada. De 37 solo se usan los logros, y 2B va
sin el motivo 5 (demo). Lo de abajo es lo que hace **el adaptador**, el que usa hoy el juego.
"Bot" = llegó del servidor 1.7.10 real y se leyó bien en el PC. "Leído" = hay código, no ha llegado en ninguna prueba.

**Del servidor (65)**
- Hecho, bot (48): 00-06, 08, 09, 0B-0F, 11-13, 15-1F, 20, 22-24, 27-29, 2B, 2D, 2F-31, 35, 38, 39, 3B-3F.
- Hecho, chunks: 21 y 26. Llegan 364 columnas, pero el volcado no distingue por cuál de los dos.
- Leído (13): 07 reaparecer, 0A cama, 10 cuadro, 14 entidad quieta, 25 grietas, 2A partículas, 2C rayo, 2E cerrar ventana,
  32 transacción, 33 cartel, 34 mapas, 36 editor de cartel, 40 desconexión.
- Falta (2): 37 estadísticas, 3A autocompletar.
- Parciales aunque estén arriba: 0C (sin UUID ni propiedades), 25 (llega, el cliente no lo dibuja), 2B (sin fuerza de lluvia ni
  demo), 3E (nombres cortados a 16), 3F (solo `MC|TrList`), 01 y 07 (aventura).

**Del cliente (24)**
- Con efecto comprobado en el servidor (6): 01 chat, 02 usar entidad, 08 usar bloque, 0A brazo, 10 creativo, y 17 en `MC|TrSel`,
  aceptado sin corte.
- Mandados y sin corte, efecto sin comprobar: 00, 06, 0D y 13.
- Con código en el adaptador, sin prueba propia: 03, 04, 05, 07, 09, 0B, 0C, 0E, 0F, 11, 12, 16 (solo reaparecer).
- Parcial: 15 (valores fijos), 17 (faltan BEdit, BSign y AdvCdm). Falta: 14, y 16 con 1 y 2.
