# Plan Fase A (Encargo 157) — TLS común Xbox/PS2, descargas (Modrinth/skins) y Login Microsoft

Fecha: 03-12-2026
Rama destino: `port152-ps2` (`wt-152-ps2`, HEAD `62d4dda3`)
Referencia origen: `OptiCraftHeritageEdition` (`erluza/main`)
Alcance Fase A: **solo diseño y auditoría, cero cambios de código**.

---

## 1. Transporte HTTPS: UNA capa común Xbox / PS2 (sin romper Xbox)

### 1.1 Situación actual
- **Xbox**: ya compila `external/mbedtls` (**Mbed TLS 3.6.2**, 108 `.c`) con nuestra configuración mínima `src/xbox/system/mbedtls_config.h` (TLS 1.2 cliente, `AES_ROM_TABLES`, `IN=16 KB`, `OUT=4 KB`, sin TLS 1.3 ni DTLS ni servidor ni PSA storage). Sobre ella corre `XboxTls.{h,cpp}` (`open/send/recv/close/shutdown`) y el cliente HTTP/1.1 completo en `JavaNetworkXbox.cpp` (`httpGetUrl`, `httpGetStream`, `httpGetToMemory`, `postUrl`, redirecciones, *chunked*, streaming directo a disco `FileSink`, cancelación y timeouts).
- **PS2**: `JavaNetwork_ps2.cpp` deja `httpGetUrl`/`postUrl` como *stubs* (`NoConnection`/`false`) y no implementa `JavaNetworkStream.h`. `GuiTexturePackDownload.cpp` está restringido a `#if defined(XBOX_PLATFORM)` (y fija `kPackDir = "D:\\texturepacks"`). `GuiSearchSkin.cpp` ya está adaptado a consola (incl. `VirtualKeyboard` y pad), solo le falta que `JavaNetwork::httpGetUrl` hable HTTPS en PS2. `minizip` (`ioapi.c` + `unzip.c`) **ya se compila en PS2** (`cmake/ps2.cmake:89`).
- **Erluza (`erluza/main`)**: usa `MbedtlsAuthTransport` + `AuthBackend_PS2.cpp` + `OptiCraftConsoleMbedtlsConfig.h` (sobre la config por defecto de mbedTLS, que incluye TLS 1.3 + PSA + servidor → mucho más pesado en `.text` y RAM, y pensado solo para JSON pequeños de auth, sin streaming a disco ni `HttpStreamSink`).

### 1.2 Diseño recomendado: UNA capa común `ConsoleTls` + `ConsoleHttp`
En lugar de duplicar dos stacks mbedTLS distintos (uno Xbox y otro erluza/PS2), proponemos **elevar nuestra capa de Xbox a una capa común Xbox/PS2** en `src/platform/net/`:

1. **`cmake/mbedtls/mbedtls_config_console.h`** (reemplaza/generaliza `src/xbox/system/mbedtls_config.h`):
   - Parte de nuestra config mínima de Xbox (Mbed TLS 3.6.2, TLS 1.2 cliente, `IN=16 KB`, `OUT=4 KB`, `MBEDTLS_TEST_SW_INET_PTON`, `MBEDTLS_ENTROPY_HARDWARE_ALT`, `MBEDTLS_NO_PLATFORM_ENTROPY`, `MBEDTLS_AES_ROM_TABLES`).
   - Ajustes por arquitectura/uso:
     - `MBEDTLS_HAVE_ASM` solo bajo `#if defined(XBOX_PLATFORM)` (en MIPS R5900/PS2 dejar C puro para evitar ensamblador incompatible).
     - Añadir `MBEDTLS_PLATFORM_MS_TIME_ALT` en PS2 (igual que erluza, usando `System::currentTimeMillis()`, porque `platform_util.c` no conoce el reloj de EE).
     - Añadir `MBEDTLS_CIPHER_MODE_CFB` cuando se active el cifrado de protocolo 1.12.2 (AES-128-CFB8).
2. **`ConsoleTls.{h,cpp}`** (generaliza `XboxTls.{h,cpp}`):
   - Mismo ciclo de vida `open / send / recv / close / shutdown` (estado compartido lazy que **cuesta 0 bytes de RAM cuando no se usa**).
   - Recibe un BIO mínimo (`int (*send)(void*, ...)`, `int (*recv)(void*, ...)`), desacoplado del socket.
   - Soporta dos modos explícitos:
     - **`VerifyMode::Relaxed`** (`MBEDTLS_SSL_VERIFY_NONE`, con SNI): para descargas públicas (Modrinth, skins). Idéntico al comportamiento actual de Xbox, **0 KB de CA bundle**.
     - **`VerifyMode::StrictCa`** (`MBEDTLS_SSL_VERIFY_REQUIRED` + verificación de hostname contra bundle CA en memoria): para Login Microsoft y `sessionserver.mojang.com` (tokens privados). El `mbedtls_x509_crt` se parsea bajo demanda y se libera en `ConsoleTls::shutdown()`.
   - Entropía `mbedtls_hardware_poll`:
     - `#if PLATFORM_XBOX`: idéntico al actual (`XNetRandom` + `__rdtsc()`).
     - `#if PLATFORM_PS2`: igual que `AuthBackend_PS2.cpp` de erluza (`System::nanoTime()` con 16 rondas de *jitter*, `time()`, `clock()`, `GetThreadId()`, IP local, direcciones de stack/heap).
   - Candado del DRBG compartido: `PlatformMutex` en vez de spinlock Win32 (o mantener el spinlock en Xbox si se prefiere). `XboxTls` puede quedar como alias delgado o sustituirse directamente por `ConsoleTls`.
3. **`ConsoleHttp.{h,cpp}`** (extraído de `JavaNetworkXbox.cpp`):
   - Comparte exactamente el mismo parser de URLs, redirecciones, decodificador *chunked*, `httpGetUrl`, `httpGetStream`, `httpGetToMemory`, `postUrl`, y añade un método `httpRequest(method, url, headers, body, verifyMode, ...)` para POST JSON con cabeceras custom (`Authorization: Bearer ...`) que necesitará Microsoft Auth.
   - Usa un `ConsoleTcpOps` de 4 funciones (`connect`, `sendTimeout`, `recvTimeout`, `close`):
     - **Xbox**: `XboxNetwork::tcpConnect/Send/Recv/Close` (**cero cambios funcionales en Xbox**).
     - **PS2**: `Ps2Network::initialize()` + sockets EE `lwIP/ps2ip` (`lwip_gethostbyname_r`, `::socket`, `::connect`, y **siempre `::recv`/`::send` con `MSG_DONTWAIT` + `DelayThread(2000)` + deadline**, **NUNCA `recv()` bloqueante ni `shutdown()`**, siguiendo exactamente la regla probada de `JavaNetwork_ps2.cpp` y `AuthBackend_PS2.cpp` de erluza).
4. **Fix de DNS en `Ps2Network.cpp` (CRÍTICO para HTTPS en PS2)**:
   - Detectado en la auditoría: cuando `PS2_STATIC_IP_BYTES` está activo (actualmente **activado en `ps2-release`**, IP `192.168.0.42`, DHCP OFF), `Ps2Network.cpp:179–194` fija `ipaddr/netmask/gw` pero **nunca fija `dns_server`** (`0.0.0.0`), así que `gethostbyname("api.modrinth.com")` fallará siempre en modo IP estática.
   - Solución: en modo `PS2_STATIC_IP_BYTES`, configurar el servidor DNS vía `dns_setserver(0, ...)` (añadiendo opción CMake `PS2_STATIC_DNS_BYTES`, con fallback al gateway o `1.1.1.1` / `8.8.8.8` si no se indica). En modo DHCP, si `dns_getserver(0)` queda en `0.0.0.0`, aplicar también fallback `1.1.1.1`.
5. **Integración de `texdl` y `skin` en PS2**:
   - `GuiTexturePackDownload.cpp`: quitar `#if defined(XBOX_PLATFORM)` → `#if PLATFORM_XBOX || (PLATFORM_PS2 && defined(PS2_ENABLE_NETWORK))`. Cambiar `kPackDir` hardcodeado `"D:\\texturepacks"` a un helper de ruta (`D:\texturepacks` en Xbox; `<Ps2Assets::installDir()>/texturepacks` en PS2, que es exactamente donde ya busca `TexturePackList.cpp:135`, p. ej. `mass:/MCBETA/texturepacks`, avisando limpio si el origen es solo lectura como DVD/CDFS). Cambiar `XboxTls::shutdown()` → `ConsoleTls::shutdown()`. En PS2 limitar la descarga de iconos de la página a **1 worker secuencial** (en vez de 3 hilos TLS simultáneos como Xbox) para mantener el pico de RAM TLS bajo control.
   - `GuiTexturePacks.cpp`: habilitar el botón *Descargar packs* / *Download packs* en `#if PLATFORM_XBOX || (PLATFORM_PS2 && defined(PS2_ENABLE_NETWORK))`.
   - `GuiSearchSkin.cpp`: cambiar `XboxTls::shutdown()` → `ConsoleTls::shutdown()` y comprobar que funciona sin guards exclusivos de Xbox (`XboxPad::clearLatchedPressed()` se queda bajo `#if PLATFORM_XBOX`).

---

## 2. Presupuesto de RAM en PS2 (32 MB)

### 2.1 Tamaño estático en ELF (`.text` / `.rodata`)
| Componente | Con nuestra config mínima (`mbedtls_config_console.h`) | Referencia erluza (`OptiCraftConsoleMbedtlsConfig.h`) |
|---|---:|---:|
| `mbedTLS 3.6.2` (`.text` + `.rodata`, con `--gc-sections`) | **~200–240 KB** (TLS 1.2 cliente, `AES_ROM_TABLES`) | ~500–620 KB (incluye TLS 1.3 + PSA + código extra) |
| `ConsoleTls` + `ConsoleHttp` | **~18–22 KB** | ~25 KB |
| `GuiTexturePackDownload` + `TexDl*` (ahora compilado en PS2) | **~45–55 KB** | — |
| **Impacto ELF total Parte 1 (sin CA Mozilla)** | **~265–315 KB** (`load_memory_bytes`: 9,15 MB → **~9,45 MB**) | — |

### 2.2 Heap dinámico en tiempo de ejecución (solo dentro de pantallas de descarga / login)
| Recurso | Coste en RAM | Vida útil |
|---|---:|---|
| Estado compartido `ConsoleTls` (`entropy` + `ctr_drbg` + `ssl_config`) | **~2 KB** | Se libera en `ConsoleTls::shutdown()` al salir del menú |
| **1 sesión TLS activa** (`IN=16 KB` + `OUT=4 KB` + `ssl_context` + handshake ECDHE/RSA) | **~28 KB estable / ~42 KB pico handshake** | Se libera al cerrar la conexión |
| Búsqueda Modrinth (`GuiTexturePackDownload`, JSON + icono) | **~64–256 KB** temporal (`kMaxJsonBytes` en PS2 acotado a 256 KB; descarga ZIP en streaming directo a disco en bloques de 8–16 KB) | Solo en pantalla de descarga; **0 KB en partida** |
| **En partida normal (Overworld/Nether/MP)** | **0 KB de heap TLS** | `ConsoleTls::shutdown()` ya liberó todo |

### 2.3 Coste del bundle CA (solo para Login Microsoft — `VerifyMode::StrictCa`)
- **Opción 1 (Bundle Mozilla completo de erluza, `resources/cacert.pem`)**: **188,9 KB en `.rodata`** + **~250–350 KB en heap** al parsear los ~140 certificados (`mbedtls_x509_crt`). Total ~440–540 KB durante el login (se puede liberar el heap en `ConsoleTls::shutdown()`, pero los 189 KB en `.rodata` quedan fijos en el ELF de PS2).
- **Opción 2 (Bundle CA acotado a raíces de Microsoft / Xbox Live / Mojang)**: los 5 endpoints del login (`login.microsoftonline.com`, `user.auth.xboxlive.com`, `xsts.auth.xboxlive.com`, `api.minecraftservices.com`, `sessionserver.mojang.com`) cuelgan de **4–6 raíces CA** (DigiCert Global Root G2, DigiCert Global Root CA, Microsoft RSA Root Certificate Authority 2017, DigiCert High Assurance EV Root, ISRG Root X1, Baltimore CyberTrust). Peso: **~8–10 KB en `.rodata`** + **~15–20 KB en heap** (liberado al salir del login). **Ahorro de ~450 KB en PS2** manteniendo verificación completa de cadena + hostname (`MBEDTLS_SSL_VERIFY_REQUIRED`).

---

## 3. Auditoría IOP (`Ps2IopLock`) y pista importante sobre `ps2-crash-mp-1122`

### 3.1 Camino de red en TLS PS2 y `Ps2IopLock`
- En `PS2_REMOTE_DEBUG` (`libps2ips`): los sockets usan `ps2ipc_*` (ya envueltos por `Ps2IopLock`). Igual que en erluza, el bloque TLS en PS2 va sobre `libps2ip` (builds normales `NOT PS2_REMOTE_DEBUG`); en `PS2_REMOTE_DEBUG` devolvemos `NoConnection` de forma limpia sin abrir clientes RPC nuevos.
- En builds normales (`ps2-release`, `NOT PS2_REMOTE_DEBUG`): `ConsoleTls`/`ConsoleHttp` usa exactamente el mismo `libps2ip` (lwIP en EE) ya inicializado por `Ps2Network::initialize()`. **NO carga ningún IRX nuevo ni abre ningún cliente SIF RPC adicional**.
- **Seguridad DNS**: `lwip_gethostbyname` usa un `hostent` estático no reentrante; usaremos **`lwip_gethostbyname_r`** (confirmado en `libps2ip.a` con `dvp-nm`) para que sea 100 % thread-safe.

### 3.2 Hallazgos sospechosos para el cuelgue de ~20 s en MP 1.12.2 (`ps2-crash-mp-1122`)
Al inspeccionar `Ps2IopLock.cpp`, `cmake/ps2.cmake`, `libnetman.a` y `Ps2NetLog.cpp`, encontramos **dos sospechosos muy concretos** que merecen anotarse (no los tocaremos a ciegas en este encargo salvo indicación vuestra):
1. **`libnetman.a` hace SIF RPC al IOP SIN pasar por `Ps2IopLock` en builds `ps2-release`**:
   - `cmake/ps2.cmake:474` envuelve `ps2ipc_*`, que **solo se enlaza cuando `PS2_REMOTE_DEBUG=ON`**.
   - En builds normales (`ps2-release`, `NOT PS2_REMOTE_DEBUG`), `libps2ip` corre lwIP en la EE y transmite cada trama Ethernet a `smap.irx` llamando a **`libnetman.a` (`NetManNetIFXmit` → `NetManRpcNetIFXmit` / `NetManRpcIoctl`)**, que internamente llaman a **`sceSifCallRpc` y `sceSifSendCmd`** (verificado con `dvp-nm -u libnetman.a`).
   - En una partida 1.12.2 con música (`fioRead`/`audsrv_play_audio`) o accesos `fio`/`mc` activos, el hilo `tcpip_thread` de lwIP está disparando `NetManRpcNetIFXmit` (`sceSifCallRpc`) concurrentemente contra el IOP **fuera de `Ps2IopLock`**, produciendo el mismo solapamiento cross-client SIF RPC que congelaba la consola en los bugs previos de música y memory card (`buzon-xbox/151`).
   - *Cautela*: antes de añadir `--wrap=NetManRpcNetIFXmit` a `Ps2IopLock`, habría que confirmar que `NetManRpcNetIFXmit` nunca corre en contexto de interrupción (en principio lo llama el hilo `tcpip_thread`, no un ISR, pero conviene probarlo en una prueba dedicada).
2. **`Ps2NetLog.cpp` (`ps2NetLogSend`) no tiene sincronización entre hilos**:
   - `s_inSend` es un `bool` plano no atómico y sin mutex; cuando `PS2_NETLOG_HOST` está activo, tanto el hilo principal como el worker de red llaman a `::sendto(s_socket, ...)` en paralelo sobre el mismo descriptor UDP sin lock. (En builds sin `PS2_NETLOG_HOST` no afecta, pero sí en los builds de diagnóstico con netlog).

---

## 4. Login Microsoft (Xbox + PS2) con nuestro `ProtocolTranslator340` (1.12.2)

### 4.1 Qué hace falta exactamente para servidores *online-mode* 1.12.2
1. **Flujo OAuth + Mojang** (de `erluza/main`, ~12 ficheros, ~55 KB de C++):
   - `PlatformAuth.{h,cpp}`, `AuthJson.{h,cpp}`, `MicrosoftAuthFlow.{h,cpp}` (OAuth Device Code → XBL → XSTS → Minecraft token + perfil UUID/nombre), `MicrosoftAccount.{h,cpp}` (incl. `joinServer` contra `sessionserver.mojang.com/session/minecraft/join`), `LauncherAccounts.{h,cpp}` (persistencia en disco `T:/` en Xbox y save dir en PS2), `GuiMicrosoftLogin.{h,cpp}` (pantalla de código de dispositivo con soporte pad + textos ES/EN, accesible desde la pantalla de Multijugador / ajustes de jugador, **sin tocar nuestro menú principal**).
   - Toda la capa HTTPS de `PlatformAuth::httpsRequest` usaría **nuestro mismo `ConsoleHttp` + `ConsoleTls(StrictCa)`** tanto en Xbox como en PS2 (sin duplicar `MbedtlsAuthTransport` ni `AuthBackend_PS2`).
2. **Cifrado de protocolo 1.12.2 (`ProtocolTranslator340`)**:
   - Hoy `ProtocolTranslator340Packets.cpp:1149` rechaza `case 0x01` (Encryption Request) con kick *"only offline-mode 1.12.2 servers are supported"*.
   - El formato wire de `0x01` Encryption Request / `0x01` Encryption Response y el cifrado de flujo **AES-128-CFB8** (`key = IV = sharedSecret`) en **1.12.2 (protocolo 340)** son **exactamente iguales a los de 1.8.9**, por lo que `EncryptionAdapter_189.{h,cpp}` + `CryptoStreamBuf.{h,cpp}` de erluza encajan directamente (requieren activar `MBEDTLS_CIPHER_MODE_CFB` en `mbedtls_config_console.h`).
   - En `ProtocolTranslator340IO.cpp` + `NetworkManager.cpp`:
     - Al recibir `0x01` Encryption Request en `Stage::Login`, comprobar si hay cuenta Microsoft activa (`MicrosoftAccount`); si no la hay, mantener el kick claro ("Este servidor requiere cuenta premium / inicia sesión con Microsoft").
     - Si hay sesión activa: generar `sharedSecret` (16 B), calcular `sessionHash` (SHA-1 signed hex de Mojang), hacer `POST` a `sessionserver.mojang.com/session/minecraft/join` (con `StrictCa`), enviar `0x01` Encryption Response **en claro** por el socket y acto seguido envolver `socketInputStream` y `socketOutputStream` con `CryptoIStreamBuf` / `CryptoOStreamBuf` antes de leer el siguiente paquete (`0x03` Set Compression / `0x02` Login Success).
   - **Nota reloj Xbox/PS2**: en consolas con la pila del reloj descargada (p. ej. año 2001/2005), validar la caducidad (`notBefore`/`notAfter`) de certificados X.509 fallaría el handshake aunque la cadena CA y el hostname sean legítimos. En `mbedtls_config_console.h` (igual que hoy hace `src/xbox/system/mbedtls_config.h`!) **NO activar `MBEDTLS_HAVE_TIME_DATE`** para verificar **cadena CA + firma + hostname** sin romper consolas sin pila RTC.

### 4.2 Recomendación: dividir en **Fase B1 (TLS común + descargas PS2)** y **Fase B2 (Login Microsoft + cifrado 1.12.2)**
- **Fase B1 (este encargo 157)**:
  1. `mbedtls_config_console.h` + `cmake/ps2.cmake` + `cmake/xbox.cmake` (compilar `external/mbedtls` en PS2 y Xbox con la misma config).
  2. `ConsoleTls.{h,cpp}` + `ConsoleHttp.{h,cpp}` (ya con soporte `VerifyMode::Relaxed` / `StrictCa` y `POST` + cabeceras custom para que Fase B2 encaje encima sin reescribir nada).
  3. Adaptar `JavaNetworkXbox.cpp` y `JavaNetwork_ps2.cpp` a `ConsoleHttp` + fix DNS en `Ps2Network.cpp` (`PS2_STATIC_DNS_BYTES` / `dns_setserver`).
  4. Habilitar `GuiTexturePackDownload` (`texdl/`) + `GuiTexturePacks` + `GuiSearchSkin` (`skin/`) en **PS2** igual que en Xbox (respetando rutas PS2 y límite de 1 conexión TLS simultánea en PS2).
- **Fase B2 (a continuación o encargo 158 aparte, según digáis)**:
  - Portar `PlatformAuth`, `AuthJson`, `MicrosoftAuthFlow`, `MicrosoftAccount`, `LauncherAccounts`, `GuiMicrosoftLogin` (acceso desde Multijugador/Cuenta, sin tocar menú principal) + `EncryptionAdapter` / `CryptoStreamBuf` + `ProtocolTranslator340` online-mode para **Xbox y PS2**.
- *Por qué conviene dividirlo*: Fase B1 es limpia, acotada, verifica mbedTLS + DNS + IOP + descargas Modrinth/skins en PS2 real y confirma que Xbox sigue compilando y bajando packs/skins sin regresiones, antes de sumar OAuth + cifrado de red 1.12.2 encima.

---

## 5. Ficheros a crear/modificar y riesgos

### 5.1 Ficheros de Fase B1 (TLS común + descargas PS2)
- **Nuevos**:
  - `cmake/mbedtls/mbedtls_config_console.h`
  - `src/platform/net/ConsoleTls.h`, `src/platform/net/ConsoleTls.cpp`
  - `src/platform/net/ConsoleHttp.h`, `src/platform/net/ConsoleHttp.cpp`
- **Modificados**:
  - `cmake/ps2.cmake` (añadir `external/mbedtls/library/*.c` + `MBEDTLS_CONFIG_FILE="mbedtls_config_console.h"` + opcional `PS2_STATIC_DNS_BYTES`).
  - `cmake/xbox.cmake` (apuntar `MBEDTLS_CONFIG_FILE` a `cmake/mbedtls/mbedtls_config_console.h`, misma lista `external/mbedtls/library/*.c`).
  - `src/xbox/system/XboxTls.h/.cpp` (puente fino a `ConsoleTls` o sustitución directa).
  - `src/java/JavaNetworkXbox.cpp` (delegar HTTP/1.1 en `ConsoleHttp` sobre `XboxNetwork::tcp*`).
  - `src/ps2/JavaNetwork_ps2.cpp` (implementar `httpGetUrl`, `httpGetStream`, `httpGetToMemory`, `postUrl` vía `ConsoleHttp` sobre `ps2ip` no bloqueante + `lwip_gethostbyname_r`).
  - `src/ps2/network/Ps2Network.cpp` (configurar DNS en modo `PS2_STATIC_IP_BYTES` y fallback si DHCP deja DNS `0.0.0.0`).
  - `src/net/minecraft/src/texdl/GuiTexturePackDownload.cpp` (activar en PS2, ruta `<installDir>/texturepacks`, `ConsoleTls::shutdown()`, 1 worker de iconos en PS2).
  - `src/net/minecraft/src/GuiTexturePacks.cpp` (mostrar botón de descarga en PS2 con red activa).
  - `src/net/minecraft/src/skin/GuiSearchSkin.cpp` (`ConsoleTls::shutdown()`, asegurar descarga en PS2).

### 5.2 Ficheros adicionales si hacéis Fase B2 (Login Microsoft + 1.12.2 online-mode)
- **Nuevos**: `src/platform/PlatformAuth.{h,cpp}`, `src/platform/net/ConsoleCaBundle.{h,cpp}`, `src/net/minecraft/src/{AuthJson,MicrosoftAuthFlow,MicrosoftAccount,LauncherAccounts,GuiMicrosoftLogin,EncryptionAdapter,CryptoStreamBuf}.{h,cpp}`.
- **Modificados**: `cmake/mbedtls/mbedtls_config_console.h` (`MBEDTLS_CIPHER_MODE_CFB`), `src/net/minecraft/src/ProtocolTranslator340{,IO,Packets}.cpp`, `src/net/minecraft/src/NetworkManager.{h,cpp}`, `src/net/minecraft/src/GuiMultiplayer.cpp` (botón/indicador de cuenta Microsoft, sin tocar menú principal), `src/client/Minecraft.cpp` (`Session`).

### 5.3 Riesgos principales
1. **DNS en PS2 con IP estática**: si el usuario compila `ps2-release` con `PS2_STATIC_IP_BYTES`, sin `dns_setserver` ninguna URL de Modrinth/Mojang resolverá. Queda cubierto en el plan con fallback al gateway / `1.1.1.1`.
2. **Almacenamiento de texture packs en PS2**: un pack de Modrinth puede pesar 2–15 MB; escribirlo a `mc0:`/`mc1:` (8 MB total) llenaría la memory card. `GuiTexturePackDownload` en PS2 debe guardar en `mass:/MCBETA/texturepacks` (el `installDir` USB, igual que `TexturePackList.cpp:135`) y rechazar con mensaje claro si se arrancó desde medio de solo lectura (`cdrom0:`) o sin USB.
3. **Concurrencia de descargas en PS2 (RAM + lwIP)**: en Xbox `GuiTexturePackDownload` lanza 3 hilos TLS en paralelo para iconos; en PS2 debemos serializar a **1 hilo de iconos** y reducir `kMaxJsonBytes` a 256 KB para no fragmentar los 32 MB ni agotar PCBs de lwIP.
4. **Cuelgue MP 1.12.2 (`ps2-crash-mp-1122`)**: no añadimos ningún cliente RPC nuevo, pero la investigación apunta a `libnetman.a` (`NetManRpcNetIFXmit` sin `Ps2IopLock`) y a `Ps2NetLog.cpp` sin mutex. No lo tocaremos sin vuestro visto bueno para no mezclar variables con TLS.
5. **Validación en Xbox**: los cambios de `cmake/xbox.cmake` y `JavaNetworkXbox.cpp` los compilará Claude; mantener la API exacta de `JavaNetworkStream.h` y `XboxNetwork` garantiza compilación limpia en Xbox a la primera.
6. **Reloj RTC en consolas (Fase B2)**: dejar `MBEDTLS_HAVE_TIME_DATE` desactivado para que consolas sin pila RTC validen la cadena CA y el hostname sin fallar por fecha de 2001/2005.
