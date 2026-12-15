# 163 — Encargo: los últimos mods de erluza (04-12)

Pedido del usuario 04-12: «si eso de erluza es mod, pásalo». Es lo último que falta de erluza (no tiene commits
nuevos desde 7b484725, 24-11; la lanza ItemSpear ya está, vino con los bloques 26.3).

## Dónde
- Árbol: `wt-152-ps2` (rama `port152-ps2`). Debe compilar para PS2 y Xbox (guardas `#if PLATFORM_PS2` con valor).
- Código de erluza: `git -C OptiCraftHeritageEdition show erluza/main:<ruta>` (base 1.2.5, sin historia común: a mano).

## Qué
1. **AutoLogin** (`src/mods/autologin/AutoLoginMod.{h,cpp}`): manda `/login <contraseña>` al entrar en servidores
   con AuthMe. Pantalla de ajustes con GuiTextField (teclado virtual en PS2/Xbox). Config en
   `<mods>/autologin/config.txt`. En PS2 esa carpeta debe ir a la USB, nunca a la memory card (ver regla
   «PS2: descargas a la USB»). Registrarlo en ModManager como los demás mods compilados.
2. **Lista de jugadores** (`src/net/minecraft/src/GuiPlayerList.{h,cpp}` + los botones de Server Utils en la lista
   de servidores): ya tenemos `src/mods/serverutils/` pero NO GuiPlayerList. Traer la pantalla y el botón de la fila
   (players.sample del ping moderno, Translator340Connection::pollStatus). Los servidores viejos (0xFE) no mandan
   nombres: el botón no sale o la lista dice que no hay datos. Mando: que se pueda abrir con el pad (mira cómo
   GuiMultiplayer maneja los botones de fila en PS2/Xbox).
3. **Reproductor de música PS2** (`src/mods/ps2playlist/`): SOLO como mod desactivado por defecto. Ojo: en 151 se vio
   que duplicaba la música (nuestro SoundManager ya pone música como el original). Con el mod activo debe sustituir
   a la música normal, nunca sonar las dos. Usar Ps2MusicStream (respeta Ps2IopLock y ps2MusicIoQuiet). Si no se
   puede hacer sin duplicar, déjalo fuera y explícalo en el informe.

## LO NUESTRO MANDA
No tocar nada fuera de esto. Comentarios WHY «from erluza <commit>» en lo traído. Sin logs nuevos ruidosos.

## Trampas
- Candado `buzon-xbox/BUILD.lock` para compilar; cmake de VS 2022:
  `C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`
  `--build --preset ps2-release` (en `wt-152-ps2`). Nunca /fp:fast.
- `git add <fichero>` uno a uno, nunca `-a`; no tocar `xbox-spike/netlog.txt`. No push.
- Usar Edit para C++ (los heredocs de Python rompieron cadenas antes).

## Aceptación
- `ps2-release` compila sin errores. Commit(s) en port152-ps2.
- Informe en `buzon-xbox/163-INFORME.md`: ficheros, qué se adaptó, qué quedó fuera y cómo se usa con el mando.
