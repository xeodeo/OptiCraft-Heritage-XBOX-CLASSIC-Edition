# 208 — ANÁLISIS: red nativa 1.6.4 (protocolo 78) frente a 1.5.2 (61)

Árbol `wt-164`, rama `port164`. Fuente: `mcp-diff/src152` contra `mcp-diff/src164` (`Packet*.java`,
`NetClientHandler.java`, `EntityClientPlayerMP.java`, `DataWatcher.java`, `Entity*.java`), comparando
`readPacketData`/`writePacketData` uno a uno (quitado el ruido de `DataInputStream`→`DataInput`, valores
por defecto y renombres MCP).

## 1. Resumen: el salto 61 → 78 es pequeño

De 82 paquetes de la 1.5.2, **solo cambian en el cable 7** y hay **3 nuevos**. Nada desaparece.
Login, handshake (`Packet2`, ahora con el byte 78), cifrado (252/253), chunks (51/56), ItemStack con NBT,
DataWatcher (mismos tipos 0-6), 205 (reaparecer), 204, 206-209, 250... son idénticos.

| ID | Sentido | 61 (1.5.2) | 78 (1.6.4) | Qué toca en el cliente |
|---|---|---|---|---|
| **3** Chat | ↔ | texto con códigos § | **S→C es JSON** (`ChatMessageComponent`: `text`, `translate` + **`using`**, `color`, `bold`...). C→S sigue siendo texto (máx. 100, el servidor echa si pasa) | `handleChat`: JSON → texto con § traducido con los .lang del juego (`chat.type.text`, `death.attack.*`, `multiplayer.player.joined`...). El parser que ya hay (`chatJsonToLegacy`) solo entendía `with` (1.7+); falta `using` y buscar en StringTranslate |
| **8** UpdateHealth | S→C | `short` vida | **`float`** vida | `setPlayerSPHealth(float)` directo: medios corazones reales |
| **19** EntityAction | C→S | `int id, byte acción` | + **`int auxData`** | acción 6 = salto del caballo (`potencia*100`), 7 = abrir inventario del caballo |
| **27** PlayerInput | C→S | (no existe en 61) | **nuevo**: `float strafe, float forward, bool salto, bool agacharse` | montado se manda esto + `Packet12` en vez de `Packet11/13` con -999: el servidor mueve la montura y baja al jugador si agacha |
| **39** AttachEntity | S→C | `int jinete, int vehículo` | + **`ubyte estado`** (0 = montar, 1 = correa) | estado 1: `setLeashedToEntity(holder,false)` / `clearLeashed(false,false)` si -1 |
| **44** UpdateAttributes | S→C | (no existe) | **nuevo**: `int id, int n` y por atributo `str(64) nombre, double base, short m` + `m×{long,long uuid, double, byte op}` | `getAttributeInstanceByName` → base, quitar modificadores y poner los del servidor (velocidad del jugador y del caballo, salto, vida máxima). Atributos que el cliente no tiene: se leen y se ignoran (Java crea uno nuevo; aquí no hace falta y no gasta RAM) |
| **62** LevelSound | S→C | nombre máx. 32 | nombre máx. **256** | solo el límite de lectura (con 32 un nombre largo cortaría la conexión) |
| **100** OpenWindow | S→C | ... + `bool título propio` | + **`int idEntidad` si tipo == 11** | tipo 11 = inventario del caballo: `displayGUIHorse(caballo, new AnimalChest(título, propio, huecos))` |
| **133** TileEditorOpen | S→C | (no existe) | **nuevo**: `byte tipo, int x, y, z` | abrir el editor de cartel (el servidor 1.6.4 lo manda al poner el cartel; el TE puede no existir aún → uno temporal, como Java) |
| **200** Statistic | S→C | `int id, byte cantidad` | `int id, **int** cantidad` | solo el formato |
| **202** Abilities | ↔ | `byte flags, byte vuelo*255, byte paso*255` | `byte flags, **float** vuelo, **float** paso` | solo el formato (en los dos sentidos) |
| **254** Ping | C→S | `FE 01` | `FE 01 FA "MC|PingHost" ...` | la lista de servidores usa su propio sondeo (`pollPreNettySlp`, `FE 01`); el 1.6.4 responde al `FE 01` con el formato `§1`. Se comprueba en la prueba |

Cambios de **significado** sin cambio de formato:
- `Packet4` tiempo negativo = ciclo parado: ya se trata igual que en 61.
- `Packet23` tipo **77** = nudo de correa (`EntityLeashKnot(x,y,z)` en coordenadas de bloque).
- `Packet24` tipo **100** = caballo (ya está en EntityList).
- **Metadatos**: disposición 1.6.4 nativa. `EntityLivingBase`: 6 vida float, 7 color de poción, 8 ambiente,
  9 flechas, 10 nombre, 11 nombre visible. Jugador 17 absorción float, 18 puntos. Caballo 16/19/20/21/22.
  Cambios de tipo respecto a 61: barca y vagoneta 19 `int`→`float` (golpes), lobo 18 `int`→`float`,
  dragón 16 y wither 16 desaparecen (vida en 6).

## 2. Diseño: un "dialecto" de cable por conexión (no un puente)

En la 1.5.2 se hizo 29→61 con un puente (Legacy29Bridge) porque cambiaban 27 paquetes. Aquí cambian 7, y
todos los traductores (189, 340, PreFlattening, ModernJava, Bedrock, PreNetty) ya emiten bytes 61 y los
decodifican con `decodeWire61Packet`. Lo más seguro y barato:

- `Packet::wireProtocol()` (estático, uno por conexión; solo hay una conexión a la vez, la pantalla partida
  es local). Lo fija `NetworkManager` al crearse: **78** si es conexión nativa a un 1.6.4, **61** para un
  1.5.2 nativo y para **todos los traductores**.
- Los 7 paquetes que cambian leen/escriben según el dialecto. Los 3 nuevos solo se registran; en 61 nunca
  llegan y el cliente no manda `Packet27` ni las acciones 6/7 si el dialecto no es 78.
- Así **los traductores no se tocan** (siguen hablando 61, sin regresión) y el servidor 1.5.2 nativo sigue
  entrando directo, sin adaptador.
- El remapeo de metadatos de la fase 1 (61 → disposición 1.6.4) **solo se aplica si el dialecto es 61**.
  Con 78 los huecos llegan ya donde los espera la entidad.
- `DataWatcher`: además de int/short→float (fase 1), float→int para barca/vagoneta (78 manda el daño en
  float y el port lo guarda en int).

### Registro de protocolos
- `kNativeProtocol = 78` ("1.6.4 (Native)") en la rama port164; nuevo `kNative152Protocol = 61` ("1.5.2",
  también nativo) e `isNativeWireProtocol(id)`. El 78 deja de ir por `PreNettyLegacyAdapter` (que sigue para
  b1.7.3..1.4.7, 1.2.5, 1.6.1/1.6.2).
- `NetworkManager`, `ProtocolAdapterFactory` (sondeo y elección de adaptador), `ProtocolVersion.h`
  (`isEnabledForAdapter`) y `ThreadConnectToServer` (el byte de `Packet2ClientProtocol` = 78 o 61 nativo;
  61 para los traductores, como hasta ahora) usan `isNativeWireProtocol` en vez de `== kNativeProtocol`.
- Detección automática: el sondeo `FE 01` devuelve 78 → nativo 78; 61 → nativo 61.

## 3. Qué cambia en el juego (cliente)

1. **Montar (Java 1.6.4 `EntityClientPlayerMP.onUpdate`)**: con dialecto 78 y montado → `Packet12` +
   `Packet27(moveStrafing, moveForward, salto, agacharse)`, y nada de `Packet11/13` con -999 ni de
   `Packet19` de agacharse/esprintar. El servidor mueve al caballo (`EntityHorse` ya solo anima en el cliente
   MP, como Java) y te baja si agachas.
2. **Salto del caballo**: `EntityClientPlayerMP::func_110318_g` → `Packet19(6, potencia*100)` (hoy no
   manda nada en MP).
3. **Inventario del caballo**: tecla de inventario montado en un caballo → `Packet19(7)` (Java
   `func_110322_i`); el servidor responde con `Packet100` tipo 11.
4. **Correas**: `Packet39` estado 1 y `Packet23` tipo 77. Quitar el guarda MP de
   `EntityLiving::interactFirstLeash` solo con dialecto 78 (Java lo ejecuta también en el cliente como
   predicción; con un servidor 61 dejaría una correa fantasma). `EntityLeashKnot::interact` ya es como Java
   (Java también protege con `isRemote`): no se toca.
5. **Etiquetas**: el nombre llega por metadatos 10/11 nativos (sin remapeo). El uso va por `Packet7`.
6. **Vida float, habilidades float, estadísticas int, editor de cartel, chat JSON**.
7. `Packet44` para el propio jugador (Java manda `generic.movementSpeed` 0.1 y el modificador de esprintar
   con el mismo UUID que usa el cliente): se aplica tal cual.

## 4. Traductores (fase C, se deja para después)

Siguen emitiendo 61 y funcionan igual. Lo que ganarían emitiendo 78 (caballos de servidores modernos):
`Packet24` tipo 100 + metadatos de caballo, `Packet100` tipo 11, `Packet39` correa, `Packet23` tipo 77,
`Packet44` (velocidad/salto), ítems 417-421. Con el dialecto por conexión, un traductor podría pasar a 78 de
uno en uno (cambiar su `setWireProtocol` y lo que emita), sin tocar los demás.
`PreNettyLegacyAdapter` ya no se usa para 78 (es nativo); sigue para 73/74 (1.6.1/1.6.2).

## 5. Riesgos
- Un byte de más o de menos corta la conexión: los 7 paquetes se comparan con el Java en la prueba real
  contra `minecraft_server.1.6.4.jar` (puerto 25574).
- `Packet44` con muchos modificadores: lectura acotada (máx. 64 atributos, 64 modificadores por atributo)
  para no reservar memoria de un paquete corrupto.
- Chat JSON: claves sin traducción en el .lang → se cae al patrón interno o a `clave arg1 arg2`.
- Dragón/wither: su barra de jefe en 78 debe leer la vida del hueco 6 (pendiente si no se ve bien).
