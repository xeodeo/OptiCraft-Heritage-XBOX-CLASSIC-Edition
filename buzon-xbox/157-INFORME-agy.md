# 157 — Informe de entrega (Fase B1: TLS/HTTPS compartido + Modrinth/Skins en PS2)

- **Rama**: `port152-ps2` en `wt-152-ps2`
- **Base**: `62d4dda3`
- **Último commit**: `87374100`
- **Build verificado**: `ps2-release` (`PS2_ENABLE_NETWORK=ON`, `PS2_REMOTE_DEBUG=OFF`, `PS2_STATIC_IP=192.168.0.42`, `PS2_STATIC_GATEWAY=192.168.0.1`) — 0 errores, 0 warnings.
- **Alcance respetado**: solo **Fase B1** según la revisión de Claude en `157-ENCARGO-agy-tls-ps2.md`. No se ha implementado Login Microsoft ni cifrado 1.12.2 (quedan para Fase B2 / encargo 158) y no se han tocado `Ps2IopLock.cpp`, `libnetman`, `Ps2NetLog.cpp` ni `xbox-spike/netlog.txt`.

---

## Commits realizados

| # | Hash | Resumen |
|---|------|---------|
| 1 | `f826ca6e` | `Add shared Mbed TLS 3.6.2 ConsoleTls layer for Xbox and PS2` |
| 2 | `a76749ad` | `net: share ConsoleHttp across Xbox/PS2 and enable PS2 DNS + HTTPS` |
| 3 | `87374100` | `ps2: enable Modrinth texture pack downloader and skin HTTPS TLS cleanup` |

---

## Detalle técnico

### 1. Mbed TLS 3.6.2 + `ConsoleTls` unificado (`f826ca6e`)
- **Configuración única**: `cmake/mbedtls/mbedtls_config_console.h` (TLS 1.2 cliente, ECDHE-RSA/ECDSA/RSA, AES-GCM/CBC, ChaCha20-Poly1305, SHA-1..512, X.509/PEM, SNI, EMS, EtM, `IN=16 KB`, `OUT=4 KB`, sin `MBEDTLS_HAVE_TIME_DATE` para que pilas RTC agotadas no rompan TLS). `MBEDTLS_HAVE_ASM` solo bajo `#ifdef XBOX_PLATFORM`; MIPS R5900 (PS2) compila en C puro.
- `src/xbox/system/mbedtls_config.h` redirige a `mbedtls_config_console.h` para compatibilidad hacia atrás.
- **Capa compartida `src/platform/net/ConsoleTls.{h,cpp}`**:
  - 100 % C++17 portable sin cabeceras XDK ni Win32 (`ConsoleTls.h` solo expone tipos C planos + `enum class VerifyMode` para poder incluirse desde `XboxTls.cpp` sin mezclar STL 2003 / VS2022).
  - Usa `PlatformMutex` (`std::mutex` en Xbox, semáforo EE en PS2) y `System::currentTimeMillis()`.
  - Soporta `VerifyMode::Relaxed` (descargas públicas: Modrinth, skins, 0 KB de CAs) y `VerifyMode::StrictCa` (listo para Fase B2: carga PEM de CAs bajo demanda y lo libera en `shutdown()`).
  - `ConsoleTls::shutdown()` libera todo el estado compartido (DRBG, entropy, configs, CA chain) al salir de las pantallas de descarga/skins.
- **Entropía por consola**:
  - Xbox: `src/xbox/system/XboxTls.cpp` conserva `mbedtls_hardware_poll` (`XNetRandom + __rdtsc()`) y delega `open/send/recv/close/shutdown` a `ConsoleTls`.
  - PS2: `src/ps2/network/Ps2TlsEntropy.cpp` (portado de erluza `AuthBackend_PS2.cpp`: mezcla de `nanoTime()` jitter + `clock()` + `GetThreadId()` + IP local).
- **CMake**:
  - `cmake/ps2.cmake`: compila `external/mbedtls/library/*.c` cuando `PS2_ENABLE_NETWORK && NOT PS2_REMOTE_DEBUG`, define `PLATFORM_CONSOLE_TLS=1` y `MBEDTLS_CONFIG_FILE="mbedtls_config_console.h"`, añade `PS2_STATIC_DNS` (opcional, pasa `PS2_STATIC_DNS_BYTES`).
  - `cmake/xbox.cmake`: apunta `MBEDTLS_CONFIG_FILE` a `"mbedtls_config_console.h"`, añade `cmake/mbedtls` a los includes y define `PLATFORM_CONSOLE_TLS=1` cuando `XBOX_ENABLE_NETWORK`.

### 2. `ConsoleHttp` compartido + DNS y HTTPS en PS2 (`a76749ad`)
- **`src/platform/net/ConsoleHttp.{h,cpp}`**: cliente HTTP/1.1 + HTTPS extraído de `JavaNetworkXbox.cpp` (`httpGetUrl`, `httpGetStream`, `httpGetToMemory`, `httpRequest` genérico con método/cabeceras/body/VerifyMode para `postUrl` y Fase B2). Cada consola aporta únicamente sus 4 primitivas TCP en `ConsoleHttp::TcpOps`.
- **`src/java/JavaNetworkXbox.cpp`**: delega las funciones HTTP/HTTPS a `ConsoleHttp` sobre `XboxNetwork::tcp*`, eliminando ~700 líneas duplicadas y manteniendo intactos `XboxSocket`, streams y stubs `NO_NETWORK`.
- **DNS en `src/ps2/network/Ps2Network.cpp`**:
  - En modo IP estática (`PS2_STATIC_IP_BYTES`): configura `dns_setserver(0, ...)` con `PS2_STATIC_DNS_BYTES` (o `gateway` por defecto) y `dns_setserver(1, 1.1.1.1)`.
  - Tras el grace period (tanto DHCP como estático): si `dns_getserver(0)` sigue vacío/`0.0.0.0`, instala fallback (`gateway` o `1.1.1.1` como primario + `8.8.8.8` como secundario).
- **HTTP/HTTPS en `src/ps2/JavaNetwork_ps2.cpp`**:
  - Implementa `httpGetUrl`, `httpGetStream`, `httpGetToMemory`, `readUrl`, `getResponseCode`, `postUrl` sobre `ConsoleHttp` + EE `ps2ip`.
  - Resolución DNS thread-safe con `gethostbyname_r` (sin tocar la estática de `gethostbyname`).
  - E/S con timeouts reales mediante `MSG_DONTWAIT` en `::send`/`::recv` + `DelayThread(2000)` en `EAGAIN`/`EWOULDBLOCK` (como en erluza), cerrando con `::close()` sin `::shutdown()`.
  - En builds `PS2_REMOTE_DEBUG` o `NO_NETWORK` mantiene los stubs seguros.

### 3. Modrinth Texture Packs y Skins HTTPS en PS2 (`87374100`)
- **`src/external/simplewebp.c`**, **`TexDlImage.cpp`**, **`TexDlConvert.cpp`**: habilitados también para `defined(PS2_PLATFORM)`. `TexDlConvert` usa `PlatformStorage::join`, `removeFile` y `renameFile` en Xbox y PS2 (sin barras `\` hardcodeadas en PS2).
- **`src/net/minecraft/src/texdl/GuiTexturePackDownload.cpp`**:
  - Activado cuando `PLATFORM_CONSOLE_TLS && (PLATFORM_XBOX || PLATFORM_PS2)`.
  - Usa `ConsoleTls::shutdown()` al cerrar la pantalla.
  - Rutas portables con `packDir()` + `PlatformStorage::join`: `D:\texturepacks` en Xbox y `<Ps2Assets::installDir()>/texturepacks` (fallback `mass:/MCBETA/texturepacks`) en PS2, coincidiendo con `TexturePackList.cpp`. Rechaza limpiamente `cdrom0:` (solo lectura) con `WriteError`.
  - En PS2: `in.maxCell = 16` (atlas 256×256 para respetar los 4 MB de GS VRAM y la EE RAM; en Xbox se mantiene `32`) y **1 solo worker** en el verificador de segunda pasada de la pestaña 0 (en Xbox se mantienen 3) para acotar la RAM de TLS (~42 KB) y los sockets lwIP.
  - Prompts e iconos bilingües ES/EN adaptados a PS2 (`Cross`, `Circle`, `Square`, `L1`, `R1`, `D-Pad`, rutas con `/`) sin cambiar nada en Xbox (`A`, `B`, `X`, `White`, `Black`, rutas con `\`).
- **`src/net/minecraft/src/GuiTexturePacks.cpp`**: muestra el botón *Descargar de internet* / *Download from the internet*, atajo `Square` (PS2) / `X` (Xbox) y pie de controles cuando `TEXDL_CONSOLE_DOWNLOADER` está activo.
- **`src/net/minecraft/src/skin/GuiSearchSkin.cpp`**: cambia `XboxTls::shutdown()` por `ConsoleTls::shutdown()` bajo `PLATFORM_CONSOLE_TLS`, liberando la RAM de TLS también en PS2 al salir del buscador de skins (que ya operaba sobre `JavaNetwork::httpGetUrl`).

---

## Impacto en tamaño del ELF de PS2 (`ps2-release`)

| Etapa | `text_bytes` | `rodata_bytes` | `bss_bytes` | `load_memory_bytes` | Delta LOAD |
|---|---:|---:|---:|---:|---:|
| Tras commit 1 (`f826ca6e`, mbedTLS GC'd) | 6.660.320 | — | 943.924 | 9.152.308 | base |
| Tras commit 2 (`a76749ad`, ConsoleTls + ConsoleHttp + PS2 HTTPS) | 6.839.224 | 662.136 | 945.436 | 9.368.476 | +216.168 B |
| Tras commit 3 (`87374100`, + Modrinth UI + TexDlConvert + simplewebp) | 7.047.168 | 692.464 | 945.436 | 9.619.740 | +251.264 B |
| **Total Fase B1** | **+386.848 B** | — | **+1.512 B** | **+467.432 B** | **+456,5 KB** |

Heap permanente en partida tras cerrar pantallas de descarga/skins: **0 KB** (`ConsoleTls::shutdown()`).

---

## Revisión de compatibilidad con Xbox (pendiente de compilar por Claude)
- Auditoría estática completada sobre `git diff 62d4dda3..87374100`:
  - 0 usos de `defined(PLATFORM_PS2)` / `defined(PLATFORM_XBOX)`.
  - 0 cabeceras XDK/Win32 filtradas a `src/platform/` o `src/java/`.
  - `XboxTls.cpp` (`XBOX_XDK_SOURCES`) solo cruza tipos C planos hacia `ConsoleTls.h`; `ConsoleTls.cpp` y `ConsoleHttp.cpp` viven en `src/platform/net/` (`XBOX_WIN32_SOURCES`, VS2022 STL).
  - Todas las firmas en `JavaNetworkXbox.cpp` encajan con `XboxNetwork.h` y mantienen intacto el modo `NO_NETWORK`.
  - `BUILD.lock` retirado y `xbox-spike/netlog.txt` sin tocar.

---

## Pruebas recomendadas en consola real (PS2 + Xbox)
1. **PS2**: arrancar con red conectada, abrir *Paquetes de texturas → Descargar de internet* (o `Cuadrado`), comprobar que carga el catálogo de Modrinth, iconos WebP, detalle y descarga/conversión a `.pak` en `mass:/MCBETA/texturepacks/`, y que al salir vuelve a liberar la RAM de TLS.
2. **PS2**: abrir *Skins → Buscar skin*, buscar un usuario (p. ej. `Notch` / `Herobrine`), comprobar descarga HTTPS y vista previa 3D.
3. **Xbox**: compilar `xbox-release` y comprobar que *Descargar de internet* y *Buscar skin* siguen funcionando igual sobre el `ConsoleTls`/`ConsoleHttp` unificado.
