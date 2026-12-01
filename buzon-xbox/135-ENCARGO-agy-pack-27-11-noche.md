# 135 — Encargo agy: pack grande 27-11 noche (bugs 1.5.2 + 1.2.5 tras build bknscozcw)

Usuario probo la build bknscozcw (1.5.2 + 1.2.5 con muneco animado, Water/Jesus 1.5.2 y fix de lluvia) y dejo esta
lista de cosas por arreglar o portar. Dividido en PRIORIDADES.

## Tu arbol (SOLO estos)

- `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-agy-152`, rama `agy-mineria` (sale de `port152-int` con tu
  trabajo del bot minero). Trabajo 1.5.2 va aqui.
- `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-opti30`, rama `opti30-erluza`. Trabajo 1.2.5 va aqui.
- **NO toques** `wt-build-152` (es de Claude) ni otros worktrees.
- `git add <fichero>` nombrando cada uno, nunca `-a` (puedo tener trabajo a medias en wt-opti30).
- Commits en ingles cortos, uno por tema.

## Reglas generales

- Comentarios WHY en el codigo (origen 4J/LCE/OptiFine, guards por plataforma, bugs historicos, trade-offs). El default
  del repo es comentar el porque — no lo quites, no lo saltes.
- Candado `buzon-xbox\BUILD.lock` antes de compilar o abrir xemu.
- **NO tocar firewall** (el usuario pidio explicito; si hace falta regla para UDP, pedir permiso primero en el informe).
- NO `/fp:fast` nunca.
- Dos XBE por version (480 + 720), build normal + exp = 4 por version.
- Al terminar, deja un `135-INFORME-agy.md` con que hiciste, pruebas y commits.

## Contexto rapido del estado

Build actual en consola: `bknscozcw` (27-11 noche) con Water/Jesus split 1.5.2, muneco animado toggle 1.5.2+1.2.5, fix
de lluvia 1.5.2+1.2.5. Usuario confirmo:

- Lluvia: AHORA LLUEVE en 1.5.2 (bien), pero baja un pelin los FPS.
- Water/Jesus: hecho en 1.5.2, **falta portar a 1.2.5**.
- Muneco animado toggle: subido, por probar.

---

## PRIORIDAD 1 — Arreglos cortos y urgentes

### 1.1 Crear mundo -> Opciones de juego: B saca al menu principal (URGENTE, "molestoso")

- Fichero: `src/net/minecraft/src/legacy/LegacyCreateWorldScreen.cpp` (y `GuiCreateWorld.cpp` si existe).
- Sintoma: en la subpantalla "Opciones de juego" dentro de Crear mundo, B te manda al Menu Principal en vez de volver.
- Arreglo: handler de B / BUTTON_CANCEL debe `mc->displayGuiScreen(parentScreen)` donde parentScreen es
  GuiCreateWorld, no nullptr ni el main menu. Mira si el parent llega bien al constructor de la subpantalla.
- Revisar tambien "Mas opciones" y "Semilla" por si tienen el mismo bug.
- 1.5.2 solo por ahora.
- Estado JSON: `buzon-xbox/estado/crear-mundo-b-sale.json`.

### 1.2 Portar Water/Jesus de 1.5.2 a 1.2.5 (wt-opti30)

- Copia 1:1 de lo que ya esta en `wt-build-152`:
  - `src/mods/adminmode/AdminHooks.h`: enum JESUS justo antes de Weather, descripcion `(Jesus)` en el comentario.
  - `src/mods/adminmode/AdminModeMod.cpp`: anadir `jesus` a `kModules[]` (descripcion ES+EN), mover el `motionY +=
    0.06` de Water a Jesus en tickPlayer.
  - `src/mods/adminmode/GuiAdminMenu.cpp`: anadir `AH::Jesus` despues de `AH::Water` en `kTabMove[]`.
  - `src/net/minecraft/src/BlockFluid.cpp`: `getCollisionBoundingBoxFromPool` comprueba `AdminHooks::Jesus` (no Water) y
    devuelve caja solida en la superficie cuando `minY >= j + 0.4`.
- Water queda igual en 1.2.5: `EntityLiving.cpp` swim x2, `World.cpp` corriente anulada en isLocal.
- Estado JSON: `buzon-xbox/estado/water-camina-sobre-agua.json`.

### 1.3 Vagoneta con generador: registrar item id 422

- Usuario probo `/give <jugador> 422` y le dijo que no existe el item. En Java 1.5.2 el id 422 es
  `EntityMinecartMobSpawner` (Minecart with Spawner).
- Fichero 1.5.2: `src/net/minecraft/src/Item.cpp` / `Items.cpp` y `EntityMinecart.cpp`.
- Patron: copia de como estan registradas `Items.minecartHopper` (id 408) y `Items.minecartTnt` (id 407); anade
  `minecartMobSpawner` (id 422).
- `EntityMinecart::createMinecart(world, x, y, z, type)` debe aceptar `type=5` (SPAWNER) y crear la entidad con un
  spawner interno. Al colocar en rail debe tener pigzombie por defecto; clic derecho con huevo de generar cambia el
  mob.
- Referencia: `mcp-diff/src152/` para Items.java, EntityMinecartMobSpawner.java.
- Solo 1.5.2. Estado JSON: `buzon-xbox/estado/152-generador.json`.

### 1.4 Log UDP 9999 no llega al PC

- Sintoma: usuario enciende la consola, el receptor UDP 9999 escucha pero no llega nada. Build en consola =
  `bknscozcw` (con `XBOX_NETLOG_HOST=192.168.0.18`, hard-coded en compile).
- **NO tocar el firewall** sin permiso explicito del usuario. Si crees que es el firewall, dejalo apuntado en el
  informe y pide permiso.
- Diagnostico paso a paso (ver `buzon-xbox/estado/log-udp-no-llega.json`):
  1. Loopback: `echo hola | nc -u -w1 127.0.0.1 9999` -> si no sale en el receptor, el receptor esta roto.
  2. IP del PC: `ipconfig | findstr IPv4` -> sigue siendo 192.168.0.18?
  3. IP de la consola en el dashboard.
  4. Que XBE esta cargando el usuario (default 480p o 720p).
  5. `tshark -i Ethernet -f "udp port 9999"` -> ver si el paquete llega al PC (si llega pero el receptor no lo ve =
     firewall o receptor).
  6. Anadir un `MC_LOG_WARN("tick","alive %d", ticks)` cada 20 ticks en Minecraft::runTick, recompilar, subir, y
     confirmar si sale algo.
- **ES BLOQUEADOR del enderman** (ver 2.1): sin log no se diagnostica.

---

## PRIORIDAD 2 — Bugs funcionales

### 2.1 Enderman no se enfurece al mirarlo (persiste tras bknscozcw)

- Build bknscozcw ya llevaba el log de diagnostico en EntityEnderman.cpp pero como el UDP no llega no se puede leer.
- Depende de 1.4. Cuando el UDP funcione:
  - mirar al enderman a < 24 bloques y leer: dist, dot, threshold, canSee, attack.
  - si dot < threshold por poco -> bajar umbral un pelin.
  - si canSee=0 -> revisar `canEntityBeSeen` 1.5.2 (rayo cabeza a casco).
  - si no sale nada -> la funcion `shouldAttackPlayer` ni se llama en Xbox; mirar AITask list del enderman.
- Solo 1.5.2 por ahora. Estado JSON: `buzon-xbox/estado/enderman-no-emputa.json`.

### 2.2 Libro con pluma: firmar atasca en Cancelar

- Fichero: `src/net/minecraft/src/GuiScreenBook.cpp` (o `GuiBook.cpp`) en 1.5.2.
- Sintoma: deja escribir, pero al dar Firmar solo deja Cancelar; no mueve el cursor a Firmar / no se puede confirmar.
- Mirar: handler del mando A/B en la subpantalla de firmar, foco del campo de titulo, `isSigning`,
  `drawStringCentered` del boton Firmar enabled, `buttonSign.enabled = book.getTitle().length() > 0`.
- Compara con el inventario Legacy que si funciona.
- Solo 1.5.2. Estado JSON: `buzon-xbox/estado/152-libros.json`.

### 2.3 Lluvia: optimizar y que el agua dure mas (splashes)

- Lluvia ya SE VE (bknscozcw), pero baja FPS y los splashes del agua duran poquito.
- Mirar:
  - `EntityRenderer::renderRainSnow`: radio de columna (10 default -> probar 6-7 en Xbox), particulas por tick.
  - `EntityRenderer::addRainParticles`: cantidad por tick (vanilla `rand.nextInt(16*16)`, probar divido 2 en Xbox).
  - `RenderGlobal::renderRainSplash` / donde se emitan los splashes en el suelo: duracion del particulo, alpha fade.
  - `WorldInfo::rainingStrength` fade in/out: ya es 0.01 por tick -> esta bien.
- OJO: si anades Config::isWeatherFast(), por defecto ON en Xbox/PS2 para no romper los 60fps de referencia de la
  1.5.2.
- Ambas versiones (probar en 1.5.2 primero, luego 1.2.5). Estado JSON: `buzon-xbox/estado/clima-no-llueve.json`.

### 2.4 Chat: doble B para cerrar + scroll Java + autocompletar comandos

- Fichero: `src/net/minecraft/src/GuiChat.cpp` (y `legacy/LegacyChatScreen` si existe).
- Doble B: contador de ticks; un B abre el log de chat, un segundo B dentro de 10 ticks cierra todo.
- Scroll: rueda del mando (stick derecho vertical) scrollea el log.
- Autocompletar comandos: al pulsar el boton X (o similar, confirmar con el usuario) con `/` escrito, pedir a
  `ServerCommandManager::getPossibleCommands(player, text)` y mostrar la lista debajo del input (como Java).
- Solo 1.5.2 por ahora. Estado JSON: `buzon-xbox/estado/chat-doble-b-autocompletar.json`.

---

## PRIORIDAD 3 — Features / pulido

### 3.1 Crafteo de consola: menu lateral de cohetes como LCE Wii U 1.13

- Referencia C++: `lce-wiiu-reborn/source/game/ui/FireworksMenu*.cpp` y `IUIScene_CraftingMenu.cpp`.
- En TU19 (`lce-tu19`) no existe porque los cohetes son de 1.11.1. Usar LCEReborn como base.
- Portar la UI del menu lateral de cohetes: estrella (recipe base), potencia (gunpowder 1/2/3), forma, color, efectos
  (titileo, rastro). Resultado = fuego artificial con la configuracion.
- Integrar en `XboxCraftingScreen.cpp` como entrada "Cohetes..." (grupo items).
- Solo 1.5.2. Estado JSON: `buzon-xbox/estado/lce-menu-cohetes.json`.

### 3.2 Skins: Halo y doctora Helsing salen sin brazos

- Fichero: `src/net/minecraft/src/RenderPlayer.cpp` y `ModelBiped.cpp` 1.5.2.
- Hipotesis: skin es 64x64 (nuevo formato con overlay de brazos) y el render solo pinta la capa base. Los brazos de la
  overlay (`bipedLeftArm2`/`bipedRightArm2`) no se pintan.
- Arreglar: activar la pasada de overlay para los brazos si la skin es 64x64 (comprobar height==64 en el PNG). Ver
  tambien el overlay del cuerpo si tiene el mismo problema.
- Pedir al usuario los PNG exactos antes si hace falta (dejar nota en el informe).
- Ambas versiones. Estado JSON: `buzon-xbox/estado/skins-sin-brazos.json`.

---

## PRIORIDAD 4 — Verificaciones (sin tocar codigo si funciona)

### 4.1 Marcador (scoreboard) 1.5.2

- Ya se "cerro" en commit 412dce9 (`port152-int`): `/scoreboard` + mensajes de muerte + flechas en llamas.
- Usuario no lo probo aun. Si tienes tiempo, abrir mundo, `/scoreboard objectives add kills playerKillCount Muertes` y
  confirmar que aparece a la derecha de la HUD. Si funciona, actualizar
  `buzon-xbox/estado/152-superplano-marcador.json` a "probado".

### 4.2 Encantar: Espinas y libros en la mesa

- Usuario pregunta "esto ya no esta?" — hay dos lecturas:
  a) Verificar que sigue activo en bknscozcw (commit 950da98 lo tenia).
  b) Si no esta, re-activar.
- Fichero: `EnchantmentHelper.cpp`, lista de encantamientos disponibles en la mesa.
- Estado JSON: `buzon-xbox/estado/152-encantar.json`.

---

## Como probar

- xemu rapido para iteraciones locales: `buzon-xbox\122-trabajo\xemu122.ps1 -Wt wt-agy-152` (para 1.5.2) y la variante
  equivalente para wt-opti30 (si no existe, usar el autopilot generico).
- Candado `BUILD.lock` activo mientras compilas o corres xemu.
- Para pruebas con la consola real del usuario no lances tu — se las deja Claude cuando este listo. Tu construye los
  XBE con `-DXBOX_DATA_DIR` correcto y deja la ruta final apuntada en el informe.

## Al terminar

- `buzon-xbox\135-INFORME-agy.md` con:
  - Que hiciste de cada prioridad, por numero.
  - Commits (hash + mensaje) por tema.
  - Que falto / que bloqueo encontraste.
  - Para cada prioridad terminada: actualiza el JSON correspondiente en `buzon-xbox\estado\` a `probado` o `en_marcha`
    con nota explicando como se prueba.
  - Si necesitas regla de firewall para el log UDP, no la crees solo: deja la peticion aqui y Claude pregunta al
    usuario.

## Señal de fin (literal, no la escribas en otros mensajes)

Cuando TODO esté terminado (o cuando te quedes sin cuota y dejes el traspaso), escribe en la terminal esta linea
EXACTA, sustituyendo <sha7> por el hash corto del ultimo commit tuyo:

    ENCARGO CIENTO TREINTA Y CINCO LISTO <sha7>

(Sin esa linea literal Claude no se entera.)

Buena suerte, pulga lunga.
