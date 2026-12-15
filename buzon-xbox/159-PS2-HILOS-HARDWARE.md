# 159 — PS2: hilos, IOP y aprovechamiento del hardware (03-12-2026)

Rama `port152-ps2`, worktree `wt-152-ps2`, HEAD `89a3a3cd`. Solo lectura de código; nada compilado ni tocado.
Rutas relativas a `wt-152-ps2\` salvo que se diga otra cosa. "No verificado" = lo dice un comentario o un
traspaso, pero no lo he podido comprobar en código o en el binario.

Corrección a un traspaso viejo: `146-TRASPASO-OPTIMIZAR-PS2.md` dice "64 MB totales". La PS2 de venta tiene
**32 MB** de RAM en la EE (64/128 MB son kits de desarrollo). Log real: `memory baseline heap=0x00b4c000
stack=0x01ffec50` (`158-debug-cuelgue-kbd.log`), o sea ~11,3 MB de ELF+bss y el resto (~20 MB) para el heap y la pila.

---

## 0. Cómo planifica la EE (lo que hay que tener en la cabeza)

- Kernel de la EE: **prioridad fija y sin reparto de tiempo**. Número más bajo = más prioridad (0 la más alta, 127
  la más baja). Un hilo corre solo mientras todos los de número más bajo están bloqueados (WaitSema,
  DelayThread, esperando una RPC del IOP...). Entre hilos de la misma prioridad no hay turnos: el que corre sigue
  hasta que se bloquea o llama a RotateThreadReadyQueue.
- Consecuencia: **un hilo que no se bloquea mata a todos los de número mayor**. Si un trabajador a prioridad 60
  hace 300 ms de cálculo (handshake TLS, inflate, PNG...), el hilo principal (96) y lwIP (88) no corren esos 300 ms:
  el juego se congela y el TCP se para.
- El hilo principal **espera el vsync dando vueltas** (`gsKit_vsync_wait`, `src/ps2/lwjgl/Display_ps2.cpp:795` y
  `:811`), no se bloquea. Por eso se le bajó a 96 (`src/ps2/system/Ps2Bootstrap.cpp:31-37`): para que los
  trabajadores con número menor le puedan quitar la CPU. Los hilos con número **mayor** que 96 solo corren cuando
  main está bloqueado en el IOP o en un DelayThread.
- El scratchpad (16 KB) **no forma parte del contexto del hilo**: solo el hilo principal lo usa
  (`src/ps2/system/Ps2Scratchpad.h:35-39`).

Escalera actual (de más a menos prioridad):

```
 32  música (Ps2MusicStream)                    Ps2ThreadPriority::kMusicStream
 48  kAssetIo                                   definido pero NADIE lo usa (grep: solo Ps2ThreadPriority.h:23)
 60  TODOS los std::thread (pthread de ps2sdk)  ¡por encima de main y de lwIP! (ver 1.9)
 64  login Microsoft (MicrosoftAuthFlow)        ¡por encima de lwIP!
 88  lwIP tcpip_thread (dentro de libps2ip)     según comentario, no verificado en binario
 92  red MP lectura/escritura + conexión        Ps2ThreadPriority::kNetwork
 94  init teclado/ratón USB                     DESACTIVADO (return)
 96  hilo principal                             Ps2ThreadPriority::kMain
100  init del mando                             one-shot
```

---

## 1. Mapa de hilos de la EE

### 1.1 Hilo principal
- Creado por el crt0 a prioridad 0; `Ps2Bootstrap.cpp:37` lo baja a 96 (`Ps2ThreadPriority.h:13`).
- Pila: 128 KB (`_stack_size`, `build/ps2-release/ps2_linkfile_gc.ld:114`, igual que el linkfile del SDK).
- Hace casi todo: bucle de juego y tick, **generación de mundo y carga de chunks síncronas** (en PS2 no hay hilo de
  generación: `src/platform/PlatformConfig.h:99-103` deja `PLATFORM_ASYNC_CHUNK_GENERATION` a 0 fuera de Wii/PC, y
  `src/platform/chunks/ChunkGenerationScheduler.cpp:68-74` solo arranca hilo con esa macro), mallado (greedy) y
  render, sondeo del mando (`src/ps2/input/Ps2PadRuntime.cpp:122-156`), efectos de sonido (audsrv), guardado en
  memory card (libmc), **ping de la lista de servidores** (`src/net/minecraft/src/ThreadPollServers.cpp:12-13`:
  en PS2 `run(server)` en línea, sin hilo), escaneo de recursos (`ThreadDownloadResources.cpp:66-87`, síncrono en
  consola).
- Comparte: candado IOP (`Ps2IopLock`), candado global de la libc (1.10), cola GS, datos de red vía las colas de
  `NetworkManager`.

### 1.2 Init del mando
- `src/ps2/input/Ps2PadRuntime.cpp:162-171`, prioridad **100**, pila 8 KB estática (`:34`).
- Una sola vez: `ensureRomModule(PADMAN)`, `padInit`, `padPortOpen` puertos 0 y 1, `ExitThread` (`:105-112`). Main
  espera con `DelayThread(1000)` en `waitUntilReady` (`:174-178`), por eso el hilo de 100 llega a correr.
- libpad hace RPC al IOP **sin** `Ps2IopLock` (ver 2.3). Después, el sondeo lo hace main con `padRead`, que lee el
  buffer que el IOP deja por DMA (no es RPC), pero `padSetMainMode` del puerto 2 (`:134`) sí es RPC y va desde main.

### 1.3 Init de teclado/ratón USB — DESACTIVADO
- `src/ps2/input/Ps2UsbInput.cpp:607-630`, prioridad `kMain - 2` = **94** (`:619`), pila 8 KB (`:33`).
- `initialize()` sale con `return;` en `:611` (cuelgue del arranque, ver 2.4). Si se activa: espera a
  `Ps2Assets::initComplete()` (`:570-571`), carga `ps2kbd.irx` y `ps2mouse.irx` (`:573-574`), `PS2KbdInit`,
  `PS2MouseInit` (`:576-597`). Comparte el candado IOP.

### 1.4 Música / streaming de audio
- `src/ps2/audio/Ps2MusicStream.cpp:658-671`, prioridad **32** (`:46`), pila 32 KB estática (`:47`, `:57`).
  `gp_reg = &_gp` (`:667`; antes `_gp` sin `&` daba un GP basura, historia en buzón 151).
- Lee el fichero `.pcm`/`.wav` (fio, bajo candado) y alimenta audsrv: sondea `audsrv_available()` cada 4 ms
  (`kRingPollDelayUs`, `:43`, bucle `:218-242`) y envía bloques de 2 KB (`:40`). Música = PCM 22 050 Hz estéreo
  (`:44-45`; `SoundManager_PS2.cpp:101-109` rechaza `.adp` para música).
- Comparte: **candado IOP** (cada `audsrv_*` y cada `fioRead` lo toma), flags `volatile` `s_stopRequested/s_active`
  con main (`:58-59`).

### 1.5 lwIP `tcpip_thread` (pila TCP/IP en la EE)
- Lo crea `ps2ipInit` dentro de libps2ip (`src/ps2/network/Ps2Network.cpp:159`), en builds normales
  (`NOT PS2_REMOTE_DEBUG`, `cmake/ps2.cmake:460-462`).
- Prioridad **0x58 = 88** según `Ps2ThreadPriority.h:10-12` (**no verificado** en el `.a`). Pila: desconocida.
- Cada trama Ethernet que sale va al IOP con `libnetman` (`NetManRpcNetIFXmit`, SIF RPC) **fuera del candado IOP**.
  Además `libnetman.a(rpc_server.o)` está enlazado (`build/ps2-release/OptiCraft.map:211`): la EE recibe las tramas
  del IOP con un servidor SIF RPC propio, dentro de la librería (hilo/prioridad sin verificar).
- Comparte: los sockets con todos los hilos de red; las estructuras de lwIP las protege lwIP.

### 1.6 Red multijugador: lectura y escritura
- `src/net/minecraft/src/NetworkManager.cpp:60-81`: dos `PlatformThread` a **92** (`kNetwork`).
  Pila de lectura 32 KB, o **64 KB** si el server es 1.12.2 (TLS + X.509 del login online, `:63-65`); escritura 32 KB.
- Lectura: `recv(..., MSG_DONTWAIT)` + `DelayThread(2000)` si no hay datos (`src/ps2/JavaNetwork_ps2.cpp:182-225`).
  Con 1.12.2 hace además, **en este hilo**: `uncompress` de cada paquete (`ProtocolTranslator340IO.cpp:228`),
  traducción del chunk y **re-compresión** de cada columna con `compress2(..., Z_BEST_SPEED)` (`:372-380`), y el
  descifrado AES-CFB8 si el server es online. Luego main vuelve a inflar la columna en el Packet51.
- Escritura: `send(..., MSG_DONTWAIT)` con `writeLock` (`JavaNetwork_ps2.cpp:228-279`); en 1.12.2 comprime los
  paquetes de salida a nivel 6 (`ProtocolTranslator340IO.cpp:673`).
- `NetworkManager::sleepThread` = `DelayThread(2000)` (`NetworkManager.cpp:592-600`).
- Comparte: colas de paquetes con main, el socket entre lectura/escritura, `errno` GLOBAL (ver 3.2).

### 1.7 Conexión a servidor
- `src/net/minecraft/src/ThreadConnectToServer.cpp:44-52`: `PlatformThread`, **92**, pila 32 KB. Hace DNS +
  `connect` con timeout (5 s) + login. Comparte la pantalla "Conectando" con main.

### 1.8 Login Microsoft
- `src/net/minecraft/src/MicrosoftAuthFlow.cpp:95`: `PlatformThread`, prioridad **64**, pila 64 KB.
- **Fallo pendiente (revisión 12 del 158)**: 64 está por encima de lwIP (88) y de main (96). Durante el handshake
  TLS + verificación X.509 (cálculo puro) congela el juego y frena el propio TCP que necesita. Debe ir a
  `Ps2ThreadPriority::kNetwork` o por debajo de main.

### 1.9 Todos los `std::thread` → prioridad 60, pila 32 KB (hallazgo nuevo)
En PS2 `std::thread` va a pthread-embedded (`libpthreadglue.a`, `libstdc++.a(thread.o)` llama a
`pthread_create`, `OptiCraft.map:1348`, `:1423`). Lo he desensamblado del SDK de la carpeta `psdevwindows`:
- `pte_osThreadGetDefaultPriority` devuelve **60**; Min = 60-32 = 28, Max = 60+32 = 92.
- `pte_osThreadCreate` crea el hilo EE con prioridad = Min − p + Max = **120 − p** → con la prioridad por defecto
  (60) el hilo EE queda a **60**.
- `pthread_create` usa pila `0x8000` = **32 KB** si no se le da tamaño.

Es decir: **cada `std::thread` corre por encima del hilo principal (96) y de lwIP (88)**, y por debajo solo de la
música. No hay forma de cambiarlo desde `std::thread` (no tiene atributos). Los que existen en PS2:

| Hilo | Dónde se crea | Qué hace |
|---|---|---|
| E/S de chunks (guardar regiones) | `ThreadedFileIOBase.cpp:9-14` (constructor de un **global estático**: arranca antes de `main`) | Despierta cada 25 ms (`:34`); escribe regiones (`AnvilChunkLoader.cpp:780-800`, mide "slow region write") |
| Página Modrinth + verificador | `texdl/GuiTexturePackDownload.cpp:650` | JSON (hasta `kMaxJsonBytes` = 512 KB, `:65`), iconos; en PS2 el verificador va en línea, 1 trabajador (`:855-857`) |
| Versiones del pack | `GuiTexturePackDownload.cpp:1084` | HTTPS + JSON |
| Descarga del pack | `GuiTexturePackDownload.cpp:1136` | HTTPS en streaming a disco + conversión |
| Búsqueda de skins | `skin/GuiSearchSkin.cpp:468` | HTTP/HTTPS, máx. 64 KB, 8 s (`:61-62`) |
| Skin por jugador (MP) | `ThreadDownloadImage.cpp:30-37` (solo Wii va en línea) | En PS2 `readUrl` es un stub que devuelve false (`JavaNetwork_ps2.cpp:795`), sale enseguida |

Riesgos: (a) cálculo largo a 60 = juego y TCP congelados (handshake TLS, inflate, PNG, conversión a `.pak`);
(b) 32 KB de pila para mbedTLS + buffers HTTP (revisión 9 del 158, sin medir).
No aplican en PS2: `ThreadPollServers` (en línea), `ThreadDownloadResources` (síncrono), el hilo de "has paid"
(`Minecraft.cpp:1885`, macro apagada en consola), el `closeThread` de `NetworkManager.cpp:493-508` (excluido en PS2).

### 1.10 Lo que NO es un hilo pero se comparte entre hilos
- **netlog UDP**: `ps2NetLogSend` se llama desde cualquier hilo; `s_inSend` es un `bool` normal, sin atómico ni
  candado (`src/ps2/system/Ps2NetLog.cpp:35`, `:87-105`). Dos hilos pueden hacer `sendto` a la vez sobre el mismo
  socket UDP. Solo en builds con `PS2_NETLOG_HOST`.
- **libc (newlib)**: todos los candados de newlib (malloc, stdio, etc.) son **un solo semáforo recursivo global**
  (`src/ps2/system/Ps2LibcLocks.cpp:36-56` y los `__retarget_lock_*`/`__malloc_lock` de `:132-200`). Un `malloc`
  en un hilo espera a un `printf`/`fwrite` de otro.
- **debug.log**: cada línea se escribe con fio → toma el **candado IOP**. Si un hilo se cuelga DENTRO de una
  llamada envuelta, el debug.log también se para (ver 2.4). El UDP del netlog en builds normales no pasa por ese
  candado (lwIP en la EE + libnetman).

---

## 2. IOP: módulos, clientes SIF RPC y `Ps2IopLock`

### 2.1 Módulos IRX que se cargan y desde dónde
- **ROM** (`SifLoadModule`, `src/ps2/system/Ps2Iop.cpp:15-25`, `:37-42`): `rom0:SIO2MAN` (`:67`, al arrancar),
  `rom0:PADMAN` (`Ps2PadRuntime.cpp:106`), `rom0:MCMAN` y `rom0:MCSERV` (`src/ps2/storage/save/Ps2MemoryCard.cpp:57-58`),
  `rom0:LIBSD` (`src/platform/audio/SoundManager_PS2.cpp:395`).
- **Metidos en el ELF con `.incbin`** (`src/ps2/system/Ps2UsbDrivers.cpp:25-43`; rutas del SDK fijadas en
  `cmake/ps2.cmake:290-300`): `iomanX`, `fileXio`, `usbd`, `bdm`, `bdmfs_fatfs`, `usbmass_bd`. Solo se cargan si
  se arrancó desde `mass:` y `mass:` no responde (OPL reinició el IOP) (`Ps2UsbDrivers.cpp:78-110`).
- **Desde `data/irx`** con `Ps2IrxLoader::load` (`src/ps2/system/Ps2IrxLoader.cpp:21-120`, lee el fichero y hace
  `SifExecModuleBuffer`):
  - `audsrv.irx` (`SoundManager_PS2.cpp:396`; empaquetado en `cmake/ps2.cmake:615-630`).
  - Red normal: `ps2dev9`, `netman`, `smap` (`Ps2Network.cpp:61-77`; `cmake/ps2.cmake:637-660`). Con
    `PS2_REMOTE_DEBUG` solo `ps2ips` (`Ps2Network.cpp:90`), porque ps2link ya tiene su pila en el IOP.
  - USB HID: `usbd`, `ps2kbd`, `ps2mouse` (`cmake/ps2.cmake:662-677`; `Ps2UsbInput.cpp:555-574`) — sin usar ahora.
- Ojo: `Ps2IrxLoader` prueba rutas `host:` y `cdrom0:` (`Ps2IrxLoader.cpp:64-77`) si no encuentra el módulo en
  `data/`. En consola sin ps2link o sin disco esas rutas pueden dejar la RPC colgada (el propio
  `Ps2Bootstrap.cpp:74-78` cuenta que algunos drivers de CD/DVD no devuelven error y cuelgan la RPC).

### 2.2 Clientes SIF RPC del lado EE
fio (`_fio_cd`, todo el acceso a ficheros de newlib/libcglue), audsrv, libmc, libpad, libkbd/libmouse, loadfile
(`SifLoadModule`, `SifExecModuleBuffer`, `SifLoadStartModule`), libnetman (cliente + servidor), libps2ips (solo
REMOTE_DEBUG). No se enlaza el cliente EE de fileXio (`cmake/ps2.cmake:453-464`: no hay `fileXio` en la lista):
el juego usa fio, que iomanX engancha.

### 2.3 Qué pasa por `Ps2IopLock` y qué NO
`Ps2IopLock` = un semáforo recursivo (`src/ps2/system/Ps2IopLock.cpp:25-70`) metido con `-Wl,--wrap=<función>`
(`cmake/ps2.cmake:486-507`), así también lo usan las llamadas de dentro de libcglue.

**Envuelto** (`Ps2IopLock.cpp:83-182`):
- fio: Open/Close/Read/Write/Lseek/Ioctl/Dopen/Dclose/Dread/Getstat/Remove/Mkdir/Rmdir (`:83-95`).
- audsrv: play_audio, available, queued, set_format, stop_audio, set_volume, load_adpcm, ch_play_adpcm,
  adpcm_set_volume_and_pan, free_adpcm, is_adpcm_playing (`:97-107`).
- `ps2ipc_*` (`:120-134`) — **solo existen con `PS2_REMOTE_DEBUG`** (libps2ips). En `ps2-release` el wrap no
  envuelve nada de red.
- libmc: todo menos `mcSync` (`:142-158`).
- libkbd / libmouse (`:165-177`), `SifExecModuleBuffer`, `SifLoadStartModule` (`:179-182`).

**NO envuelto**, y por qué:
- `mcSync` — a propósito (`Ps2IopLock.cpp:136-141`): cada `mc*` solo envía la petición (NOWAIT) y `mcSync` sondea;
  envolverlo tendría el candado 1,5 s mientras se escribe la tarjeta y la música se quedaría sin datos.
- **libnetman en builds normales** (`NetManRpcNetIFXmit`, `NetManRpcIoctl`, que hacen `sceSifCallRpc`): lo llama el
  hilo `tcpip_thread` de lwIP con cada trama. Sospechoso nº 1 del cuelgue MP 1.12.2 (`157-PLAN-agy.md` §3.2). Antes
  de envolverlo hay que confirmar que nunca se llama desde una interrupción (si se llamara desde una ISR, un
  `WaitSema` dentro colgaría seguro).
- libpad (`padInit`, `padPortOpen`, `padSetMainMode`, `padInfoMode`): `Ps2PadRuntime.cpp:88-107`, `:134`.
  Riesgo bajo (al arrancar, y al enchufar el mando 2), pero es el mismo tipo de choque.
- `SifLoadModule` (`Ps2Iop.cpp:39`, `SoundManager_PS2.cpp:395`): solo se envuelven `SifLoadStartModule` y
  `SifExecModuleBuffer`. Se usa en el arranque y desde el hilo del mando (PADMAN).
- `audsrv_init`, `audsrv_adpcm_init`, `audsrv_quit` (`SoundManager_PS2.cpp:398`, `:406`, `:457-458`): solo al
  arrancar o salir.
- `sbv_patch_enable_lmb` / `sbv_patch_disable_prefix_check` (`Ps2IrxLoader.cpp:23-24`, `Ps2UsbDrivers.cpp:90-91`):
  escriben en la memoria del IOP; sin verificar si van por RPC o por DMA SIF.

### 2.4 Por qué existe el candado (historia, buzón 151/152/158)
1. **Música + escaneo** (02-12, `bb674b5f`): el hilo de música (fio + audsrv cada pocos ms) y main (fio
   dopen/dread del escaneo) hablando con el IOP a la vez: consola congelada (wLaunchELF/OPL) o
   `TLB load BadVAddr 0x10` en `_request_end` sobre `_fio_cd` con paquete NULL (ps2link). fio y audsrv tienen cada uno
   su candado, pero no entre ellos. PCSX2 nunca lo reproduce.
2. **Cuelgue al volver de la pausa** (03-12, `cd8ccf99`): el guardado escribía `mc1:` 1,5 s con libmc fuera del
   candado mientras la música seguía con fio/audsrv. Se envolvió libmc menos `mcSync`.
3. **Teclado USB** (03-12, `158-debug-cuelgue-kbd.log`): OPL reinicia el IOP → se carga nuestro `usbd` embebido →
   `load irx/ps2kbd.irx -> result=36, mod_res=0` y ahí acaba el log. La siguiente línea del código es cargar
   `ps2mouse.irx` (`Ps2UsbInput.cpp:574`), que no llega a salir. Como **la carga de IRX y el debug.log usan el mismo
   candado**, un cuelgue dentro de `SifExecModuleBuffer` (o en el `PS2KbdInit`, que también va envuelto) para
   también el log: por eso "se corta". Sospechas (158 punto 10): `ps2kbd/ps2mouse.irx` de `data/irx` no casan con
   el `usbd` embebido; rutas `host:`/`cdrom0:` del cargador; RPC de kbd/mouse. Para diagnosticar, usar el netlog
   UDP, que no necesita el candado. Mientras tanto, `Ps2UsbInput::initialize()` está apagado (`:609-611`).

---

## 3. Problemas conocidos y sus causas

### 3.1 Ping de la lista de servidores en el hilo principal
- En PS2 el ping va en línea en main (`ThreadPollServers.cpp:12-13`). Un `connect` de lwIP bloqueante a un host
  que tira el SYN tardaba ~20 s por intento, 3 intentos → congelado.
- Arreglado en **`23336aa8`**: `connect` no bloqueante + `select` con límite (`JavaNetwork_ps2.cpp:307-370`), 1,5 s
  para el ping y un solo reintento (`ThreadPollServers.cpp:34-40`).
- Queda:
  - El DNS (`gethostbyname`, no reentrante y sin límite de tiempo propio) sigue en main dentro de
    `Ps2Socket::connect` (`JavaNetwork_ps2.cpp:143-150`).
  - La primera vez que se usa la red, `Ps2Network::initialize()` duerme **3 s (IP fija) o 10 s (DHCP)** con el
    candado de init cogido (`Ps2Network.cpp:252`, `:265-271`). Si lo primero que usa la red es el ping, ese sueño
    cae en main. Con netlog lo paga el arranque (`Ps2NetLog.cpp:46`).
  - `ps2TcpConnect` (HTTPS: descargas, skins, login) sigue con `connect` bloqueante e ignora el timeout
    (`JavaNetwork_ps2.cpp:630-679`, en concreto `:672`). Es la revisión 4 del 158, pendiente.

### 3.2 `errno` no es por hilo (confirmado)
- No es un "puede": `src/ps2/system/Ps2AlignedErrno.c:7-9` define **un único `int errno` global** (alineado a 16
  para que no falle el acceso de 32 bits). Todos los hilos lo comparten.
- `89a3a3cd` añadió en HTTPS una segunda opinión con `SO_ERROR` antes de dar el socket por roto
  (`ps2SocketWouldBlock`, `JavaNetwork_ps2.cpp:681-695`).
- **Siguen fiándose de `errno`**: la lectura del MP (`JavaNetwork_ps2.cpp:215`), la escritura del MP (`:270`) y
  `connectWithTimeout` (`:321-366`). Con la música, las descargas o el netlog tocando `errno` a la vez, un
  `EAGAIN` puede leerse como otro código y cortar la conexión MP "sin motivo".

### 3.3 Descargas que se cortan a 32 KB
- Observado 03-12: una descarga Modrinth se paró a 32 KB sin motivo en el log.
- Causa sin confirmar. `89a3a3cd` deja ahora en el log el código de `mbedtls_ssl_read` y el motivo (cierre, timeout,
  error de socket) (`src/platform/net/ConsoleTls.cpp`, rama `ret < 0`). Hipótesis: el `errno` global de 3.2. Dato
  para comprobar: 32 KB = 2 registros TLS de 16 KB (`cmake/mbedtls/mbedtls_config_console.h:83`).
- Agravante: esos hilos son `std::thread` a 60 (1.9), y `ps2TcpConnect` sigue bloqueante.

### 3.4 Cuelgue en MP 1.12.2 a los ~20 s
Llega a "login success" / "join game" y a los ~21 s se para (152 pendiente 1 y 5). Hipótesis por orden:
1. **libnetman sin candado** (2.3): a partir del login empieza el chorro de datos; `tcpip_thread` hace
   `NetManRpcNetIFXmit` (ACKs) mientras la música hace fio/audsrv → el mismo choque de clientes SIF de 2.4.
   Cuadra con el patrón "va bien hasta que hay tráfico + música".
2. **Hambre de CPU y RAM**: el hilo de lectura (92, por encima de main) infla, traduce y **vuelve a comprimir**
   cada columna (`ProtocolTranslator340IO.cpp:228`, `:372-380`), y main la infla otra vez. Al entrar, el server
   manda cientos de columnas de golpe: main puede pasar segundos sin CPU, y los paquetes se acumulan en 32 MB.
   Tendría que verse como congelación con el log todavía vivo, o como fallo de memoria.
3. `errno` global (3.2) → daría una desconexión, no un cuelgue; puede ser parte del cuadro.
4. Con netlog: la carrera de `s_inSend` (1.10).
Para la próxima prueba: netlog UDP (sobrevive al candado), KB libres cada segundo, y desactivar la música en una
prueba (si con `music:0` no se cuelga, es la 1).

### 3.5 Otros pendientes vistos en el código
- Login MS a prioridad 64 (1.8).
- Pila de 32 KB en los `std::thread` que hacen TLS (1.9).
- `kMaxJsonBytes` sigue en 512 KB en PS2 (`GuiTexturePackDownload.cpp:65`); el plan 157 §5.3.3 decía 256 KB.

---

## 4. ¿Estamos aprovechando todo el hardware?

Resumen honesto: **el render del terreno opaco sí aprovecha VU0/VU1/DMA, y el scratchpad se usa a medias. El
resto está en gran parte sin usar** (IPU, MMI, DMA del scratchpad, tiempo libre de la EE durante el vsync), y hay
dos cuellos que no son del hardware sino de cómo lo usamos: la EE esperando al GS y el vsync en un bucle, y los
hilos con prioridades cruzadas.

### 4.1 EE (R5900 a 294,912 MHz, 2 pipelines, MMI de 128 bits, FPU solo simple)
- **Uso actual**: todo el juego y la lógica del mundo; `-O2`, con los parámetros de caché correctos (16 KB I$,
  8 KB D$, sin L2) (`cmake/ps2.cmake:305-361`); `-O3` descartado sin medir por el I$ de 16 KB (`:336-337`). La FPU
  **no hace double**: los double se emulan por software. Por eso `Ps2WorldTuning.h:192-275` pasa a float física,
  IA, fluidos y colisiones, y la generación del mundo sigue en double (semillas; nunca `/fp:fast`).
- **MMI**: no se usa. En `src/ps2` no aparece ni una instrucción MMI (`pmul*`, `padd*`, `pext*`, `ppac*`,
  `pcpyld`...), y GCC casi nunca las genera solo.
- **Tiempo perdido**: el vsync en bucle (`Display_ps2.cpp:795`, `:811`) y la espera a que el GS vacíe la cola
  (`gsKit_queue_exec` + `dmaKit_wait_fast`, `Ps2GsQueue.h:10-14`; `Display_ps2.cpp:757`). Objetivo 30 fps
  (`Ps2CoreTuning.h:143`): cada fotograma con margen se lo come un bucle.
- **Oportunidades**:
  1. Vsync por interrupción (`AddIntcHandler(INTC_VBLANK_S)` + `iSignalSema`, y main en `WaitSema`) en vez del
     bucle. Main se bloquea de verdad y un trabajador **por debajo de main** (97+) puede usar ese tiempo para
     mallar o prelectura de chunks. Ganancia: todo el tiempo de vsync de cada frame (ya se mide con
     `mandatoryVsync*`/`pacingVsync*`, `Display_ps2.cpp:791-822`, con `MC_LOG_LEVEL>=2`). Coste: medio. Hay que
     revisar el comentario de `Ps2Bootstrap.cpp:31-36` y la regla del scratchpad, que solo puede usar main.
  2. 1.12.2: no volver a comprimir la columna en el hilo de red para que main la infle otra vez. Pasar la columna
     traducida sin comprimir a un Packet51 interno. Ganancia: el coste de un deflate + un inflate por columna.
     Coste: bajo-medio, solo afecta al traductor.
  3. MMI en bucles enteros calientes (comparar caras en el greedy, empaquetar color/luz). Ganancia: media en el
     mallado. Coste: ensamblador en línea, difícil de mantener.
- **Prioridad**: ALTA para 1 y 2. BAJA para MMI hasta tener un perfil que lo pida.

### 4.2 VU0 (macro y micro)
- **Uso actual: sí, en los dos modos.**
  - Macro (COP2 en línea): descarte por clusters y matrices (`src/ps2/render/Ps2Vu0Math.h:82-133`, `lqc2/vmul*`;
    `PS2_VU0_CLUSTER_CULL 1` en `tuning/Ps2MeshTuning.h`), `Ps2ClipGuard.h`, `Ps2MatrixStack.cpp`. El camino de
    dibujo que no usa VU1 (`Ps2Vu0Draw3D.cpp`, 1105 líneas) usa VU0 en macro.
  - Micro: finalizador del mallado (`src/ps2/vu0/Ps2Vu0MeshFinalize.vsm`, 76 líneas), enviado por DMA VIF0 y
    asíncrono (`Ps2Vu0MeshFinalize.cpp:241-312`). Se apaga solo si algo falla (`:85-101`). Opción
    `PS2_ENABLE_VU0_MESH_FINALIZE` ON (`cmake/ps2.cmake:48`).
- **Oportunidad**: llevar a VU0 micro más trabajo numérico del mallado (luz suave por vértice, conversión de
  color, que hoy sigue en la EE), o la transformación de los modelos de entidades. Ganancia: media. Coste: medio.
- **Prioridad**: MEDIA-BAJA. Antes, lo de VU1 (4.3).

### 4.3 VU1 (¿lo usa el terreno?)
- **Uso actual: solo el terreno opaco "fácil".** `PS2_ENABLE_VU1_TERRAIN` ON (`cmake/ps2.cmake:47`),
  `PS2_DIRECT_VU1_TERRAIN 1` (`tuning/Ps2MeshTuning.h:53`), microprograma `src/ps2/vu1/Ps2Vu1Terrain.vsm` (853 líneas),
  datos de malla persistentes enviados por DMA con etiquetas **REF** sin copiar (`Ps2Vu1TerrainPackets.cpp:385-527`),
  estado del pase por PATH2 (`:322-327`). Una sección va por VU1 solo si (`Ps2TerrainSectionDraw.cpp:92-96`):
  pase opaco, empaquetada, quads, con textura, sin normales. Además el pase entero exige
  (`Ps2Vu1TerrainRuntime.cpp:66-70`): **atlas de 256x256**, sin luz por vértice (`lightVertex`) y sin `forceNearZ`.
  - Las secciones **recortadas por el borde de la pantalla no van por VU1**: `PS2_VU1_CLIPPED_PARTIALS 0` y la sonda
    a 0 (`Ps2MeshTuning.h:145`, `:154`), porque la prueba dejó huecos de profundidad. Van por la EE/VU0.
  - El agua y lo translúcido, entidades, partículas y HUD: EE + VU0 + gsKit (PATH3).
  - Si una transferencia VIF1 pasa de 300 ms, VU1 se apaga para toda la sesión (`Ps2Vu1DmaQueue.cpp:24-30`,
    `Ps2Vu1Path1.cpp:55-79`).
  - Cada dibujo por VU0/gsKit vacía primero lo que hay en PATH1 (`Ps2TerrainSectionDraw.cpp:109-113`): VU1 y la EE
    se esperan, no trabajan en paralelo.
- **Lo primero, antes de optimizar**: mirar en el debug.log la línea `[PS2] direct VU1 terrain: <motivo>`
  (`Ps2Vu1TerrainRuntime.cpp:73-94`). Si dice `off: terrain atlas is not 256x256`, VU1 **no se está usando nada**:
  pasa con cualquier pack que no sea de 16x. **Falta comprobar el tamaño del atlas de la 1.5.2 en vanilla**; no lo
  he podido confirmar sin ejecutar.
- **Oportunidades**, por orden:
  1. Aceptar atlas de otros tamaños (512, 1024): parametrizar la escala de UV en el microprograma.
  2. Terminar el recorte en VU1 (`PS2_VU1_CLIPPED_PARTIALS`), para que las secciones del borde no caigan a la EE.
  3. Pase translúcido (agua) por VU1.
  4. Menos vaciados de PATH1: agrupar todas las secciones VU1 antes de las de VU0.
- **Ganancia**: la más grande del documento. Transformar, recortar y empaquetar vértices en la EE es lo que más
  cuesta del render, y VU1 lo hace en paralelo. Sin un perfil no hay cifra: activar `PS2_OPTIMIZATION_VALIDATION`
  (`cmake/ps2.cmake:58`) para contar secciones VU1 frente a VU0.
- **Coste/riesgo**: ensamblador VU, huecos en el terreno si el recorte falla, y hay que probarlo en consola.
- **Prioridad**: ALTA.

### 4.4 GIF y PATH1/2/3
- **Uso actual**: PATH1 (XGKICK de VU1) para el terreno opaco, PATH2 (VIF1 DIRECT) para el estado GS del pase VU1,
  PATH3 (DMA GIF de gsKit) para todo lo demás y para subir texturas.
- **Problema**: `gsKit_queue_exec` es síncrono: la EE espera a que la DMA acabe (`Ps2GsQueue.h:10-14`), y cuando la
  cola se llena a mitad de frame se vacía también síncronamente (`ps2_gs_queue_guard`). La EE y el GS van por
  turnos, no a la vez.
- **Oportunidad**: dos colas que se alternan (la EE construye el frame N+1 mientras la DMA manda el N). Ganancia:
  media-alta si el tiempo de `queueExec` es grande (se mide en `Display_ps2.cpp:752-763`). Coste: medio, hay que
  conocer bien la gestión de colas de gsKit (no la he revisado). **Prioridad**: MEDIA, después de medir.

### 4.5 DMA
- **Uso actual**: VIF0 (finalizador VU0), VIF1 (terreno VU1), GIF (gsKit), SIF (IOP). **Sin usar**: toSPR/fromSPR
  (el scratchpad se usa solo con la CPU, `Ps2Scratchpad.h:26-33`) y los canales del IPU.
- **Oportunidad**: ver 4.6 y 4.7. **Prioridad**: según esos dos.

### 4.6 Scratchpad (16 KB)
- **Uso actual: sí, ~15 KB.** Los buffers de paquetes GIF de `Ps2Vu0Draw3D`: tira 6 KB en 0x0000, triángulos
  9 KB en 0x1800, 1 KB libre (`Ps2Scratchpad.h:57-77`; lo usa `Ps2Vu0DrawSupport.cpp:12`, `:131`, `:143`). Solo
  main, solo con la CPU, interruptor `PS2_ENABLE_SCRATCHPAD` (`:44-51`).
- **Oportunidad**: el uso clásico (construir el paquete en SPR y mandarlo por DMA fromSPR mientras se rellena la
  otra mitad), o copiar la sección del chunk al SPR para el greedy (16x16x16 = 4 KB de IDs en byte). Ganancia: media
  en mallado y dibujo por VU0. Coste: medio, hay que repartir los 16 KB y poner el bit SPR en MADR.
  **Prioridad**: MEDIA-BAJA.

### 4.7 IPU (descompresión de vídeo/imágenes)
- **Uso actual: ninguno** (en `src/ps2` no aparece "ipu"). Las texturas son PNG decodificados en la EE
  (`src/ps2/render/PngLoader_ps2.cpp`) y pasadas a PSMT8 con paleta CT16 (`Ps2Texture.cpp:63-67`).
- **Oportunidad**: vídeo (intro) o texturas grandes como I-frames MPEG con conversión de color en el IPU. Solo
  acelera cargas (cambio de pack, menús), no el frame del juego, y obliga a reconvertir los assets.
  **Prioridad**: BAJA.

### 4.8 IOP (R3000A a 36,864 MHz, 2 MB)
- **Uso actual**: drivers (pad, MC, USB/FAT, DEV9/SMAP/NETMAN), audsrv (mezcla y remuestreo del PCM de la música y
  reproducción de las ADPCM). La pila TCP/IP NO está en el IOP en builds normales (lwIP va en la EE). No hay código
  nuestro en el IOP.
- **Oportunidades**:
  1. **Música en `.adp`** (ADPCM) en vez de `.pcm`: el PCM 22 050 Hz estéreo son 88 KB/s leídos del USB y pasados
     por SIF; la ADPCM son ~25 KB/s (3,5 veces menos), con menos tiempo de candado IOP. Se rechazó porque "colgaba
     la consola" (`SoundManager_PS2.cpp:101-109`), pero ese cuelgue era el choque de RPC que arregló `bb674b5f`
     (buzón 151). Hay que volver a probarlo. El decodificador en la EE ya existe (`Ps2AdpcmStreamDecoder`) y cuesta
     poco. Ganancia: menos tráfico IOP/USB y menos choques con chunks y red. Coste: bajo (reconvertir la música y
     una prueba en consola).
  2. Sondear audsrv menos a menudo: hoy es una RPC con candado cada 4 ms (`Ps2MusicStream.cpp:43`, unas 250 por
     segundo). Ganancia: baja-media. Coste: bajo, con riesgo de cortes de audio.
  3. Lecturas de chunk asíncronas en el IOP (fileXio en modo NOWAIT): hoy no está enlazado el cliente EE de
     fileXio. Coste: medio. Ganancia: quita las paradas de E/S de main al cargar chunks.
  4. Mover lwIP al IOP (`ps2ip-nm` + `ps2ips`, como en REMOTE_DEBUG): libera la EE del TCP, pero cada socket pasa a
     ser una RPC con candado. **No** lo recomiendo ahora.
- **Prioridad**: MEDIA para la 1; el resto BAJA.

### 4.9 SPU2 (2 MB de RAM de sonido, 48 voces, ADPCM por hardware)
- **Uso actual**: los efectos de sonido son `.adp` subidos a la RAM del SPU2 (`audsrv_load_adpcm`,
  `SoundManager_PS2.cpp:283`). Los decodifica el SPU2, no la EE (`:106-107`). La música y los discos van como PCM
  por el anillo de audsrv (`:593-594`).
- No he encontrado presupuesto ni desalojo de la RAM del SPU2 (no hay "budget/evict" en `SoundManager_PS2.cpp`):
  **no sé cuánto de los 2 MB se usa**. Si se llena, `audsrv_load_adpcm` falla y solo queda en el log (`:294`).
- **Oportunidad**: contar los bytes subidos (log al cargar), desalojar los menos usados, y quizá la reverb del
  SPU2. Ganancia: baja (estabilidad). **Prioridad**: BAJA.

### 4.10 GS (4 MB de VRAM, relleno)
- **Uso actual**: framebuffer CT16 + Z16, doble buffer, 640x448 entrelazado por campo o 480p
  (`Ps2Graphics.cpp:69-85`). Ocupan **1680 KB** en 480i y **1920 KB** en 480p (`textures from ... KB` del log), y
  quedan ~2,4 / ~2,2 MB para texturas. PSMT8 a la mitad (`cmake/ps2.cmake:55`). Desalojo LRU cuando la VRAM se
  llena (buzón 151, `Ps2Texture.cpp`). Cada desalojo obliga a resubir la textura por PATH3.
- **Relleno**: no tengo medidas. A 640x448 y 30 fps no parece el cuello (la EE lo es), salvo con mucho translúcido
  superpuesto (agua, nubes, partículas).
- **Oportunidad**: renderizar por campos a 640x224 en 480i. Libera ~840 KB de VRAM y rellena la mitad, a cambio de
  menos resolución vertical (y no casa bien con los 30 fps). Mejor primero contar cuántas resubidas LRU hay por
  frame. **Prioridad**: BAJA-MEDIA (solo si la VRAM sigue dando cuadrados blancos o resubidas).

### 4.11 Lo mejor, en orden (resumen de 4)
1. **VU1**: confirmar en el log que está activo; atlas que no sean 256; recorte en VU1; agua por VU1. (ALTA)
2. **No tirar la EE**: vsync por interrupción en vez del bucle, y un hilo de trabajo por debajo de main que use ese
   tiempo. Luego, que la EE y el GS trabajen a la vez con dos colas. (ALTA/MEDIA)
3. **1.12.2**: quitar el deflate+inflate de cada columna en la EE, y que el hilo de red no deje sin CPU a main.
   (ALTA si se quiere el MP 1.12.2)
4. **Música ADPCM**: 3,5 veces menos tráfico USB/SIF y menos tiempo de candado IOP. (MEDIA, barato)
5. **Scratchpad por DMA** en mallado y dibujo por VU0. (MEDIA-BAJA)
Lo que no ayuda al frame: IPU, mover lwIP al IOP, MMI sin un perfil que lo pida.

---

## 5. Reglas para quien toque la PS2 (agy y Claude)

1. **Prioridades**: usar siempre `PlatformThread` con una constante de `Ps2ThreadPriority.h`, nunca `std::thread`
   (va a 60, por encima de main y de lwIP, ver 1.9) ni un número suelto (el 64 del login MS está mal). Lo que
   calcule mucho, a 92 como mucho, y que se bloquee a menudo (DelayThread). Nada por encima de 88 que pueda
   calcular más de unos ms. Si hace falta un hilo nuevo, añadir su constante y su porqué a `Ps2ThreadPriority.h`.
2. **`gp_reg = &_gp`** en todo `ee_thread_t` (con `&`). Pila suficiente para lo que haga: TLS ≥ 64 KB.
3. **Candado IOP**: toda RPC nueva al IOP (librería nueva, IRX nuevo, cliente nuevo) se añade a `Ps2IopLock.cpp` **y**
   a la lista `--wrap` de `cmake/ps2.cmake:488-507`. Nada de sondear dentro del candado (por eso `mcSync` va fuera).
   No llamar a libc/log desde dentro de una función envuelta (el orden es libc → IOP, nunca al revés). Un cuelgue
   dentro del candado también para el debug.log: para diagnosticarlo, netlog UDP.
4. **Probar en consola real** todo lo que toque IOP, hilos o red. PCSX2 no reproduce los choques de RPC, ni
   DEV9/SMAP, ni la caché de la EE.
5. **Red**: nunca un `recv`/`send` bloqueante; siempre `MSG_DONTWAIT` + `DelayThread(2000)` + plazo; nunca
   `shutdown()` (`JavaNetwork_ps2.cpp:219-222`, `:294-300`). `connect` siempre con límite (no bloqueante + `select`,
   como `connectWithTimeout`, `:307-370`). DNS con `gethostbyname_r`. Antes de dar un socket por roto, mirar
   `SO_ERROR`: `errno` es global (3.2).
6. **No bloquear el hilo principal**: nada de red, DNS, `join` de un hilo de red, `Ps2Network::initialize()` ni
   E/S larga en main. Si hace falta, un hilo con su prioridad y un flag de cancelación. El ping de servidores en
   main es una excepción heredada: no ampliarla.
7. **Mallado y render por bloque**: nada de `strcmp`, llamadas virtuales ni búsquedas en mapas por bloque o por cara
   en el greedy/mallado. Todo lo que dependa del ID del bloque, en la tabla `Ps2BlockRenderInfo`, que se calcula
   una vez (`src/ps2/render/Ps2BlockRenderInfo.cpp:30-70`; ejemplo: `62d4dda3` quitó un virtual + `strcmp` por
   bloque). Si una opción cambia el pase de un bloque, `ps2InvalidateBlockRenderInfo()`.
8. **Scratchpad**: solo con el mapa de `Ps2Scratchpad.h`, solo main y solo con la CPU, salvo que se monte la DMA
   con el bit SPR.
9. **Floats**: nunca `/fp:fast` ni `-ffast-math` ni `-fsingle-precision-constant` (`cmake/ps2.cmake:328-337`). Pasar
   a float solo lo que no cambie el terreno de una semilla.
10. **`#if PLATFORM_PS2`, con valor**: `PLATFORM_PS2` vale 0 o 1 (`src/platform/PlatformConfig.h:26-28`), así que
    `#ifdef PLATFORM_PS2` es verdadero también en Xbox y PC. Usar `#if PLATFORM_PS2`; `#ifdef PS2_PLATFORM` es el
    otro estilo válido (macro que solo existe en PS2). Nada de `#if defined(PLATFORM_PS2)`.
11. **Una compilación a la vez**: antes de compilar o abrir PCSX2/xemu, coger `buzon-xbox\BUILD.lock` y soltarlo al
    acabar (Claude, agy, OpenCode).
12. **Medir**: KB libres y fps antes y después de cada cambio, un cambio de render o de física por commit, y
    contra los 30 fps de `PS2_TARGET_FPS`. Con `PS2_NETLOG_HOST` el nivel de log sube solo a 1
    (`cmake/ps2.cmake:363-369`).
13. **Commits**: en `wt-152-ps2` solo `git add <fichero>` (agy puede tener trabajo a medias).
