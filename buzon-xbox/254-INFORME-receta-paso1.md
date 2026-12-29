# 254 — Informe del paso 1: recetas y armador de referencia en el PC (28-12)

**Resultado:** con 5 recetas y los archivos oficiales se rehacen `newfeatures.pak` entero y los 4 `assets.pak`, menos 443 archivos
(1.2.5) o 450 (las otras) que no tienen origen oficial. 0 diferencias en lo rehecho. Nada commiteado, subido ni probado en consola.

Todo está en `254-datos/receta/`: `generar.py`, `armar.py`, `comparar.py`, `medir.py`, `llenar_cache.py`, `probar.sh`, y en `recetas/`
las 5 `.receta`, `sin-origen.txt` (solo nombres y tamaños) y `nuestros/` (15 archivos del proyecto, 125 KB).

## Comprobado
| .pak | entradas | rehechas | sin origen | receta |
|---|---|---|---|---|
| 1.2.5 | 1295 | 852 | 443 (12,85 MB) | 88 KB |
| 1.5.2 | 2513 | 2063 | 450 (15,76 MB) | 350 KB |
| 1.6.4 | 2591 | 2141 | 450 (15,76 MB) | 436 KB |
| 1.7.10 | 2592 | 2142 | 450 (15,76 MB) | 637 KB |
| newfeatures | 33 | 33 | 0 | 45 KB |

- Sonidos, copias e idiomas: mismos bytes. PNG: mismos píxeles, también los RGB de los transparentes (32 de ellos con otra compresión, contando los 5 .pak).
- El armador solo usa la receta y la caché: ni índice del zip ni índices de Mojang. Comprueba el SHA-1 de cada pieza y de cada resultado.
- Una receta con una casilla cambiada o un rango un byte más corto se rechaza (probado).
- Cada entrada se encuentra buscando como el juego (bisección por hash).
- Contra los servidores reales: 87 rangos pedidos, 2926 piezas con su SHA-1 bien; los 854 objetos existen con su tamaño (HEAD),
  todos por **una sola conexión** abierta.
- Texto libre en las recetas: solo 4 líneas distintas, todas del proyecto: 3 comentarios y un splash añadido,
  **"I love weed smoke everyday"**. Saldría en la receta pública; decide si se queda.

**Los 15 sonidos de bruja y espinas: encontrados.** Están en el índice oficial de la 1.9 (`entity/witch/ambient1-5`, `death1-3`, `hurt1-3`
y `enchant/thorns/hit1-4`), con el mismo SHA-1 que los del repo. No están en los de 1.7.10 ni 1.8.

## Formato (detalle en la cabecera de `comun.py`)
Texto, un registro por línea, máximo 147 caracteres: se lee con un búfer de 512 bytes. `S` jar, `R` rango que pedir, `P` archivo dentro del
jar (posición ya calculada), `O` objeto, `N` nuestro. Entradas: `C` copia, `A` sonido, `H` hoja + líneas `B` (copiar, superponer, ampliar,
teñir cama o cartel), `T` texto + líneas (tramos de líneas de los .lang oficiales).

## Sin origen oficial (NO está en la receta)
**Hecho por el proyecto** (sí va, como NUESTRO): los 13 PNG de `resources/base_extras` que usan estos .pak (cursor, `newmainmenu/*`, logo2,
logo3, title) y las 2 listas .txt de newfeatures, que el juego no lee. (`buttons_ps2.png` no está en ninguno.)

**De consola o de terceros.** Mirado en el código de 1.7.10. **No he visto ninguno que cierre el juego**, pero no se ha ejecutado:

| Archivos | MB | Si falta | Código (`wt-1710/src/`) |
|---|---|---|---|
| `legacy/tutorial` (10) | 11,43 | Mensaje "Missing assets/legacy/tutorial" | `net/minecraft/src/legacy/LegacyTutorialWorld.cpp:55` |
| `legacy/panorama.png` | 0,26 | **Fondo de los menús a cuadros**: no pregunta si existe | `legacy/LegacyPanorama.cpp:162` |
| Otros panoramas (5) | 1,04 | Usa el de día, que tampoco está | `legacy/LegacyPanorama.cpp:138` |
| `panorama_console.png` | 0,26 | Nada: no lo usa nadie | — |
| `title-xbox.png` | 0,21 | Logo de Java o texto "OPTICRAFT" | `GuiMainMenu.cpp:840`, `NewMainMenu.cpp:182` |
| `title-edition.png` | 1,52 | Nada: en Xbox no se dibuja | `legacy/LegacyUiAssets.cpp` (`:111`) |
| `logo1.png` | 0,02 | Se salta | `legacy/startup/StartupPresentation.cpp:312` |
| `gui/save_chest`, `save_arrow` | 0,003 | **Icono de guardado a cuadros** | `GuiIngame.cpp:576` |
| `gui/buttons_xbox`, `legacy/crafting_icons` | 0,03 | Nada: van dentro del XBE | `TexturePackBase.cpp:45` |
| tickbox (2), tick, pointer_panel, scroll_down | 0,01 | Dibujo simple o no sale | `legacy/LegacyUiTexture.cpp:20` |
| `skins` (60) y `skins/packs` (352) | 0,52 | El jugador sale como Steve; **vistas previas a cuadros** | `skin/SkinManager.cpp:1474`, `skin/GuiSkinSelector.cpp:1169` |
| `skins/default_pack.png` | 0,10 | Portada a cuadros | `skin/GuiSkinSelector.cpp:1768` |
| `ctm.png` (OptiFine) | 0,01 | Sin cristal ni librerías unidas | `ConnectedTextures.cpp:150` |
| `template.natural.properties` (OptiFine) | 0,002 | Nada: el juego lee otro nombre | `NaturalTextures.cpp:56` |
| `resources/legacy` (5) | 0,04 | Menús sin esos sonidos | `platform/audio/SoundManager_XBOX.cpp:935` |
| `newmusic/falorito.ogg` | 0,16 | Nada: es Opus y ya se salta | `SoundManager_XBOX.cpp:705` |

- **Arreglo previo recomendado, en las 4 versiones:** preguntar `hasResource()` antes de dibujar el panorama, el icono de guardado y las
  vistas de skins. El menú ya sabe usar el fondo de Java (`GuiMainMenu.cpp:810`), y ese sí es oficial.
- `LegacySteve` (3 PNG) sí sale de un jar oficial y va en la receta.
- **Aviso:** `buttons_xbox` y `crafting_icons` van dentro del XBE y del código (`XboxButtonAtlasPng.h`, `LegacyCraftingIconsPng.h`). Quitarlos
  del .pak no los quita de lo que se publica.

## Cuánto hay que bajar
| | de los jar (rangos) | jar enteros | objetos | total |
|---|---|---|---|---|
| 1.2.5 | 2,6 MB (4) | 21,0 | 37,5 MB (274) | 40,2 MB |
| 1.5.2 | 4,1 MB (22) | 31,4 | 54,5 MB (777) | 58,6 MB |
| 1.6.4 | 4,3 MB (30) | 35,9 | 56,1 MB (849) | 60,5 MB |
| 1.7.10 | 4,4 MB (30) | 35,9 | 56,1 MB (849) | 60,5 MB |
| newfeatures | 0,6 MB (35) | 61,6 | 0 | 0,7 MB |

Los objetos casi no cambian: 854 distintos (56,1 MB) entre las cuatro. Los 777 de la 1.5.2 están en la 1.7.10.

## Diseño del paso 2
1. **Memoria: unos 3 MB de pico, calculado.** Lo mayor es un sonido: `wither/spawn.ogg` ocupa 2,02 MB decodificado antes de reducirlo
   (9 pasan de 1 MB). Una hoja de 512x256 pide 1,5 MB (lienzo, imagen origen y PNG). Textos, 250 KB. Las copias (hasta 4,6 MB) van por
   trozos de 64 KB. **La RAM libre del lanzador no está medida**: imprimir `GlobalMemoryStatus` es lo primero.
2. **Orden:** leer tablas; bajar los rangos de los jar a un temporal (4 MB); hacer lo nuestro, copias, hojas e idiomas de los jar; y al final
   los objetos en una pasada, de menor a mayor. La receta ya viene en ese orden (los idiomas que usan objetos caen en esa última pasada).
3. **Escritura:** hueco para cabecera, tabla y nombres (tamaño conocido por la receta), datos detrás y la tabla al final. El juego no exige
   orden en los datos. Se escribe en `assets.pak.part` y se renombra al acabar.
4. **Reanudar:** un diario con 8 bytes por entrada (posición y tamaño), escrito después de sus datos. Al volver, se cortan los datos tras
   la última entrada completa y se sigue. Si cambia el SHA de la receta, se empieza de cero.
5. **Red:** el lanzador usa HTTP/1.0 y cierra tras cada archivo (`XboxLauncherWifi.cpp:135`): serían unas 850 negociaciones TLS. Hace falta
   HTTP/1.1 con conexión abierta, Range y aceptar el 206 (hoy todo lo que no sea 200 es error, `:176`). Los HEAD desde el PC tardaron 0,1 s
   cada uno, unos 85 s solo de espera.
6. **Otros choques con el lanzador:** `memorySink` corta en 256 KB y la receta de 1.7.10 pesa 637 (que vaya a disco); y el .pak armado no
   tendrá el SHA-256 del manifiesto, así que hay que apuntar el de la receta en `instalado.txt`.
7. **Conviene simplificar:** PNG sin comprimir (sobra el compresor; ~1 MB más por .pak); reducir el sonido mientras se decodifica (el pico
   baja a menos de 1 MB); y **aprovechar el `assets.pak` de otra versión ya instalada**: de 1.5.2 a 1.7.10 quedarían unos 6 MB por bajar.

## No comprobado
- Que el juego arranque y se vea bien con estos .pak reducidos. Es la prueba que haría antes del paso 2 (xemu, 1.7.10).
- Que la Xbox decodifique los sonidos con los mismos bytes que `pcm_sfx.exe`. Si no, se comprueba solo el SHA-1 del .ogg.
- Tiempos en la consola, RAM libre del lanzador y la reanudación (solo diseñada).
- La columna "si falta" sale de leer 1.7.10. En 1.2.5, 1.5.2 y 1.6.4 solo miré que panorama, guardado, portada de skins, tutorial y ctm
  hacen lo mismo. La 1.2.5 usa `title.png`, que es nuestro.
- El lanzador no verifica el certificado (`XboxTls.cpp:69`): los SHA-1 protegen lo de Mojang, pero no la receta.

## Repetirlo (Git Bash, desde `254-datos/receta/`; unos 3 minutos)
```sh
R="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico"; T=<carpeta temporal>
P=/c/Users/xeodeo/Downloads/ClassicXboxLoader/downloads/OptiCraft_extracted/OptiCraft
EXE="$R/wt-xbox-igualada/tools/pcm_sfx/pcm_sfx.exe"
python -I llenar_cache.py $T/cache "$R/mcp-diff" /c/Users/xeodeo/Downloads/xeolauncher/assets
python -I generar.py $T/cache $P "$R/wt-1710" "$EXE" recetas
sh probar.sh $T/cache $P "$EXE" $T/paks
python -I medir.py recetas $T/cache --red
```
