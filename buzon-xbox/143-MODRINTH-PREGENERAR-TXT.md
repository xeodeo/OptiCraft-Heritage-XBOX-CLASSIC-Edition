# 143 — Pregenerar txt de Modrinth (anotado, por hacer)

## Petición del usuario (30-11)

Xbox clásica, pestaña "Para 1.2.5" (y 1.5.2) de descarga de packs de
texturas desde Modrinth:

- ~244 packs filtrables para 1.2.5
- ~266 packs filtrables para 1.5.2

Commit `61c98c7` (en alguna rama Xbox) ya pasó de "1 a 1" a "3 a la vez" y
guarda respuestas en `texturepacks\.modrinth-<ver>.txt`. La segunda vez
sale al instante. Pero la **primera** carga sigue lenta y hay que ver la
etiqueta "buscando más X/Y".

Idea del usuario: **pregenerar yo mismo esos txt** (con el PC, mucho más
rápido que la Xbox) y meterlos en el pack de assets. Así la Xbox nunca
carga la primera vez.

Pista: `C:\Users\xeodeo\Desktop\xeolauncher - Acceso directo.lnk` tiene el
código del launcher que ya ayudé a crear — "por ahí debe estar el código".

## Por hacer

1. Resolver el lnk → ver código del xeolauncher (dónde vive, dónde está la
   lógica Modrinth).
2. Encontrar la función que filtra packs por versión (probablemente filtra
   `supported_game_versions` de la API Modrinth v2 projects/search).
3. Replicar el filtro en un script PC, guardar el resultado en
   `texturepacks\.modrinth-1.2.5.txt` y `.modrinth-1.5.2.txt` con el mismo
   formato que espera la Xbox.
4. Meter los dos txt en el pack assets Xbox (data/texturepacks/) y en el
   `assets.pak`.
5. Build + subir por FTP. En consola comprobar que la pestaña sale al
   instante y sin barra "buscando más".

Formato del txt: el usuario dirá el que use la Xbox cuando llegue el
momento, o se lee del commit 61c98c7.

Prioridad: no inmediata. Después de terminar lo de PS2 iconos (142) y las
opciones Mods de PS2 (tarea 2).
