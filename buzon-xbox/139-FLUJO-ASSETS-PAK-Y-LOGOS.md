# 139 — Flujo de assets, pak, logos y publicacion (actualizado 09-12-2026)

Documentacion viva. Se extiende cada vez que cambia algo. Si vas a cambiar
PNGs, lanzar una nueva build, subir a consola o poner contenido en el launcher,
leer esto primero.

## 1. Mapa de los datos (data dirs)

Hay VARIOS data dirs. Si cambias un asset solo en uno, el runtime en consola no
lo vera.

### 1.1 Source de assets (lo que viaja al runtime)

Depende de la version:

| Version | Carpeta source (CMake `XBOX_DATA_DIR`) |
|---|---|
| 1.5.2 Xbox | `wt-152-codex/build/xbox-release/port152-data/` |
| 1.5.2 Xbox (rend) | `wt-152-rend/build/port152-data/` |
| 1.2.5 Xbox | `OptiCraftHeritageEdition/data/` |
| PS2 (todas) | `OptiCraftHeritageEdition/data/` (en pendrive, runtime lee `data/` suelto) |

**Regla:** si cambias un PNG, poner el nuevo en TODAS las carpetas source de la
version que te interesa. El script `compilar-y-subir.ps1` NO regenera el pak:
solo compila el XBE y lo sube; los assets son otro rito.

### 1.2 Staging de build (lo que acaba en el ISO montado de xemu)

Al compilar con `cmake --build --preset xbox-release` (o `xbox-release-exp`),
CMake copia los assets del source dir al **ISO dir del build**:

| Preset Xbox | ISO dir |
|---|---|
| `xbox-release` | `wt-build-152/bin/xbox/iso/` |
| `xbox-release-exp` | `wt-build-152/bin/xbox-exp/iso/` |
| `xbox-autotest` | `wt-build-152/bin/xbox-autotest/iso/` |

Esto pasa solo si **no hay** `-DXBOX_ASSETS_PAK` apuntando a un pak. Si lo hay,
se copia el pak y se borra `data/` del ISO (el runtime tiene un pak o loose
data, nunca los dos).

### 1.3 Launcher local (lo que luego instalamos en la consola)

**Ubicacion:** `C:\Users\xeodeo\Downloads\ClassicXboxLoader\downloads\OptiCraft_extracted\`

Estructura:

```
OptiCraft/                         <-- lanzador principal (default.xbe)
  default.xbe                       <-- menu lanzador
  default.tbn                       <-- caratula
  data/                             <-- assets compartidos del lanzador
    assets/                         <-- (menu, legacy/title.png, etc.)
  1.5.2/
    OptiCraft.xbe                   <-- game XBE
    OptiCraft_720p.xbe
    OptiCraft_exp.xbe
    OptiCraft_exp_720p.xbe
    assets.pak                      <-- PAK con todos los assets 1.5.2 (63 MB)
    skins/                          <-- skins extras sueltas
    texturepacks/                   <-- texture packs sueltas
    version.txt
  1.2.5/
    ... mismo esquema
```

El runtime en consola lee **assets.pak** si existe (prioritario) o la carpeta
`data/assets/` suelta. En el launcher la configuracion vigente es con `assets.pak`.

### 1.4 Consola Xbox (la que mira el usuario)

Carpeta: `F:/Games/OptiCraft/<version>/`. Mismo esquema que el launcher. La
subida por FTP solo cambia los archivos que mandes (XBE, pak, skins, lo que
sea).

---

## 2. Como cambiar un asset (PNG, OGG, lang, skin...) y que se vea en consola

**Flujo corto:**

1. Poner el nuevo archivo en la carpeta source de la version (ver 1.1). Nombre
   y ruta relativa exactos (el runtime lo pide por path dentro del zip/pak).
2. Decidir: pak o loose. Casi siempre PAK (lo que usa el launcher).
3. Regenerar `assets.pak` con `pak_tool_gui.py`:

   ```powershell
   python "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\OptiCraftHeritageEdition\scripts\pak_tool_gui.py"
   # GUI: eligir carpeta source -> salida assets.pak
   ```

   O desde CLI python (lo mas rapido en consola):

   ```python
   import sys
   sys.path.insert(0, r"C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\OptiCraftHeritageEdition\scripts")
   import pak_tool_gui as p
   p.pack_folder(
       r"C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-codex\build\xbox-release\port152-data",
       r"C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-build-152\bin\xbox\iso\assets.pak",
       log_cb=print,
   )
   ```

4. Copiar `assets.pak` al launcher local:

   ```
   cp wt-build-152/bin/xbox/iso/assets.pak \
      /c/Users/xeodeo/Downloads/ClassicXboxLoader/downloads/OptiCraft_extracted/OptiCraft/1.5.2/assets.pak
   ```

5. Subir por FTP a la consola:

   ```
   curl.exe -s -S --user xbox:xbox -T assets.pak \
       ftp://192.168.0.3/F/Games/OptiCraft/1.5.2/assets.pak
   ```

6. Reiniciar el juego en la consola (desde el dashboard / lanzador) para que
   relea el pak.

**Nota:** el script `compilar-y-subir.ps1` NO regenera el pak, solo sube los
XBE. Para cambios de asset, este flujo se corre a mano.

---

## 3. Logos del menu principal (OptiCraft <-> Minecraft Edition)

Usuario 28-11: queria que en el main menu se alternaran dos logos cada ~4 s:
el de **OptiCraft Heritage** (el que ya habia) y el de **Minecraft <plataforma>
Edition**.

### 3.1 Archivos

| Rol | Archivo en data (ruta dentro del pak) |
|---|---|
| OptiCraft Heritage (principal) | `assets/legacy/title.png` |
| Minecraft Edition (alterno) | `assets/legacy/title-edition.png` |

Los PNGs **crudos** (sin recortar) van en `buzon-xbox/`:

- `buzon-xbox/logo-ps2-edition.png` — logo PS2 Edition (lo mando el usuario 28-11)
- `buzon-xbox/logo-xbox-classic-edition.png` — logo Xbox Classic Edition (lo mando el usuario 30-11)

Y las versiones recortadas (bbox trim, sin fondo transparente de sobra):

- `buzon-xbox/logo-ps2-edition-cropped.png`
- `buzon-xbox/logo-xbox-classic-edition-cropped.png`

### 3.2 Recorte

Si llega un logo con mucho fondo transparente al rededor, recortarlo con PIL:

```python
from PIL import Image
img = Image.open("logo.png").convert("RGBA")
img.crop(img.getbbox()).save("logo-cropped.png")
```

### 3.3 Logo por plataforma

El PNG `title-edition.png` que va en el pak es DIFERENTE por plataforma:

- **1.5.2 Xbox** -> contenido del `logo-xbox-classic-edition-cropped.png`.
- **1.2.5 Xbox** -> mismo que 1.5.2 (compartir).
- **PS2** -> contenido del `logo-ps2-edition-cropped.png`.
- **Wii** -> pendiente (ningun logo aun).

Ubicacion dentro del source data:

```
<data source>/assets/legacy/title-edition.png
```

### 3.4 Codigo que los dibuja

- `src/net/minecraft/src/legacy/LegacyUiPolicy.h/.cpp`:
  - `legacyUiTitleResourcePath()` -> `/legacy/title.png`
  - `legacyUiTitleEditionResourcePath()` -> `/legacy/title-edition.png`
- `src/net/minecraft/src/legacy/LegacyUiAssets.cpp`:
  - Dos caches (`g_titleTextureCache`, `g_titleEditionTextureCache`).
  - En `legacyDrawTitleTexture()` alterna entre ambas cada `halfCycleMs = 4000`
    (4 s). Si el PNG edition no existe en los assets, muestra solo el principal.

---

## 4. Compilar y subir (ritual estandar Xbox)

Script: `buzon-xbox/scripts-claude/compilar-y-subir.ps1`

Lo que hace:

1. Candado `buzon-xbox/BUILD.lock` (una compilacion a la vez entre Claude, agy
   y OpenCode).
2. `cmake --preset xbox-release` + `--build`: XBE 480p.
3. `cmake --preset xbox-release-exp` + `--build`: XBE experimental (async IO).
4. Copia los XBE a `ClassicXboxLoader/.../OptiCraft/<ver>/`.
5. Hace FTP a `192.168.0.3` con credenciales `xbox/xbox` en
   `F:/Games/OptiCraft/<ver>/`.
6. Reintenta 10 min si la consola no responde (juego abierto).

Lo que **NO hace**:

- Regenerar `assets.pak`. Si cambias un asset, hazlo a mano (seccion 2).
- Compilar PS2 ni Wii. Para eso ver seccion 5.
- Sacar un zip publico. Para eso ver seccion 7.

**Barra de carga del ninja:** el script hace `Tee-Object` del output del
`cmake --build`, asi que ves `[N/157]` en vivo en la terminal (Claude lo
muestra incluso minimizado).

---

## 5. Compilar PS2 (zip publico)

Preset: `ps2-release` en `wt-152-ps2`.

Pre-requisitos:
- Junction `psdevwindows/` en el worktree apuntando al del repo principal:

  ```
  mklink /J "wt-152-ps2\psdevwindows" "OptiCraftHeritageEdition\psdevwindows"
  ```

Compilar:

```powershell
$cm = "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
cd "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-ps2"
& $cm --preset ps2-release
& $cm --build --preset ps2-release
```

Salida: `wt-152-ps2/bin/ps2/usb/MCBETA/OptiCraft.elf` + `data/` en pendrive.

Para generar el .zip publico:

```powershell
$ps2 = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-152-ps2\bin\ps2\usb\MCBETA"
Compress-Archive -Path "$ps2\OptiCraft.elf","$ps2\data" -DestinationPath "buzon-xbox\OptiCraft-PS2-<fecha>.zip"
```

---

## 6. DLC / Modrinth texturepacks

Carpeta en launcher y consola: `<ver>/texturepacks/`.

En 1.2.5 el buscador de Modrinth YA cachea respuestas (`.modrinth-125.txt` en
la carpeta). En 1.5.2 aun va lento: pendiente generar listado en el PC al
compilar y mandar un indice a la consola para que solo baje las imagenes. Ver
`buzon-xbox/estado/modrinth-packs.json`.

**Como funciona hoy:**

1. Consola abre el menu de packs, hace una peticion HTTPS a Modrinth
   (mbedTLS + `Http.cpp`).
2. Recibe lista de ~230 packs, los va listando uno por uno con mini-icono.
3. Si el usuario selecciona uno, baja el `.zip`/`.mcpack` al texturepacks dir.

**Como deberia funcionar (pendiente 1.5.2):**

- Al compilar en el PC, correr un script que llame a Modrinth API, baje la
  lista + iconos chicos, y empaquete un `modrinth-index-152.pak` que vaya con
  el build.
- La consola al abrir el menu lee el pak (instantaneo) y solo baja el `.zip`
  grande cuando se elige uno.
- Pendiente: ubicacion del script y cambio en el client `GuiTexturePackDownload.cpp`.

---

## 7. Ramas (git) a 30-11-2026

Repo: `OptiCraftHeritageEdition/` (origin = OptiJuegos; fork = xeodeo; xbox =
xeodeo xbox classic; usar `xbox` para push, `fork` da 403).

**Ramas vivas:**

- `xbox-unificada` — HEAD del repo principal (merge de todo).
- `port152-int` — **1.5.2 consola** (lo que va al usuario). Rama de Claude.
- `opti30-erluza` — **1.2.5 consola** (lo que va al usuario).
- `agy-mineria` — rama de agy (bot mineria + arreglos encargos 135/136). Se
  cherry-pickea a `port152-int` tras validar.
- `ps3-base`, `ps3-comun` — PS3 (otro chat).
- `wifi-instalar` — launcher con auto-update WiFi.
- `contexto` — respaldo del buzon y memorias (push a `xbox` con
  `sh contexto-respaldo/actualizar-contexto.sh`).

**Worktrees activos:**

| Carpeta | Rama | Rol |
|---|---|---|
| `OptiCraftHeritageEdition/` | `xbox-unificada` | Integracion. |
| `wt-build-152/` | `port152-int` | **1.5.2 Xbox** (Claude). |
| `wt-opti30/` | `opti30-erluza` | **1.2.5 Xbox** (Claude). |
| `wt-152-rend/` | `port152-erluza` | render/experimentos. |
| `wt-152-ps2/` | `port152-ps2` | **PS2 1.5.2**. |
| `wt-125-ps2/` | `opti30-ps2` | **PS2 1.2.5**. |
| `wt-agy-152/` | `agy-mineria` | agy trabajando. |
| `wt-152-codex/` | `port152-claude` | Codex (otra IA). |
| ... | ... | ... |

**Commits recientes 28/30-11 en `port152-int`:**

- `fe6398d6` — Revert designer cohetes de agy (vuelta a presets normales).
- `0bcb1a41` — Weather tormenta aun mas optimizada (radius 5, 16 splashes,
  nubes planas, 1 rayo/frame).
- `3bf804d6` — (revertido) Fireworks designer. No tocar.
- `4fbb02c4` — Weather radio 7 y 28 splashes.
- `471d774a`, `e224ea75`, `3b17e44e`, `d56b9a65`, `6032c347`, `dcffc3c4` —
  Chat autocomplete v1, Skins Halo SKIN_BOX, Chat doble-B base, UDP heartbeat,
  Book sign focus, Enderman gaze eye height.

**Sin commitear en `port152-int` (30-11):**

- Autocomplete v3 (`GuiChat.cpp`: fix de `getNthWordFromCursor` con espacio
  previo + UP/DOWN nav popup + ciclo desde wordStart).
- Logo edition alternado (`LegacyUiPolicy.*`, `LegacyUiAssets.cpp`).
- Vagoneta 422 + mob spawn via huevo (`Item*`, `EntityMinecartMobSpawner.*`).
- Enderman persistencia (`<8` / `>=15` ticks).
- Lluvia tormenta extra agresiva (`EntityRenderer.cpp`).
- Opcion muneco animado (`EnumOptions.*`, `GameSettings.*`, `LegacyVideoOptions.*`).
- B crear mundo (`GuiWorldGameOptions.*`).

---

## 8. Checklist "ya deberia estar por ahi" (lo que el usuario queria tener
   siempre a mano)

- [x] Skill `opticraft` cargada al inicio.
- [x] `buzon-xbox/00-CONTEXTO.md` con traspaso.
- [x] `buzon-xbox/PENDIENTES-TODO.md` lista viva.
- [x] `buzon-xbox/ESTADO-OPTICRAFT.html` regenerable con `estado/generar.py`.
- [x] `buzon-xbox/137-NOTAS-ENDERMAN.md` (cambios del Enderman).
- [x] `buzon-xbox/138-ENCARGO-cohetes-lce-wiiu.md` (encargo rediseno cohetes).
- [x] `buzon-xbox/139-FLUJO-ASSETS-PAK-Y-LOGOS.md` (este).
- [x] Rama `xbox/contexto` con respaldo sincronizable (sh `actualizar-contexto.sh`).

---

## 9. Si vas a continuar este proyecto desde otra IA / otra sesion

1. Cargar skill `opticraft` (describe repos/ramas/consolas).
2. Leer `buzon-xbox/00-CONTEXTO.md` y `PENDIENTES-TODO.md`.
3. Si vas a tocar assets/pak/logos, leer este documento entero.
4. Si vas a compilar, correr `buzon-xbox/scripts-claude/compilar-y-subir.ps1`.
5. Si cambias un PNG, hacer el ritual de la seccion 2.


---

## 10. Inventario de paks, respaldos y cómo rehacerlos (09-12-2026)

El usuario pidió que ningún pak se pierda y que cualquiera (Claude, agy, Codex u otra IA) sepa rehacerlos desde cero.

### 10.1 Qué paks existen y dónde viven

`<launcher>` = `C:\Users\xeodeo\Downloads\ClassicXboxLoader\downloads\OptiCraft_extracted\OptiCraft`

| Pak | Versión | Fuente (lo que se empaqueta) | Launcher local | Consola (FTP) |
|---|---|---|---|---|
| `assets.pak` | 1.5.2 | `wt-152-codex/build/xbox-release/port152-data/` | `<launcher>\1.5.2\assets.pak` | `F:\Games\OptiCraft\1.5.2\assets.pak` |
| `newfeatures.pak` | 1.5.2 (Xbox y PS2) | `tools/make_newfeatures_pak.py` del árbol de código (texturas 26.3 + 1.16.5) | `<launcher>\1.5.2\newfeatures.pak` | `F:\Games\OptiCraft\1.5.2\newfeatures.pak` |
| `assets.pak` | 1.2.5 | `OptiCraftHeritageEdition/data/` (ver 1.1) | `<launcher>\1.2.5\assets.pak` | `F:\Games\OptiCraft\1.2.5\assets.pak` |
| `assets.pak` | PS2 1.5.2 | ver sección 5 y memoria `ps2-assets-pak-siempre` | junto al ELF en la USB | — |

Estado a 09-12-2026. Si algo falla, compara estos tamaños:

- **1.2.5 `assets.pak`:** 57 022 208 B. Es idéntico en el launcher y en la consola, y no se ha tocado en las sesiones de la Nether Update.
- **1.5.2 `assets.pak`:** 79 632 512 B. Antes pesaba 78 740 352 B; los 892 KB de más son los sonidos 1.16.5 de `sound1165`, entre ellos los del strider.
- **1.5.2 `newfeatures.pak`:** 243 840 B con 33 entradas; incluye `strider`, `strider_cold` y `strider_saddle`.

### 10.2 Respaldos

Los respaldos van en `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\respaldo-paks\<fecha>\`, junto con un `MD5.txt`.

El primero es `respaldo-paks\2026-12-09\`:

```
0a224547718aff786545a4931932affa  1.2.5/assets.pak
482d3cbe835b6d6559be2633c83eb981  1.5.2/assets.pak
707cf677a5b7a655637f476af54d9e96  1.5.2/newfeatures.pak
```

**Regla:** antes de sobrescribir un pak en el launcher o en la consola, copia el anterior a `respaldo-paks\<fecha>\` y anota su md5. Así, si un pak nuevo rompe algo, se vuelve al respaldo en dos minutos (copiar y subir por FTP).

### 10.3 Rehacer el `assets.pak` de la 1.5.2

1. **Sonidos 1.16.5.** Los genera el árbol de código (`wt-xbox-igualada`). Hay que llevarlos a la fuente del pak:
   ```
   python -I tools/nether1165/sounds_1165.py
   cp -ru wt-xbox-igualada/data/resources/sound1165/. \
          wt-152-codex/build/xbox-release/port152-data/resources/sound1165/
   ```
   El primer comando baja los sonidos de Mojang, comprueba su SHA-1 y deja los OGG en `data/resources/sound1165`. Sin el segundo, un mob nuevo queda mudo: en Xbox el juego lee `pak://resources/sound1165/...` del `assets.pak`, no del árbol de código.
2. **Empaquetar** con el CLI de la sección 2:
   ```python
   p.pack_folder(r"<proyecto>\wt-152-codex\build\xbox-release\port152-data", r"<salida>\assets.pak", log_cb=print)
   ```
3. **Respaldar, copiar y subir.** Respalda el pak viejo (10.2), copia el nuevo al launcher y súbelo por FTP. Comprueba el md5 al volver a bajarlo: cada fichero se sube y se baja hasta tres veces hasta que el md5 coincida.
4. **Cierra el juego antes de subir.** Con el juego abierto en la consola, el XBE en uso no se puede sobrescribir.

### 10.4 Rehacer el `newfeatures.pak`

En el árbol de código (`wt-xbox-igualada` para Xbox, `wt-152-ps2` para PS2):

```
MC_JAR="<proyecto>/mcp-diff/v263/client.jar" python -I tools/make_newfeatures_pak.py
```

El script deja `newfeatures.pak` en la raíz del árbol y regenera `NewFeaturesData.h`, que debe quedar igual o hay que commitearlo.

- **Xbox:** copia el pak a `<launcher>\1.5.2\` y súbelo.
- **PS2:** cópialo a `bin/ps2/usb/MCBETA/` y a la USB, en `E:\APPS\OptiCraft152\`.

### 10.5 Rehacer el `assets.pak` de la 1.2.5

Se hace con el mismo `pack_folder`, usando como fuente `OptiCraftHeritageEdition/data/` (sección 1.1). Ahora no hace falta: el pak actual es el bueno y está respaldado. Si alguna vez se rehace, compara su tamaño con el respaldo y pruébalo en la consola antes de borrar nada.

### 10.6 Sonidos en PS2

La PS2 solo reproduce `.adp` y `.pcm` (memoria `ps2-audio-adp-only`). Ejecuta el mismo `sounds_1165.py` en `wt-152-ps2`: convierte los sonidos con `adpenc`, los deja en `bin/ps2/usb/MCBETA/data/resources/sound1165/` y regenera `resources.manifest`. Copia esa carpeta y el manifest a la USB.

### 10.5 (10-12-2026) Efectos en PCM dentro del `assets.pak` de la 1.5.2
Desde 837335bd la Xbox lee efectos ya decodificados ("MCPC" + PCM 16 bit, con el mismo nombre .ogg).
Así se quitan los tirones de 40-80 ms al descomprimir cada sonido nuevo. Los .ogg reales siguen funcionando.
- Compilar la herramienta (una vez): `vcvars32` + `cl /O2 /EHsc /arch:IA32 /fp:precise /I external\stb tools\pcm_sfx\pcm_sfx.cpp src\pc\external\stb_vorbis.cpp`
  (o el `.bat` de la sesión). Se compila en x87 a propósito, igual que la consola.
- Rehacer el pak: `python -I tools/pcm_sfx/make_pcm_pak.py <port152-data> <carpeta temporal> <salida assets.pak>`
  Convierte todo `resources/` salvo `music`, `newmusic` y `streaming`. `enderdragon/end.ogg` no cabe y se queda en .ogg.
- Tamaños: el pak PCM pesa 153 806 208 B; el anterior, solo .ogg, 79 632 512 B (md5 482d3cbe…).
  El anterior está respaldado en `respaldo-paks/2026-12-10`. Para volver atrás basta con subir ese pak: el juego nuevo lee los dos.
- Solo es para la 1.5.2 de Xbox, por decisión del usuario. La 1.2.5 y la PS2 no cambian.
