# 163 — Informe: mods de erluza portados (04-12)

Árbol `wt-152-ps2`, rama `port152-ps2`. Compila `ps2-release` y también `xbox-release` (ISO generada).
Sin push.

## Commits
- `42766187` Server Utils: lista de jugadores (de erluza d9ac343f)
- `f27feaa0` Mods: AutoLogin y reproductor de música PS2 (de erluza 574be913 / 0f1c6ed5)

## 1. Lista de jugadores (GuiPlayerList)
Ficheros: `GuiPlayerList.{h,cpp}` (nuevo), `GuiSlot.{h,cpp}` (scrollBy/getVisibleRowCount/canScrollUp/Down),
`ServerNBTStorage.h` (playerNamesRevision), `ProtocolTranslator340.{h,cpp}` (statusToNative lee players.sample,
máx. 256 nombres de 32 car.), `ProtocolTranslator340IO.{h,cpp}` (pollStatus con salida opcional de nombres),
`GuiMultiplayer.{h,cpp}` (rellena/limpia nombres en cada ping, openPlayerList, botón del mando),
`GuiSlotServer.cpp` (aviso en la fila).
- Adaptado: erluza tenía un botón de fila para ratón; aquí se abre con el mando. El aviso «R1: N» (PS2) /
  «Black: N» (Xbox) solo sale en la fila si el servidor mandó nombres; los servidores viejos (0xFE) no
  mandan nada → sin aviso, y si se abre la lista dice «Este servidor solo manda el número de jugadores».
- Los nombres se borran antes de cada ping (no se ven jugadores que ya se fueron).
- Con interfaz Legacy no se pintan los botones Anterior/Siguiente/Volver; sale la fila de iconos.

**Mando** (con el mod Server Utils activado, en la lista de servidores, fila seleccionada):
- PS2: **R1** abre la lista. Dentro: L1/R1 o cruceta arriba/abajo = página; Círculo (o X/Triángulo) = volver.
- Xbox: **Black** abre la lista. Dentro: White/Black o cruceta = página; B (o A/Y) = volver.
- (Cuadrado / X sigue abriendo la ficha de información como antes.)

## 2. AutoLogin
Ficheros: `src/mods/autologin/AutoLoginMod.{h,cpp}` (nuevo), `IMod.h` (hook onChatMessageReceived),
`ModManager.{h,cpp}` (reparto del chat + registro), `NetClientHandler.cpp` (handleChat avisa a los mods).
- Mod compilado, **desactivado por defecto** como los demás. Responde a «/register…» o «/login…» (y
  «register with»/«login with») con la contraseña guardada, como mucho una vez cada 5 s.
- Ajustes con la API nuestra (hasConfigScreen/createConfigScreen), campo con GuiTextFieldSelector para
  que la cruceta llegue a él; en consola abre el teclado virtual; Enter del teclado confirma.
- Config `config.txt` (`password=...`): en PS2 en `<carpeta de instalación en la USB>/mods/autologin/`,
  nunca en la memory card (si fuera disco, cae en la carpeta mods normal). En Xbox/PC en `<mods>/autologin/`.
  Se lee al primer uso, no en el arranque (en el arranque la carpeta USB aún puede no estar resuelta).
  No se reescribe si la contraseña no cambia.
- Logs: un INFO solo cuando manda /login o /register (sin la contraseña), y WARN si no puede guardar.

**Mando:** Mods → catálogo → Auto-Login: X / A activa; **Triángulo / Y** abre ajustes → X/A sobre el
campo abre el teclado → escribir contraseña → Enter (o «Hecho»). Círculo/B también guarda al salir.

## 3. Reproductor de música PS2
Ficheros: `src/mods/ps2playlist/{Ps2PlaylistMod,GuiPs2Playlist}.{h,cpp}` (nuevo, solo `PS2_PLATFORM`),
`SoundManager.h` + `SoundManager_PS2.cpp` (getMusicFiles, playMusicTrackReplacing, stopMusicTrack,
currentMusicTrack, solo PS2), registro en `ModManager.cpp` bajo `#ifdef PS2_PLATFORM`.
- **Desactivado por defecto.** Sin el mod la música va exactamente como antes.
- Por qué no duplica: solo hay un Ps2MusicStream y `start()` para el anterior; la canción elegida
  sustituye a la que suena. Lo que duplicaba en 151 era la rotación aleatoria propia de erluza
  (Ps2MusicLibrary + setRandomPlaybackSuppressed) corriendo junto a la nuestra: **eso no se trae**.
  Tras la canción elegida vuelve la rotación normal con su pausa habitual (10-20 min).
- La lista sale del pool de música que el SoundManager ya registró al arrancar (music + newmusic,
  solo .pcm/.wav): abrir el reproductor no lee nada de la USB. Por eso se quitó «Triángulo = refrescar».
- Si hay un disco de tocadiscos sonando o el volumen de música está a 0, no reproduce y lo dice.

**Mando (PS2):** activar «PS2 Music Player» en Mods. En un mundo: **Select + L2 + R2** abre el
reproductor. Cruceta arriba/abajo = elegir, L1/R1 = página, **X** = reproducir, **Cuadrado** = parar,
**Círculo** = volver.

## Qué quedó fuera
- Ps2MusicLibrary de erluza (escaneo propio de carpetas y rotación aleatoria propia): causa de la doble música.
- AutoLogin como .ochpack: aquí es mod compilado (el mapeo de pack no hace falta, el registro integrado ya existe).
- El botón de fila con ratón de GuiPlayerList (en PC no hay atajo; se abre con mando).
- No probado en consola real ni en emulador (solo compilado PS2 y Xbox).
