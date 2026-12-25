# 222 — Clips de vídeo para TikTok desde xemu (19-12-2026)

Resultado: `video-tiktok\clips\` (entrada, andar, accion, vuelo-jungla, vuelo-rio, despegue-rio) + tomas crudas en
`clips\crudo\`. Build: **1.6.4** (wt-164, rama port164, commit 6a78a197), preset de autotest `build\xbox-test208`
(AUTOPILOT=ON, ASYNC_CHUNK_IO=ON → es la "exp"), salida en `wt-164\bin\xbox-autotest\`. 640x480 (default.xbe),
render x3 en xemu.

## Pasos (comandos exactos)
1. Candado: crear `buzon-xbox\BUILD.lock`.
2. Compilar autotest 1.6.4:
   ```
   $env:XBOX_XDK_ROOT="<top>\xdk\5849\sdk\XDK\xbox"; $env:XBOX_MSVC_ROOT="C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\MSVC\14.44.35207"; $env:XBOX_WINSDK_ROOT="C:\Program Files (x86)\Windows Kits\10"
   & "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" --build "<top>\wt-164\build\xbox-test208"
   ```
3. ISO propia (el iso\ de test208 trae `autoconnect.txt` que entra a un servidor): copiar `wt-164\bin\xbox-autotest\iso`
   a una carpeta, borrar `autoconnect.txt`, añadir `autopilot.txt` = `0 - 0 0 0 0` y `nominimap.txt`, y
   `xbox-tools\artifacts\extract-xiso.exe -c <carpeta> OptiCraft164-tiktok.iso`. Ya hecha: `video-tiktok\grabacion\OptiCraft164-tiktok.iso`.
4. Render x3: añadir a `C:\RetroXeo\emulators\xemu\xemu.toml` (con copia antes y restaurarla después):
   `[display.quality]` / `surface_scale = 3`.
5. `xemu.exe -dvd_path "<iso>" -gdb tcp:127.0.0.1:1235`
6. Mando en vivo: `python video-tiktok\grabacion\seq.py <wt-164>\bin\xbox-autotest\OptiCraft.exe.map "ms botones lx ly rx ry" ...`
   (usa livepad.py; cada paso se mantiene ms). Grabar a la vez:
   `powershell -File video-tiktok\grabacion\grabar-xemu.ps1 -Out x.mp4 -Seconds 15` (PrintWindow → ffmpeg crudo, 30 fps,
   funciona con la ventana tapada; si está minimizada la restaura al fondo sin quitar el foco). Ver: `grabar\cap.ps1 -Out x.png`.
7. Cortar con ffmpeg (`-c:v libx264 -preset slow -crf 18 -pix_fmt yuv420p -r 30 -an`). Cerrar xemu, restaurar toml, borrar candado.

## Trampas aprendidas
- **ry positivo = mirar ABAJO**, ry negativo = arriba (al revés de lo que parece en 129). ly -1 = adelante.
- Los `tap` de livepad se pierden ~50% si van seguidos: dejar ≥1,3 s entre pulsaciones de menú y comprobar con captura.
- Cada escritura por GDB para la VM un instante; a veces se queda PARADA (timeout en gdbpeek) → fotogramas congelados en
  la grabación. Arreglo: mandar otro `seq.py <map> "50 - 0 0 0 0"` (hace `c`). Revisar siempre la hoja de fotogramas.
- Volar en creativo: A,A con 90 ms entre medias (dentro de seq.py, no con dos procesos). Bajar = LS. RT rompe, LT pone,
  WHITE/BLACK cambian de ranura. Y = inventario creativo con TMI (Day/Noon/Night/Rain), cursor con stick izquierdo.
- Andar a ciegas acaba en el río o contra un árbol: mejor tomas cortas mirando antes con captura.
- gdigrab por título también funciona (no da negro) pero pilla el ratón y falla si minimizan xemu; por eso PrintWindow.
- 720p no sale en xemu sin dashboard/EEPROM HDTV; se grabó 640x480 a x3 (1280x960 de ventana).
- Se desmarcó "Pistas en pantalla" (Opciones → OptiCraft Options) en el HDD de xemu para que no salgan los botones;
  volver a marcarla si hace falta.
