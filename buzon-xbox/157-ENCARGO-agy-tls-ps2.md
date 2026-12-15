# Encargo 157 para agy — TLS en PS2 (de erluza) para descargas y login Microsoft (03-12-2026)

## Para qué
Punto 4 de `buzon-xbox\154-COLA-TRAER-DE-ERLUZA.md` (léelo, sobre todo "LO NUESTRO MANDA"). Hoy la PS2 no
puede descargar nada por HTTPS: en la Xbox sí bajamos packs de Modrinth (`texdl/`, `GuiTexturePackDownload`) y
skins por usuario (`GuiSearchSkin`), con nuestro HTTPS de mbedTLS (ver memoria "classic-xbox-store":
reutiliza `Http.cpp` de nuestra Classic Xbox Store). Erluza ya tiene TLS en PS2 (mbedTLS sobre ps2ip) y login
de Microsoft. Objetivo: que la PS2 descargue packs de Modrinth y skins igual que la Xbox, y traer el login
Microsoft (para servidores premium) para Xbox y PS2 si encaja.

## Tu árbol
`C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-ps2` (rama `port152-ps2`). Mismas reglas que 155/156:
`git add <tus ficheros>`, nunca -a, nunca push, nunca reset. Claude no toca el árbol mientras trabajas.

Revisión de Claude a tu entrega 156: muy bien. Una corrección (commit 62d4dda3): en `Ps2GreedyMesh` pusiste
`getTextureFile()` + `strcmp` por bloque; eso corre para cada bloque de cada sección reconstruida y costaba
tiempo también en mundos normales. Lo pasé a un bool cacheado en `Ps2BlockRenderInfo::externalAtlas`.
Regla: nada de llamadas virtuales ni strcmp dentro de bucles por bloque/vértice en PS2.

## Código de erluza (ref erluza/main en el repo OptiCraftHeritageEdition)
`src/platform/AuthBackend_PS2.cpp`, `MbedtlsAuthTransport.{h,cpp}`, `PlatformAuth.{h,cpp}`,
`MicrosoftAuthFlow.*`, `MicrosoftAccount.*`, `LauncherAccounts.*`, `GuiMicrosoftLogin.*`, `AuthJson.*`,
`EncryptionAdapter_189.*`/`CryptoStreamBuf.*` (cifrado de protocolo para servidores online-mode),
y cómo enlazan mbedTLS para PS2 (cmake, `external/mbedtls`, bundle de CA compilado).
Nuestro lado: `external/mbedtls` (ya está), el HTTPS de Xbox (busca `mbedtls` en `src/xbox` y `src/platform`),
`texdl/*`, `skin/*`, `ProtocolTranslator340*` (1.12.2).

## FASE A — PLAN (sin código) y PREGUNTA
Escribe `buzon-xbox\157-PLAN-agy.md`:
1. Qué transporte HTTPS usar en PS2: el de erluza (MbedtlsAuthTransport sobre ps2ip) o adaptar el nuestro de
   Xbox a una capa común. Prefiero UNA capa HTTPS común Xbox/PS2 si no rompe Xbox.
2. RAM: mbedTLS en PS2 (32 MB): heap de la sesión TLS, bundle de CA, buffers. Cifras.
3. IOP: todas las llamadas de sockets ya pasan por Ps2IopLock (ps2ipc_*); comprueba que el camino TLS no abre
   otro cliente RPC sin candado. Recuerda que el online 1.12.2 de PS2 se cuelga a los ~20 s y NO sabemos por qué
   (ps2-crash-mp-1122): no lo empeores y anota si ves algo sospechoso.
4. Login Microsoft: qué hace falta para que funcione en Xbox y PS2 con nuestro ProtocolTranslator340 (1.12.2):
   cifrado AES/CFB8 del protocolo, sesión de Mojang. Si es demasiado, proponlo como fase aparte.
5. Ficheros a tocar y riesgos.
Luego escribe la línea de duda (PREGUNTA y AGY unidas por guion, dos puntos) diciendo que el plan está listo, y ESPERA.

## FASE B (solo cuando Claude lo diga)
Commits pequeños; cada uno compila PS2. La Xbox la compila Claude.

## Reglas técnicas
`#if PLATFORM_PS2`/`#if PLATFORM_XBOX` con valor; IOP por Ps2IopLock; textos es/en; comentarios "From erluza
<hash>"; BUILD.lock para compilar (comando en el encargo 155); no cambiar generación; nada de /fp:fast.
No traer el rasterizador por software, ni CUDA/Discord/PC, ni su menú principal (eso es otro punto).

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR (igual que en 155/156)

## Fin
Fase A: la línea de duda. Fase B: `buzon-xbox\157-INFORME-agy.md` y en pantalla la palabra TLS, luego LISTO y el hash.

## REVISIÓN DE CLAUDE (fase A, 03-12) — RESPUESTAS
Plan aprobado (157-PLAN-agy.md). Decisiones:
1. Ahora SOLO Fase B1: capa común ConsoleTls/ConsoleHttp (Xbox+PS2), DNS PS2 con lwip_gethostbyname_r, descargas
   de packs Modrinth y skins en PS2. Login Microsoft + AES-CFB8 del 1.12.2 = Fase B2, encargo 158 aparte.
2. StrictCa: bundle de CA acotado (Microsoft/Mojang, ~10 KB). Nada del cacert.pem completo.
3. NO tocar Ps2IopLock, libnetman ni Ps2NetLog en este encargo. Tu sospecha de libnetman (NetManRpcNetIFXmit sin
   candado) es buena: Claude la apunta para ps2-crash-mp-1122 y se probará aparte. Si ves más pistas, al informe.
La Xbox tiene que seguir compilando (la compila Claude). Fin: 157-INFORME-agy.md y la señal de la sección "Fin".
