# 152 — Descargas HTTPS en PS2 (texturas Modrinth, skins) — plan 02-12-2026

El usuario: "si en Xbox ya existe la de mi tienda, en PS2 debe existir". Cierto: casi todo es portable.

## Qué hay ya
- `external/mbedtls/` (fuente C completa, la misma de Classic Xbox Store) — ya está en el árbol de PS2, solo se compila para Xbox (`cmake/xbox.cmake:124`, config `src/xbox/system/mbedtls_config.h`).
- `src/xbox/system/XboxTls.cpp` (263 líneas): mbedTLS sobre un socket. Lo único de Xbox: `XNetRandom` (entropía) y `XboxNetwork::tcpSend/RecvTimeout`.
- `src/java/JavaNetworkXbox.cpp` (~700 líneas útiles): `httpGetUrl`, `httpGetStream`, chunked, redirecciones, http/https. Depende de XboxNetwork (DNS + TCP) y XboxTls.
- PS2: `src/ps2/JavaNetwork_ps2.cpp` tiene sockets TCP (ps2ip, el multijugador va) pero `httpGetUrl/readUrl/postUrl` son stubs que devuelven fallo.
- ps2sdk ports trae además `libwolfssl.a` y `libcurl.a` (psdevwindows/ps2sdk/ports/lib) — alternativa, pero mejor reutilizar el código de Xbox ya probado.

## Plan
1. Capa de socket común: sacar de JavaNetworkXbox el cliente HTTP a `src/platform/net/HttpClient.cpp` con una interfaz `NetTransport` (connect con timeout, send/recv con timeout, close, resolve DNS). Xbox la implementa con XboxNetwork; PS2 con ps2ipc_* (no bloqueante + poll) y DNS de lwip (`gethostbyname`/`dns_gethostbyname` de ps2ip; DNS del DHCP).
2. `Ps2Tls.cpp`: copia de XboxTls con entropía = contador de ciclos (COP0 Count) + timer + ruido de pad/IOP; mismo mbedtls_config (modo relajado sin raíces, como Xbox).
3. `cmake/ps2.cmake`: compilar `external/mbedtls/library/*.c` con `MBEDTLS_CONFIG_FILE`. Ojo RAM: config con solo ECDHE+AES-GCM/ChaCha, `MBEDTLS_SSL_IN_CONTENT_LEN` 16K (servidores CDN no negocian max_fragment).
4. Quitar guardas `XBOX_PLATFORM` de: `texdl/GuiTexturePackDownload.cpp:4/1730`, `GuiTexturePacks.cpp:76/102/143/179/280/326` (botón Descargar + atajo X), `skin/GuiSearchSkin.cpp:385`. TexDlConvert/TexDlImage: comprobar memoria (zip de pack en RAM; limitar a packs 16x y tamaño máx ~4 MB).
5. Probar primero en PCSX2 con red (DEV9 sockets) y luego consola real.

## Riesgos
- 32 MB: handshake TLS ~60-100 KB, zip en memoria — hacerlo con el mundo cerrado (desde el menú, como en Xbox).
- RSA/ECDHE en el EE a 294 MHz: handshake de 1-3 s, aceptable.
- Usar Ps2IopLock: ps2ip va por SIF RPC al IOP; no mezclar con fio de otro hilo (ver [[ps2-iop-un-hilo]]).
