# 199 — INFORME: red nativa 1.5.2, fase B (traductores emiten 61 directo)

Terminado por un subagente de Claude (agy se quedó sin cuota a mitad del 189).
Árbol `wt-agy-escudo`, rama `agy-red61-faseB` (sobre c6f537e2). Sin push, sin FTP.

## Commits (uno por adaptador)
- b057e7c0 (agy) ModernJavaAdapter 1.13–26.3 a 61 directo. El código del 200 (Packet* directos y pushNative61) no se ha tocado.
- acbac6f7 (agy) ProtocolTranslator340 (1.12.2). agy lo probó en xemu.
- d3b8c50c ProtocolTranslator189 (1.8.9). Lo empezó agy y lo terminé yo.
- e5f1517b PreFlatteningAdapter (1.7.2–1.12.1)
- 55d9c590 BedrockAdapter
- 7feb0d22 PreNettyLegacyAdapter (b1.7.3–1.6.4)

## Qué hace ahora cada adaptador
Todos escriben el formato 1.5.2 (61) y lo decodifican con `decodeWire61Packet`. Los chunks van por `enqueueChunkColumn61` / `enqueueChunkUnload61`: sin Packet50 y sin comprimir y descomprimir con zlib cada columna. Cambios comunes: Packet252 vacío en lugar del handshake "-", y Packet1Login sin nombre de usuario, con modo y dimensión en un byte. Packet4 lleva la edad del mundo. Packet5/103/104/107 llevan el ItemStack con el NBT siempre presente. Packet53 usa id u16, así que ya no hace falta el apaño del Packet52 de una entrada. Los ítems del suelo se mandan como Packet23 tipo 2 + metadatos en el hueco 10. También: velocidad en Packet24, pitch/yaw en Packet23, Packet29 agrupado y Packet20 con el 0x7F final. Packet60/61/100/54 llevan sus campos finales. En sentido cliente→servidor se usa directamente Packet2ClientProtocol, se ignoran 203/204/252/205(0) y Packet205(1) es reaparecer.
- **189**: lo que dejó agy, revisado. Añadí MC|TrList (aldeanos) rehecho en formato 1.5.2: antes se reenviaban los bytes de la 1.8 tal cual y la lista no cuadraba.
- **PreFlattening**: además, el tipo 71 ya es marco de ítem (el puente lo convertía en grava cayendo). Los bloques que caen conservan su id y meta. El clic de ventana envía el modo completo y la colocación de bloques los offsets del cursor (losas y escaleras). En 1.7, Packet205(1) ya reaparece de verdad: antes el puente lo convertía en un Packet9 que writePlay17 ignoraba. En 1.7, las habilidades mandan las velocidades reales.
- **Bedrock**: login, tiempo, cambio de bloque y secciones en formato 61. Los paquetes del cliente que traduce tienen el mismo formato en 29 y en 61.
- **PreNetty** (era la fase C del 197): arreglados los 3 fallos del análisis. El Login de la 1.3+ ya no lee un username que no existe. Packet202: bytes en 1.3–1.5.2 y floats solo en 1.6. Packet15/102/107 hacia servidores 1.3+ van con cursor y NBT. Además: los metadatos de ítem de la 1.2.x se leen como id/cantidad/daño, el spawner de la 1.2.x pasa a NBT, y Packet54/60/61/131 llevan sus campos de 61. Los servidores anteriores a la 1.3 siguen recibiendo los paquetes del cliente en bytes del protocolo 29 (es su formato real), así que ese sentido sigue usando `encodePacket61ToWire29Bytes` de Legacy29Bridge. **Legacy29Bridge no se borra (B6 pendiente)**: solo queda ese uso y `enqueueNativeChunkColumn`, que ya no llama nadie.

## Compilación
Con BUILD.lock ("subagente 199 build"), `xbox-release-exp` y `xbox-release` desde wt-agy-escudo. Se compiló tres veces (tras 189, tras PreFlattening+Bedrock y tras PreNetty): **exit 0 en los dos presets las tres veces**, 0 errores, 0 warnings C nuevos (solo los LNK4229 de siempre).

## Lo que NO se ha probado (todo)
Por falta de memoria en el PC no se arrancó ningún servidor Java ni xemu. Nada de este trabajo se ha probado en ejecución (salvo el 340 de agy):
- 1.8.9 (:25567), 1.7.x/1.9–1.12.1 (PreFlattening), Bedrock y servidor-1.2.5 (:25565) / 1.3–1.6.4 (PreNetty). Falta probar entrar, criaturas/objetos, romper/poner, cofre, aldeano, chat, morir y reaparecer.
- Sin medir: freeKB, CPU del traductor (ms por chunk; el 189 trae el log `chunkperf` cada 50 columnas que dejó agy), nan/X87 y watchdog.
- Todo se ha comprobado leyendo el código y comparando formatos con `mcp-diff\src152` (Packet*.java, MerchantRecipeList, NetClientHandler).

## Riesgos
- Un byte de desfase en un paquete corta la conexión. Lo más delicado: Packet23 (umbral de tipos para servidores antiguos: minecart 11/12 si proto < 60; grava/huevo 71/74 si < 47, elegido de memoria), el ItemStack de los metadatos en PreNetty 1.3.2 (supongo ItemStack completo desde la 39) y MC|TrList de la 1.8.9 (supongo uses/maxUses como int al final de cada oferta).
- Bedrock sigue mandando cada sección como columna groundUp, igual que antes con el puente (cada sección puede borrar las otras). Ya pasaba antes; no lo he cambiado.
- En el Nether, una columna toda de aire sintetizada (`enqueueChunkColumn61`) mete luz de cielo. Solo afecta a columnas vacías.
- PreNetty: el reenvío "forward29" (16, 17, 25, 54, 131, 132…) sigue limitado a servidores 28/29, como hacía el puente.

## Paridad PS2 1.5.2
Todo es C++ portable sin guardas de plataforma: los 6 commits se pueden llevar con cherry-pick a wt-152-ps2 cuando tenga la fase A (red 61). Hay que mirar la RAM en PS2: ahora el chunk llega ya descomprimido (`setDecoded`), igual que en 340/ModernJava.


## PRUEBAS agy (15-12, xemu real sobre 7feb0d22..9c355566)

Todas las pruebas se ejecutaron en `xemu` (uno a uno con `-Xmx1G`, sin tocar los servidores del usuario `:25569/:25570/:25571`, con `g_livePad` sobre gdbstub para pulsar `RT`/`LT`/`B`/`A` sincronizados).

### Rendimiento de chunks (ms/chunk en el traductor, ANTES vs DESPUÉS) y estabilidad

| Versión / Adaptador | Puerto | ANTES (`ms/chunk`) | DESPUÉS (`ms/chunk`) | Mejora | `freeKB` (mín..final) | `nan` / `[X87]` / `main stuck` / `kicks` |
|---|---|---:|---:|---:|---:|---|
| **1.8.9** (`ProtocolTranslator189`) | `:25567` | `10.497 ms` (n=150) | `0.160 ms` (n=450) | **65.6×** | `17564..21808` | `0 / 0 / 0 / 0` |
| **1.12.2** (`ProtocolTranslator340`) | `:25566` | `4.787 ms` (n=150) | `2.793 ms` (n=400)* | **1.7×** | `16324..20064` | `0 / 0 / 0 / 0` |
| **1.12.2** vía `PreFlatteningAdapter(340)`** | `:25566` | — | `0.160 ms` (n=400) | — | `17536..19116` | `0 / 0 / 0 / 0` |
| **1.2.5** (`PreNettyLegacyAdapter`, proto 29) | `:25565` | `21.813 ms` (n=25) | `0.183 ms` (n=25) | **119.2×** | `22748..24280` | `0 / 0 / 0 / 0` |
| **1.5.2** copia propia (nativo proto 61) | `:25573` | — | nativo directo | — | `32376..32732` | `0 / 0 / 0 / 0` |
| **26.2** (`ModernJavaAdapter`, proto 776) | `:25568` | `14.734 ms` (n=100) | `0.426 ms` (n=225) | **34.6×** | `17444..17444` | `0 / 0 / 0 / 0` |
| **1.20.1-agy** (`ModernJavaAdapter`, proto 763) | `:25572` | — | `0.086 ms` (n=250) | — | `30316..30340` | `0 / 0 / 0 / 0` |

\* `ProtocolTranslator340` mantiene `deflateColumn` de caché comprimida para la ventana de chunks de consolas 64/32 MB (`routeChunk`); bajó al retirar `Packet50PreChunk` + `Legacy29Bridge`.
\*\* Probado en vivo en `xemu` con un bypass local temporal en `NetworkManager.cpp:169` (revertido antes del build final) porque no había jar `1.7.10`/`1.9–1.12.1` en disco. Tampoco había jar `1.6.4` ni servidor Bedrock en disco (Bedrock auditado y compilado).

### Cobertura funcional verificada con capturas (`buzon-xbox\199-fotos\`)
- **1.8.9 (`final-1.8.9-*.png`)**: entrada, vaca/cerdo, espada de diamante en el suelo (`Packet23` tipo 2 + `Packet40` slot 10), rotura de bloque, cofre abierto con **5 diamantes**, **losa de piedra colocada a media altura superior** (offset cursor Y>0.5), **aldeano (`entity.Villager.fisherman`) abierto con 3 ofertas reales vía `MC|TrList`** (Esmeralda x1 por 20 Cuerda, Esmeralda, 6 Pescado), chat (`Encargo199-chat-ok`), muerte y respawn con 10 corazones.
- **1.12.2 (`after-1.12.2-*.png`, `final-1.12.2-*.png`)**: entrada, vaca/cerdo, espada en suelo, rotura y colocación de bloque, cofre abierto (`Chest`), chat, muerte y respawn en Overworld con 10 corazones y bloques 1.12.2.
- **PreFlattening (`preflat-1.12.2-*.png`)**: entrada, vacas/cerdos, espada en suelo, cofre abierto (`Cofre`), chat, muerte y respawn con 10 corazones y 0 kicks tras el arreglo de KeepAlive.
- **1.2.5 (`final-1.2.5-*.png`)**: jungla completa, ítems reales flotando en el suelo (`Packet21` → `Packet23` tipo 2 + `Packet40` slot 10), rotura y colocación de tierra (`8→7`), chat (`[Server] Encargo199-chat-ok`), cambio a supervivencia con 10 corazones.
- **1.5.2 copia propia (`final-1.5.2-*.png`)**: nativo 61, losas y cofre en hotbar, chat, caída letal (`¡Estás muerto!`), respawn vivo con 10 corazones.
- **26.2 (`final-26.2-*.png`) y 1.20.1-agy (`final-1.20.1-*.png`)**: vacas/cerdos/espada en suelo, cofre abierto con **5 diamantes**, **losa superior a media altura** (26.2), chat, muerte y respawn con 10 corazones.

### Fallos cazados en vivo y arreglados (3 commits nuevos sobre `7feb0d22`)
1. **`4774f5b1` — `ProtocolTranslator189.cpp`**: al abrir un aldeano en `1.8.9` salía `container.notSupported` porque `kWindowOpen` solo aceptaba tipos `0..5` (faltaban `minecraft:villager=6`, `beacon=7`, `anvil=8`, `hopper=9` y `minecraft:container=0`, además de cerrar ventana en el servidor si no soportada), y en C→S faltaba `case kNPlugin` para reenviar `MC|TrSel`, `MC|ItemName` y `MC|Beacon`. Verificado en vivo en `final-1.8.9-02c-villager.png`.
2. **`9973bd82` — `PreFlatteningAdapter.cpp`**:
   - En `writePlay19` (`case 0`), reenviar los `Packet0KeepAlive(0)` no solicitados del cliente hacía que Paper/Spigot/Vanilla 1.9–1.12.2 expulsaran al jugador en 2 s (`Player sent an invalid keepalive!`). `handlePlay19` ya responde directamente al `cbKeepAlive` del servidor, así que `case 0` ahora se ignora (0 kicks verificado en vivo).
   - En `handlePlay19` faltaban `cbAbilities` (`Packet202`) y `cbGameEvent` (`Packet70` cambio de modo de juego / lluvia), y en `writePlay19` faltaba `case 202` (abilities C→S). Añadidos en protocolo 61.
3. **`9c355566` — `ProtocolTranslator189IO.cpp`**: retirado el log temporal `[chunkperf] emit-189` que quedó en `d3b8c50c`.

### Compilación final y limpieza
- `cmake --build build/xbox-release -j 4` → **exit 0**.
- `cmake --build build/xbox-release-exp -j 4` → **exit 0**.
- Eliminados temporales: `build/xbox-exp-test`, `bin/xbox-autotest`, `servidor-1.20.1-agy`, `servidor-1.5.2-agy`.
- Verificado: `git status --short` vacío, `BUILD.lock` libre, 0 procesos `xemu`/Java nuestros.
- Paridad PS2 1.5.2: los 3 commits nuevos (`4774f5b1`, `9973bd82`, `9c355566`) son C++ portable sin guardas de plataforma y se pueden llevar con cherry-pick junto con los 6 anteriores a `wt-152-ps2`.
