# Encargo 155 para agy — traer funciones de erluza a nuestra 1.5.2 (03-12-2026)

## Para qué
El usuario va a mandar TODA nuestra 1.5.2 (Xbox clásica + PS2) a erluza como rama aparte de su repo
(bolha.dev/erluza/OptiCraftHeritage). Antes queremos que nuestra 1.5.2 tenga lo que la suya tiene y la
nuestra no. Contexto completo: `buzon-xbox\153-APORTES-ERLUZA-03-12.md` (análisis) y
`buzon-xbox\154-COLA-TRAER-DE-ERLUZA.md` (cola). Léelos enteros.

## Regla del usuario: Xbox y PS2 iguales
El usuario quiere llegar muy lejos con la Xbox clásica y la PS2 a la vez. Lo que sea JUEGO (contenido, menús,
mundos) va para las dos (sin guarda de plataforma, o con la parte de Xbox hecha también). Solo lo que es
hardware de una consola (USB de PS2, memory card, IOP) va con `#if PLATFORM_PS2`. Si dudas a cuál de los dos
casos pertenece algo, pregunta (ver abajo).

## Tu árbol (solo este)
- Worktree: `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-ps2`, rama `port152-ps2`.
  Tiene el código de Xbox y de PS2 de la 1.5.2. Claude NO toca este árbol mientras trabajas.
- NO tocar: `wt-build-152`, `wt-opti30`, ni nada de `OptiCraftHeritageEdition` salvo LEER de git.
- No hagas `git reset`, `checkout` de ficheros ajenos ni `git add -a`/`git commit -a`: hay ficheros sin commit que
  no son tuyos (p. ej. `xbox-spike/netlog.txt`). Siempre `git add <ficheros que tocaste>`.
- Nunca `git push`.

## Código de erluza
Está como objetos git en el repo `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\OptiCraftHeritageEdition`,
ref `erluza/main` (base 1.2.5, SIN historia común con la nuestra: se adapta a mano, no hay cherry-pick).
- Ver un fichero: `git -C "<ese repo>" show erluza/main:src/net/minecraft/src/WorldPackReader.cpp`
- Ver commits: `git -C "<ese repo>" log erluza/main --oneline -- <ruta>`
Antes de copiar, compara con lo que ya tenemos (Ps2SaveStorage, MassSavePS2, Ps2MemoryCard, Ps2IrxLoader,
Ps2NetLog, ProtocolTranslator340...). Adapta a nuestras APIs; no dupliques.

## Qué hacer AHORA: puntos 1, 2 y 3 de la cola (en orden, uno a uno)
1. **Importar mundos Java desde la USB** (erluza e363820a + 574be913): WorldPackReader, legacy/GuiImportWorldList,
   legacy/GuiConfirmWorldImport (+ GuiFileBrowser/FileBrowserPaths solo si hacen falta en PS2; nada de SDL/PC)
   y el botón "Importar mundo" en `legacy/LegacyPlayGameScreen.cpp`, solo PS2.
2. **Teclado y ratón USB en PS2**: `ps2/input/Ps2UsbInput` de erluza + carga de ps2kbd/ps2mouse irx.
3. **Distancia de visión ajustable en PS2**: `platform/world/ViewDistancePolicy` y sus consumidores (Config,
   RenderGlobal, EntityRenderer, WorldClient, ChunkMemoryPolicy, GameSettingsBackend_PS2, Ps2CoreTuning).
   En Xbox las funciones devuelven EXACTAMENTE las constantes de hoy (no cambiar nada en Xbox).
Al acabar el 3, PARA. Los puntos 4-8 serán otro encargo.

## Reglas técnicas (trampas conocidas)
- Guardas de plataforma: `#if PLATFORM_PS2` / `#if PLATFORM_XBOX` (son macros con valor 0/1). NUNCA
  `#if defined(PLATFORM_PS2)` (en Xbox también está definida, a 0).
- Todo lo que hable con el IOP (fio, audsrv, libmc, sockets ps2ips) pasa por el candado
  `src/ps2/system/Ps2IopLock.cpp` con `-Wl,--wrap` (lista en `cmake/ps2.cmake`). Si añades un cliente nuevo
  (libkbd, libmouse para el punto 2), envuelve sus llamadas igual. Sin eso la PS2 REAL se cuelga (PCSX2 no lo enseña).
- No cambiar la generación del mundo, nunca /fp:fast ni nada que altere el terreno de una semilla.
- Rendimiento de referencia PS2: no bajar la distancia por defecto ni los fps actuales.
- Textos de la interfaz en español e inglés con el patrón de "Opciones de juego..." en
  `src/net/minecraft/src/legacy/LegacyCreateWorldScreen.cpp`.
- Comentarios del porqué en el código ("From erluza <hash>: ...").
- Un commit por punto, mensaje en inglés, terminando en `Co-Authored-By: Gemini <agy>`.

## Compilar (una compilación a la vez)
1. Crea `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\BUILD.lock` (si ya existe, espera).
2. PowerShell:
```
$w="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-ps2"; $env:PS2DEV="$w/psdevwindows"; $env:PS2SDK="$w/psdevwindows/ps2sdk"; $env:PATH="$w\psdevwindows\ee\bin;$w\psdevwindows\ps2sdk\bin;$w\psdevwindows\bin;$w;$env:PATH"; & "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" --build "$w\build\ps2-release"
```
   Sale bien si imprime `text_bytes=...`. Si añades .cpp y no los recoge, añádelos a la lista de CMake.
3. Borra BUILD.lock.
Cada punto debe compilar antes de su commit. Ficheros nuevos de datos (irx, png) cópialos también a
`wt-152-ps2\bin\ps2\usb\MCBETA\data\...` y, si existe la USB, a `E:\APPS\OptiCraft152\data\...`.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Si algo no está claro (qué versión de una función quedarse, si algo rompe Xbox, si un fichero de erluza no
encaja, si falta un irx...), NO adivines: escribe en tu pantalla UNA línea que empiece exactamente por
la marca de duda: las palabras PREGUNTA y AGY unidas por un guion, y dos puntos, seguidas de tu pregunta
corta. Luego ESPERA en el prompt sin seguir con ese punto. Claude la verá y te contestará por la terminal.

## Informe y señal de fin
- Tras cada punto: actualiza su fila en `154-COLA-TRAER-DE-ERLUZA.md` (estado = "hecho <hash>, sin probar").
- Al final escribe `buzon-xbox\155-INFORME-agy.md`: por punto, qué trajiste, qué dejaste fuera y por qué, hash,
  resultado de la compilación, y cómo lo prueba el usuario en la PS2 real.
- Señal de fin en tu pantalla: la palabra ERLUZA, luego 1-3, luego LISTO y el hash del último commit.
