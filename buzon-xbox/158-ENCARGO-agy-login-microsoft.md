# Encargo 158 para agy — Login Microsoft + cifrado del protocolo 1.12.2 (Fase B2 del 157) (03-12-2026)

## Para qué
Punto 4 de `buzon-xbox\154-COLA-TRAER-DE-ERLUZA.md`, segunda mitad. Con tu B1 (ConsoleTls/ConsoleHttp) ya hay
HTTPS en Xbox y PS2. Ahora: poder entrar a servidores 1.12.2 premium (online-mode) con cuenta Microsoft, en Xbox
y PS2, sobre nuestro ProtocolTranslator340. Tu plan 157 (§4) ya lo describe: síguelo.

## Revisión de Claude a tu entrega 157 B1
Bien: Xbox compila (solo los avisos SSE2 de siempre de la CRT), 0 `defined(PLATFORM_*)`, RAM TLS liberada al
salir. ELF PS2 +456 KB: aceptado. Sin probar en consola todavía.

## Tu árbol
`C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-ps2` (rama `port152-ps2`). Mismas reglas:
`git add <tus ficheros>`, nunca -a, nunca push, nunca reset. Claude no toca el árbol mientras trabajas.

## Código de erluza (ref erluza/main en el repo OptiCraftHeritageEdition)
`PlatformAuth.*`, `MicrosoftAuthFlow.*` (device code: el usuario abre microsoft.com/link en el móvil y mete el
código), `MicrosoftAccount.*`, `LauncherAccounts.*`, `GuiMicrosoftLogin.*`, `AuthJson.*`,
`EncryptionAdapter_189.*`, `CryptoStreamBuf.*`, `AuthBackend_PS2.cpp`.

## Qué hacer
1. Login por device code (Microsoft -> Xbox Live -> XSTS -> Minecraft services), con ConsoleHttp en StrictCa
   (bundle acotado ~10 KB). Pantalla de login es/en, accesible con mando (mostrar URL y código grandes).
2. Guardar el token de forma persistente (Xbox: E:/UDATA como el resto de ajustes; PS2: la USB/installDir, NO la
   memory card) y refrescarlo sin volver a pedir login. Cuenta offline sigue siendo lo normal; nada cambia si no
   se inicia sesión.
3. En el join 1.12.2: Encryption Request -> sessionserver join (HTTPS) -> AES-128-CFB8 en ambos sentidos
   (mbedTLS AES; CFB8 byte a byte, cuidado con el rendimiento en PS2: nada de asignaciones por byte).
4. Si el servidor es offline-mode, comportamiento igual que hoy.
5. No tocar Ps2IopLock, libnetman ni Ps2NetLog (el cuelgue ps2-crash-mp-1122 se investiga aparte). Si ves algo, al informe.

## Reglas técnicas
`#if PLATFORM_PS2`/`#if PLATFORM_XBOX` con valor; nada de strcmp/virtuales en bucles por byte/bloque; comentarios
"From erluza <hash>"; textos es/en; BUILD.lock para compilar; cada commit compila PS2; la Xbox la compila Claude.
Nunca escribas tokens, correos ni IPs reales en logs o commits.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR (línea con PREGUNTA y AGY unidas por guion, dos puntos, y esperar)

## Fin
Informe `buzon-xbox\158-INFORME-agy.md` y en pantalla la palabra LOGIN, luego LISTO y el hash del último commit.

## CAMBIO DE CLAUDE (03-12): la capa común SE QUEDA, pero arregla un fallo antes
El usuario prefiere la capa común ConsoleTls/ConsoleHttp (no se revierte nada de Xbox). Pero hay un fallo que
rompería el HTTPS en Xbox Y PS2: `cmake/mbedtls/mbedtls_config_console.h` define `MBEDTLS_NO_DEFAULT_ENTROPY_SOURCES`
y ConsoleTls.cpp no llama a `mbedtls_entropy_add_source`, así que `mbedtls_hardware_poll` (Xbox: XboxTls.cpp,
PS2: Ps2TlsEntropy.cpp) nunca se usa y `mbedtls_ctr_drbg_seed` falla (ENTROPY_NO_SOURCES_DEFINED). Mira
`external/mbedtls/library/entropy.c` (mbedtls_entropy_init). Arréglalo (quitar ese define, como la config vieja de
Xbox) en un commit propio ANTES del login, y di en el informe cómo lo has comprobado.
Ahora vamos FULL PS2: login Microsoft y cifrado SOLO para PS2 en este encargo. A la Xbox no le añadas nada más
(queda pendiente), y que en Xbox todo siga haciendo lo mismo que en 62d4dda3.

## REVISIÓN DE CLAUDE AL CÓDIGO DEL 157 (03-12) — ARREGLAR EN TU RAMA (commit propio, antes de seguir el login)
Claude ya probó estos arreglos en un ELF aparte (worktree wt-ps2-usb, `git -C ..\wt-ps2-usb diff`): cópialos.
1. `JavaNetwork_ps2.cpp`: readUrl/getResponseCode/postUrl vuelven a ser stubs en PS2 (como en 62d4dda3). Al
   activarlos se activaban hilos de skin por jugador (ThreadDownloadImage, join en el hilo principal),
   joinserver, snooper y ThreadDownloadResources → congelones. El login 158 usa su propia función, no estas.
2. `ConsoleHttp.cpp`: 403 NO es NotFound (en Xbox era InvalidResponse y GuiSearchSkin reintenta por https).
3. Entropía: quitar MBEDTLS_NO_DEFAULT_ENTROPY_SOURCES (ya dicho).
Y además arregla tú:
4. `ps2TcpConnect` ignora timeoutMs y hace connect bloqueante: connect no bloqueante + select/poll con el timeout, y
   que mire cancel. Ps2Network::initialize no debe dormir 10 s con el candado tomado desde un worker.
5. `ConsoleTls.cpp:~147`: caPemLen+1 lee un byte fuera si el PEM no acaba en \0 → copiar a un buffer con \0.
6. `ConsoleHttp.cpp` executeStream: mirar cancel ANTES del handshake, y que tras ConsoleTls::shutdown() un worker
   tardío no vuelva a crear el estado TLS (o que lo libere al acabar).
7. `ConsoleTls::acquireConfig`: no liberar s_strictConfig si hay sesiones vivas (refcount).
8. PS2 GuiTexturePackDownload: isReadOnlyPackDir también `cdfs:`; si installDir() está vacío, usar la MISMA ruta que
   TexturePackList.cpp:141 para que el pack descargado aparezca en la lista.
9. PS2: límite real de sesiones TLS a la vez (1) en búsquedas/páginas nuevas, no solo en el verificador; y comprueba
   el tamaño de pila de los std::thread en PS2 para el handshake (8 KB de buffer + mbedTLS).
10. URGENTE, PS2 REAL: con usbd/ps2kbd/ps2mouse.irx en data/irx el juego NO arranca. Log en
    `buzon-xbox\158-debug-cuelgue-kbd.log`: carga nuestro usbd embebido (Ps2UsbDrivers, porque el lanzador
    reseteó el IOP), luego `load irx/ps2kbd.irx -> result=36` y se para (no llega a la memory card). Sospechas: el
    ps2kbd/ps2mouse no casa con nuestro usbd embebido, o PS2KbdInit/PS2MouseInit hacen RPC sin Ps2IopLock mientras el
    hilo principal usa el IOP, o loadHidDriver intenta host:/cdrom0: que en consola real bloquea. Usa el usbd y los
    drivers de la MISMA versión del ps2sdk que el embebido, envuelve kbd/mouse con Ps2IopLock, y nada de probar
    cdrom0:/host: en consola real. En el ELF de prueba Claude desactivó Ps2UsbInput::initialize().

## REVISIÓN DE CLAUDE AL LOGIN (e3e4018c..9b926a53) — ARREGLAR
Claude commiteó 23336aa8: Ps2Socket::connect con timeout (no bloqueante + select; 5 s, 1,5 s en el ping de la
lista) porque Refrescar con un server muerto congelaba la PS2. Úsalo también en ps2TcpConnect (punto 4).
Bien: CFB8, hash, RSA, tokens fuera de logs, offline-mode sin cambios de protocolo. Arregla:
11. Guardar Opciones pisa el nombre: GuiBetaOptions.cpp:132/164/230, GuiOptiCraftOptions.cpp:145,
    legacy/LegacyHeritageOptions.cpp:207 ponen session->username = playerName sin volver a aplicar la cuenta
    → "Failed to verify username" en servers premium. Que reapliquen la cuenta.
12. MicrosoftAuthFlow.cpp:95: hilo de login a prioridad 64 (por encima de main 96 y lwIP 88) → congela el juego
    durante los handshakes. Usa Ps2ThreadPriority::kNetwork (o más bajo que main).
13. MicrosoftAccount.cpp:657/666: ensureFreshToken/postSessionJoin sin cancel en el hilo de lectura; si cancelas
    "Conectando", delete netManager espera hasta 35 s por petición. Que miren el cierre del socket/cancel.
14. Con cuenta iniciada, GameSettingsPersistence.cpp:410 cambia el nombre también en servers offline/1.5.2 →
    cambia el UUID offline y el jugador "pierde" su inventario. Usa el nombre MS solo en servers online-mode.
15. Con RTC sin pila (año 2000) el token nunca parece caducado → join 403 → refresh → ~8 TLS seguidos en el hilo de
    lectura y el server echa a los 30 s. Refrescar el token ANTES de conectar, desde la GUI, con su hilo y cancelar.
16. GuiMicrosoftLogin.cpp:84-91 stopFlow hace delete flow + join: no bloquear el hilo principal (despegar o cancelar).
17. Guardado de cuenta: rechazar también host: (ps2link) además de cdrom0:.
18. MicrosoftAccounts::account() devuelve referencia fuera del mutex: devolver copia.
19. AuthJson/MicrosoftAccount/MicrosoftAuthFlow/GuiMicrosoftLogin compilan en Xbox como código muerto: guardas de
    fichero `#if PLATFORM_PS2` (la Xbox queda pendiente).
20. Medir el coste del CFB8 con chunks contra los 60 fps de referencia (hilo de lectura a prioridad 92 > main).

## 21. SKINS EN PS2 — HECHO POR CLAUDE (commit de "save downloaded skins on the USB"); tú solo: comprobar que la textura carga desde mass: y logs
Buscar skin funciona (minotar por HTTP, log "Online skin downloaded OK"). Al darle a Usar, el log dice
"Online skin saved: xeodeo (apply=1 p2=0)" pero la skin ni se ve en el jugador ni aparece guardada en la lista.
En PS2, SkinManager::getSkinsDir() (SkinManager.cpp:~680) usa la memory card (Ps2MemoryCard rootPath + OPTCRAFT/skins)
y scanCustomSkins mira mc0:/OPTCRAFT/skins. Comprueba en este orden y arregla:
- ¿Se escriben de verdad los .png en la memory card? (writeFile por libmc bajo Ps2IopLock; tamaños; 8 MB de MC).
- ¿listPathEntries funciona sobre mc0:? ¿El selector de skins lista los custom_* en PS2?
- ¿RenderEngine/setEntityTexture puede cargar una textura desde una ruta mc0:/… o mass:/… en PS2?
- DECIDIDO POR EL USUARIO: en PS2 las skins van SIEMPRE a la USB (`Ps2Assets::installDir()/skins`, igual que
  texturepacks) y dejar la memory card solo como respaldo/lectura. Que se vea en el jugador al momento y tras reiniciar.
Añade logs (ruta, bytes escritos, resultado de carga de textura) para poder verlo por el netlog.
  (usuario 03-12: "no se pueden guardar en la MC, debe ser en la USB"). Quitar mc0:/OPTCRAFT/skins como destino en
  SkinManager.cpp:681 y GuiLoadSkinsList.cpp:182 (leer de la MC solo para no perder las viejas). Ojo: rootPath()
  devuelve "mc0:" sin barra y el escaneo mira "mc0:/OPTCRAFT/skins"; con mc1 no se escanea nunca.

## 22. URGENTE PS2 REAL (03-12): con newfeatures.pak las texturas del mundo (pasto…) se pierden y recargan
Claude generó el pak (d6c0e26e, docs/NEWFEATURES.md). Al entrar en un mundo con Bloques 26.3, NewFeatures::loadAssets
(NewFeatures.cpp ~240) sube 4 atlas 256x256 + 12 carteles + 4 armaduras como texturas aparte. En PS2 hay ~1,9 MB
de VRAM para texturas (log: "textures from 1920 KB"): echa al terreno de VRAM y el pasto parpadea/recarga.
Antes (sin el pak) no pasaba. Arregla, midiendo la VRAM en el log:
- Atlas en 8 bits con paleta (PSM-T8, como erluza; 64 KB cada uno) o 4 bits si cabe; nada de RGBA32 en PS2.
- Cargar carteles/armaduras solo al usarse (no 16 texturas de golpe) o meterlos en un atlas.
- Mejor aún: UN solo atlas extra (juntar newfeatures + newfeatures2 si caben en 256x256 T8) — el usuario quiere
  "uno solo, no dos".
- Que el terreno (terrain) tenga prioridad en VRAM y nunca se desaloje por esto.
Si dudas del gestor de VRAM de PS2, pregunta.

## 23. PS2 REAL: muchos aldeanos = lag
El usuario: con muchos aldeanos va lento; pregunta si se está dibujando/calculando el comercio ("la gráfica")
sin abrirlo. Revisa EntityVillager/RenderVillager/MerchantRecipe en PS2: ¿se generan o actualizan ofertas cada tick,
se dibuja algo del comercio, hay strcmp/allocs por tick, o es solo el coste del modelo? Mide (netlog) con 10-20
aldeanos y arregla lo que sea por-tick innecesario. Lo nuestro manda: comercio original, no el de erluza.
22-bis. CORRECCIÓN DE CLAUDE al punto 22: NO es la VRAM. Ps2Texture ya guarda todo en T8 con paleta, protege
    tileAtlas (terreno) de la expulsión, y el netlog no tiene ni un aviso [PS2][vram]. El pak carga bien
    ("atlas=4 atlas2=12 beds=13 items=14 ...", "direct VU1 terrain: ready"). Sospecha: estado de textura entre el
    pase VU1 del terreno (Ps2Vu1TerrainRuntime) y los grupos de atlas externo (Ps2GreedyMesh externalAtlas /
    WorldRendererPs2): tras dibujar un grupo con newfeatures.png queda ligado ese atlas (o su CLUT) y el siguiente
    lote de terreno (pasto) sale con la textura equivocada, parpadeando según el orden de las secciones. Comprueba
    que cada lote de terreno vuelve a ligar terrain + su CLUT, y prueba un mundo 26.3 con y sin bloques nuevos cerca.
    Lo de "un solo .pak" (usuario): opcional, que newfeatures vaya dentro de assets.pak si existe; no es la causa.

## NOTA DE CLAUDE 03-12 tarde (no lo rehagas)
Claude arregló en `wt-ps2-usb` (aún NO está en tu rama; lo pasa Claude cuando se pruebe en la consola, no toques estos ficheros):
- `Ps2IopLock.cpp` + `cmake/ps2.cmake`: `NetManRpcNetIFXmit`/`NetManRpcIoctl` dentro del candado del IOP (arranque colgado).
- `JavaNetwork_ps2.cpp`: `__wrap_ip4_input` comprueba sumas IP/TCP (lwIP del EE no las comprueba; las descargas morían con -0x7180). Probado: descarga entera.
- `texdl/TexDlConvert.cpp/.h`, `GuiTexturePackDownload.cpp`: `TexDl::moveFile` (renameFile de PS2 es un stub), bad_alloc controlado, limpieza de `.pak.tmp`.
Tú sigue con 158: punto 10 ya está (teclado USB desactivado en 764e2b27); haz 4-9, luego 11-20, luego 22-23. Commits pequeños, sin `-a`.

## COMMITS DE CLAUDE YA EN TU RAMA port152-ps2 (léelos con git show antes de tocar esos ficheros)
- 764e2b27 readUrl/postUrl en stub en PS2, 403 ya no es NotFound, teclado USB desactivado (punto 10 HECHO).
- 23336aa8 / f888d0db conectar con tiempo límite (`Ps2Socket::setConnectTimeoutMs`, `connectWithTimeout`, ping a 1500 ms) → tu punto 4 está casi hecho: solo revisa que `ps2TcpConnect` (HTTPS) use lo mismo; no dupliques.
- 89a3a3cd errno viejo: `ps2SocketWouldBlock` mira SO_ERROR; logs de cierre/timeout/ssl_read.
- af057077 skins a la USB (`SkinManager::getSkinsDir`).
- d6c0e26e herramienta newfeatures.pak + docs/NEWFEATURES.md.
- 900f5d40 una petición HTTPS a la vez en PS2 (mutex en ConsoleHttp executeStream) → tu punto 9 está cubierto en ConsoleHttp; solo comprueba que nada abra TLS por otro camino.
- c6ac3a81 ping del multijugador en hilo aparte.
- cd617b93 limpieza de descargas a medias (.dl).
- dd3becab sin ChaCha20 en PS2 + log de la suite.
Si un punto tuyo ya lo cubre uno de estos, dilo en el informe y no lo rehagas.

## REVISIÓN DE CLAUDE de 5344fe10..d940d271 (03-12 noche) — leído entero
Bien en general: refcount TLS, PEM con \0, init de red sin lock en la espera, login PS2-only, cancel, retire() del flujo,
lista de servidores online, el arreglo del pasto (ConnectedTextures sin RenderEngine en el arranque → textura 0) y la
búsqueda de puertas por secciones. Quedan:
24. `World::getEntityByID` (índice hash) está SIN guarda de plataforma: cambia Xbox y PC, y la Xbox está congelada
    ("Xbox pendiente"). Ponlo bajo `#if PLATFORM_PS2` (miembros de World.h incluidos). Igual para
    `EntityAITasks.cpp` (array en pila) y `DataWatcher` fastSlots: o `#if PLATFORM_PS2`, o deja una línea en el informe
    diciendo por qué es seguro en Xbox. Nada de cambiar comportamiento en Xbox sin decirlo.
25. `Ps2TerrainRenderer.cpp` ps2_terrain_end: tras `ps2_render_release_path1()` vuelves a llamar
    `ps2_native_begin_terrain_pass` + invalidate en TODOS los frames, haya o no bloques 26.3. Ponlo solo si
    `runtime.extraMeshRendered`, y mide fps en un mundo sin 26.3 antes/después (referencia 60 fps).
26. Menor: `RenderVillager::renderModel` sobra con el arreglo de `getTextureForDownloadableImage("")`; si lo dejas,
    usa `villager->getEntityTexture()` en vez de rutas fijas (texturas de mods/profesiones extra).
Commit pequeño, sin -a, y al acabar añade al informe 158 una sección "24-26".

## ACEPTADO POR CLAUDE (03-12 noche): 6d557cfa revisado (24-26 bien) y la rama compila. Falta: probar en consola real y que Claude pase lo de wt-ps2-usb (descargas) a esta rama.

## REVISIÓN DE CLAUDE 04-12 (entrega hasta 6d557cfa)
Aceptada. Leído el diff de 6d557cfa entero: guardas PS2-only correctas (DataWatcher fastSlots, EntityAITasks pila,
índice de getEntityByID con verificación de entityId), Xbox/PC sin cambios de layout; restauración de terreno solo si
hubo mallas 26.3; RenderVillager vuelve a RenderLiving. Sin punteros colgando (addObject rechaza duplicados).
QUEDA PENDIENTE (tu nota del punto 4): `ps2TcpConnect` sigue con connect() bloqueante e ignorando el timeout.
Ramas juntadas con wt-ps2-usb en port152-ps2 2c98dd8a (conflicto en JavaNetwork_ps2.cpp: se quedaron tus
platformAuth*). Sin probar en consola todavía.
