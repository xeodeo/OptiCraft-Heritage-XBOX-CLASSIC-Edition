---
name: opticraft
description: Skill suprema del proyecto OptiCraftHeritageEdition (Minecraft Java 1.2.5 y 1.5.2 porteado a Xbox clásica original y PS2, con derivados PS3/3DS). Inventario completo de repos (locales y remotos), ramas, worktrees, buzón numerado, consolas reales, scripts de compilar/subir, mods portados, SDKs, servidores de prueba y modismos del usuario. Cárgala SIEMPRE y como primer paso antes de tocar cualquier cosa del port (código Minecraft, compilar, probar, consultar estado, portar algo de LCE, mirar logs, actualizar contexto). Debió existir desde el inicio del proyecto.
---

# OptiCraft Heritage Edition — Skill suprema

Base: fork C++ de Minecraft Java **1.2.5** (erluza) y **1.5.2** (port propio) a **Xbox clásica**, con derivaciones a PS2 y PS3. Mas de dos meses de trabajo encima. Esta skill es la fuente única de verdad del proyecto.

## 1. Directorio raíz

**`C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\`** (ruta con espacios; siempre comillarla).

```
OptiCraftHeritageEdition\    <-- repo principal, rama HEAD xbox-unificada
wt-build-152\                <-- worktree 1.5.2 activo (port152-int)
wt-opti30\                   <-- worktree 1.2.5 activo (opti30-erluza)
wt-152-rend\                 <-- render/experimentos 1.5.2 (port152-erluza)
wt-152-* (12 mas)            <-- worktrees de ramas port152-* (admin, blq, mp, choco, ui, ...)
wt-125-* (7)                 <-- worktrees de ramas opti30-* (admin, mp, ps2, skin, tex, ui, mods)
wt-agy-152                   <-- worktree de agy (agy-mineria)
wt-build-125                 <-- worktree 1.2.5 (detached HEAD, build)
wt-152-codex                 <-- worktree port152-claude
wt-ps3, wt-ps3-agy           <-- PS3 (ps3-base, ps3-comun)
wt-wifi                      <-- wifi-instalar (lanzador con Update)
wt-xbox-igualada             <-- 1.5.2 OFICIAL (xbox-igualada-0612)
wt-164                       <-- 1.6.4 (port164)
wt-agy-escudo                <-- agy (ramas agy-*)

buzon-xbox\                  <-- buzon del proyecto: 269 entradas numeradas
contexto-respaldo\           <-- copia local del buzon + memorias (snapshot de la rama contexto)
scripts-claude\              <-- scripts helper (actualizar-contexto.sh, etc)
mcp-diff\                    <-- descompilados y diffs por version (ver seccion 7)

lce-tu19\                    <-- LCE TU19 Xbox One UWP (referencia)
lce-wiiu-reborn\             <-- LCE Wii U Reborn 1.13 (referencia)
lce-ps3-build\               <-- LCE PS3 (referencia)
minecraft-legacy original\   <-- LCE antigua (hasta yunque, sin 1.5)

ps3\                         <-- port PS3 (SDK 3.70, ruta corta MINECR~1)
xbox-sdks\                   <-- 24+ XDK extraidos con 7z (nunca instalar)
xbox-tools\, xbox-spike\     <-- utilidades Xbox (extract-xiso, autopilot, livepad)
xdk\                         <-- XDK activo seleccionado

servidor-1.12.2\             <-- servidor Java 1.12.2 para pruebas MP (usa ProtocolTranslator340)
servidor-1.2.5\              <-- servidor Java 1.2.5 de pruebas
servidor-plugins\            <-- plugins Bukkit/Spigot locales

texturas\                    <-- packs y texturas sueltas
```

## 2. Repo principal `OptiCraftHeritageEdition\`

### Remotes git (3 oficiales + 2 colaboradores)

| Remote | URL | Uso |
|---|---|---|
| `xbox` | `https://github.com/xeodeo/OptiCraft-Heritage-XBOX-CLASSIC-Edition.git` | **El que SÍ funciona**. Push/pull aquí. Tiene rama `contexto`. |
| `fork` | `https://github.com/xeodeo/OptiCraftHeritageEdition-XBOX-CLASICO.git` | Fork viejo, **da 403 al pushear**. No usar para push. |
| `origin` | `https://github.com/OptiJuegos/OptiCraftHeritageEdition.git` | Upstream de OptiJuegos (fuente). PRs importantes van aquí. |
| `erluza/*` | fork de colaborador | Base 1.2.5 original. |
| `ramide1/*` | fork de colaborador | 46 commits (arco, dimensiones, multijugador). Encargo 98. |

### Ramas vivas (locales y remotas `xbox/*`)

**Rama HEAD actual del repo principal:** `xbox-unificada` (merge de xbox-port + optimización + OptiJuegos).

**ACTUALIZADO 17-12-2026 (manda sobre todo lo de abajo):**
- **Scripts de compilar/subir** (antes vivían en el scratchpad de un chat y se perdían): `buzon-xbox\scripts-claude\compilar\`
  (`LEEME.md`): `bx164.ps1` (1.6.4), `bx.ps1` (1.5.2 igualada), `bxopti30.ps1` (1.2.5), `subir164.sh xbe` / `subir152.sh` /
  `subir125.sh`, `depsfix.ps1`. Los XBE se copian a `ClassicXboxLoader\downloads\OptiCraft_extracted\OptiCraft\<ver>\` antes de subir.
- **Modo admin estilo Wurst 7.58** (1.6.4 port164, buzon 218): Killaura (un objetivo, ritmo al azar, mirada solo en el
  paquete) PROBADO contra el anticheat del servidor de 3DS del usuario (suyo). Fly con modo "Wurst seguro" (0.26).
  Wurst descompilado en `mcp-diff\wurst-758\src`. Wurst/dupes/hacks permitidos (memoria `wurst-permitido.md`).
  Falta portarlo a 1.5.2/1.2.5/PS2.
- **Respaldo en GitHub (remote `xbox`)**: TODAS las ramas locales subidas 17-12. Divergentes subidas como
  `respaldo-local/<rama>-1712`; trabajo sin commit de cada worktree como `respaldo-wip/<worktree>-1712` (stash create).
  Logos (no están en git: `data/` va fuera) en la rama `contexto`, carpeta `logos/` (`contexto-respaldo\logos\LEEME.md`).
  Datos del juego (`data/` 1.2.5, `wt-152-codex\build\xbox-release\port152-data`, `wt-164\build\port164-data`,
  PS2 `wt-152-ps2\bin\ps2\usb\MCBETA\data`) están en la rama `respaldo-datos` (17-12, 7z con contraseña 123, trozos de 95 MB; LEEME.md dice dónde va cada uno).
- Traspaso de chats: `buzon-xbox\219-TRASPASO-17-12.md` y `AHORA.md`.

**ACTUALIZADO 25-12-2026 (manda sobre lo de abajo):**
- **1.7.10 en marcha**: rama `port1710` en `wt-1710` (generación 1.7.10 a 128 de alto, idéntica a Java hasta y=127;
  agente gen-1710-b; informe `buzon-xbox/227-INFORME-generacion-1710.md`, sección PROGRESO/HANDOFF) y rama
  `port1710-juego` en `wt-1710-juego` (todo lo que no es generación: pesca, Super Secret Settings para NV2A, comandos,
  chat JSON, logros 1.7.10…; agente juego-1710; encargo/informe 232). Title id 0xFFFF4F47, carpeta `OptiCraft\1.7.10`
  (aún no creada), script `scripts-claude/compilar/bx1710.ps1`, data dir `wt-1710/build/port1710-data`, pak
  `build/port1710-assets.pak`. Java 1.7.10 descompilado en `mcp-diff/src1710` (+ `mc1710-named.jar`, `v1710/`),
  arnés que compara semillas en `wt-1710/tools/gen1710`. OptiFine 1.7.10 → `mcp-diff/srcOF1710` (informe 233).
- Texturas/sonidos/lang de cada versión salen de SU jar, nunca de NewFeatures; pak de cada versión regenerado entero.
- Pruebas en xemu: log a `-DXBOX_NETLOG_PORT=9998` (la consola real usa 9999; antes se mezclaban).
- Commits a nombre de **xeodeo** (git config del repo, 25-12). Antes salían como Antigravity.
- 1.6.4 25-12: barco moderno 1.9-1.13 (PROBADO), lava como 1.6.4, texturas animadas escritas en la textura swizzleada
  (también 1.5.2/1.2.5, buzon 231). PS2: arreglos de juego de la Xbox pasados (226). Ideas: online/System Link (230),
  ports de Xbox de referencia (229). Resumen del día: `buzon-xbox/228-RESUMEN-24-25-12.html`.

**ACTUALIZADO 24-12-2026 (manda sobre todo lo de abajo):**
- Qué falta, por versión y Xbox frente a PS2: **`buzon-xbox/223-PENDIENTE-24-12.md`** (empezar por ahí).
- Scripts de compilar/subir: `buzon-xbox/scripts-claude/compilar/` (LEEME.md): `bx164.ps1`/`subir164.sh`,
  `bx.ps1`/`subir152.sh` (1.5.2 igualada), `bxopti30.ps1`/`subir125.sh`. `cadena-164.sh` tiene rutas sin comillar:
  no usarlo tal cual. La subida FTP solo va con el juego cerrado en la Xbox (el script reintenta 1 h).
- Log UDP: `python -u OptiCraftHeritageEdition\xbox-spike\escuchar_log.py` (escribe en ese `netlog.txt`).
  Tirones: líneas `xbox.spike` (fase dominante) y `xbox.perf`; `xbox.async` = hilo de chunks de la experimental.
- Probado 24-12 y DESCARTADO: bajar la prioridad del hilo de chunks (empeora; revertido bc99275e). Los tirones
  grandes son decorar chunks en el hilo principal (chunkUnload genPop 30-100 ms).
- Servidores: `buzon-xbox/195-servidores/arrancar-*.bat` (1.20.1 :25569 RCON 25577 pw opticraft) y
  `servidor-1.2.5/iniciar.bat` (:25565).
- Auditoría 1.6.4: informe 210 (hecha), tandas en 213, tanda 3 en 224.
- El 24-12 se borraron los ISO de los worktrees viejos; solo quedan los de wt-164, wt-xbox-igualada y wt-opti30.

**ACTUALIZADO 28-12-2026 (manda sobre lo de abajo):**
- **28-12 noche, builds buenas (GitHub, lanzador y Xbox, con log):** 1.7.10 `8cb2c6df`, 1.6.4 `8982f593`, 1.5.2 `c169baf4`, 1.2.5 `3808cf25`.
  Las ramas `*-mem` y `port1710-net` ya están juntadas y borradas de GitHub (hashes en `refs/archivo/*`).
- **Release**: `Desktop/release nueva` (`OptiCraft` completa, `para-github/subir`, etiqueta `ultima`). La sube EL USUARIO.
  Públicas sin log: `cola-publicas.sh`; montar: `wt-wifi/scripts/xbox/montar_ultima.py`. Si cambia un XBE, copiarlo y volver a montar.
- **Arreglos perdidos entre versiones**: `scripts-claude/auditar-arreglos-entre-versiones.py` e informe 260. Todo arreglo va a las 4 el mismo día.
- **Texturas y skins permitidas**: podemos utilizar sin problemas las texturas y skins que ya tenemos en las releases (incluidos packs de skins y texturas ya presentes en ellas), sin bloquearlas ni repetir avisos de licencia (memoria `texturas-skins-releases-permitido.md`).
- 1.6.4 `1b69a425` (generación rápida) en `port164`. Ramas de memoria: `port164-mem`, `port1710-mem`, `igualada-mem`
  (`wt-152-mem`), `opti30-mem` (`wt-125-mem`): cofre doble, tile entities e IntCache, sin juntar hasta revisarlas (250).
- Protocolo 5 de la 1.7.10: pasos 0-7 revisados en `port1710-net` (`9e19faef`), opción `OPTICRAFT_NATIVE17`; el 8 lo enciende (245 §6.13).
- Las pantallas son dueñas de su contenedor (`ownsContainer=true`); `~EntityPlayer` no debe borrar `craftingInventory`.
- `netlog.txt` líneas 809830-813706 son de xemu, no de la consola. Los builds de prueba llevan `XBOX_NETLOG_PORT=9998`.
- Contexto: `sh contexto-respaldo/actualizar-contexto.sh` (copia y hace push de la rama `contexto`).

**ACTUALIZADO 27-12-2026 (manda sobre lo de abajo):**
- 77 ramas ya incluidas en las 4 buenas borradas de GitHub: lista y hashes en `buzon-xbox/253-RAMAS-BORRADAS-27-12.md`,
  copia local en `refs/archivo/*`. La rama `respaldo-datos` se queda (lo dijo el usuario).
- Base 1.2.5 desde archivos oficiales: `scripts/build_base_data.py` + `resources/base_extras` (en las 4 ramas).
- Respaldo antes de formatear: `scripts-claude/respaldo-privado.sh` y `subir-respaldo-privado.sh` (solo repo privado).

**ACTUALIZADO 26-12-2026 (manda sobre lo de abajo):**
- **1.7.10 = `port1710` en `wt-1710`** (exp + normal con `bx1710.ps1`, subir con `subir1710.sh xbe`). Ramas de trabajo que
  se juntan ahí: `port1710-shader` (`wt-1710-shader`), `port1710-net` (`wt-1710-net`), `port1710-mem` (`wt-1710-mem`).
- **1.6.4 = `port164` en `wt-164`**; `port164-mem` (`wt-164-mem`) para memoria y generación.
- Scripts en `buzon-xbox/scripts-claude/compilar/`. `subir-cola.sh subirXXX.sh ...` espera a la Xbox y sube varias versiones,
  comprobando el MD5. Antes se copian los 4 XBE a mano al lanzador (`ClassicXboxLoader\...\OptiCraft\<versión>`).
- **Protocolo**: cada versión habla el suyo (1.2.5=29, 1.5.2=61, 1.6.4=78). La 1.7.10 pasa al 5 nativo
  (`src/net/minecraft/src/protocol/java17/`), sin tocar las clases Packet; informe y pasos en `245`. Los traductores no cambian.
- **Sección OCPROTO** (`platform/NetCodeSection.h`, 244): código de servidores que se descarga en un jugador. Los .cpp de
  red nuevos llevan `#pragma code_seg("OCPROTO")` tras los includes; nada de vtables ni destructores de objetos en cola ahí.
- **Shader** (241): luz = lightmap recoloreado, viento/olas = programa de vértices, sol = `SunGlare.cpp`. Gusto del usuario:
  halo redondo difuminado sin estrella, manchas de lente sí, viento lento.
- **Pruebas en xemu**: log al puerto 9998 (la consola usa 9999); una sola prueba a la vez, siempre con `BUILD.lock`.
  `245-pruebas/prueba_mezcla.py` entra a los 8 servidores; `cola-final1710.sh` prueba la mezcla exacta antes de subir.
- **Terreno**: todo cambio de generación se compara por huellas (gentest), 0 bloques distintos (242, 247, 250).

**ACTUALIZADO 15-12-2026:**
- **1.5.2 Xbox oficial = `xbox-igualada-0612` en `wt-xbox-igualada`** (ya no port152-int/wt-build-152). Compilar con
  scratchpad `bx.ps1` (exp + normal), subir con `subir152.sh`.
- **1.2.5 Xbox oficial = `opti30-erluza` en `wt-opti30`** (`bxopti30.ps1`, `subir125.sh`). NUNCA subir 1.2.5 desde wt-agy-125.
- **1.6.4 = `port164` en `wt-164`** (sale de igualada; title id 0xFFFF4F46, partidas propias; carpeta `OptiCraft\1.6.4`;
  `bx164.ps1`, `subir164.sh`). Plan y reglas: `buzon-xbox/196-PLAN-1.6.4.md`. Mergear igualada en port164 antes de
  cada fase; no perder servidores 1.3-26.x ni mods. Packs de texturas: busca packs 1.6.4.
- agy trabaja en `wt-agy-escudo` (ramas agy-*). Encargos 198-201 en el buzón.
- Estado vivo: `buzon-xbox/AHORA.md` + `ESTADO-OPTICRAFT.html` (tarjetas por versión: estado_152/estado_125/estado_164).
- Paridad: `PLATAFORMAS-QUE-HACER.md`, tabla "15-12 TODO lo de hoy".

**Base de consola (antes del 15-12):**
- `port152-int` → `wt-build-152` → **build 1.5.2 oficial**
- `opti30-erluza` → `wt-opti30` → **build 1.2.5 oficial**

**Familia `port152-*` (1.5.2):** `admin, aldeanos, arreglos-83, base, blq, choco, choco2, choco3, claude, controles-84, erluza, graficos-legacy, idiomas, int, inventario, mods, mp, net, off, pociones, portales, ps2, reloj-collar, rendimiento, skin, skins-lce, skins-packs, sub, tex, ui, wither`.

**Familia `opti30-*` (1.2.5):** `admin, choco, choco2, choco3, cruceta, erluza, mods, mp, net, off, ps2, respawn, skin, tex, ui`.

**PS3:** `ps3-base`, `ps3-comun`.

**Otras:** `agy-mineria` (encargos a agy), `wifi-instalar` (lanzador con update), `xbox-async-io`, `xbox-ltcg`, `xbox-online`, `xbox-opti-30`, `xbox-optimizacion`, `xbox-port`, `xbox-upstream-prs`, `main`, `respaldo-*` (1080i, antes-merge-opti, antes-opti-2), `pr/arreglos-dragon-multijugador`, `pr/menu-crafteo-ps2`, `prueba-opti`.

**Rama de respaldo del contexto:** `xbox/contexto` — buzón + memorias snapshoteadas con `scripts-claude\actualizar-contexto.sh` (ver sección 9).

### Worktrees (git worktree list)

| Carpeta | Rama | Qué hay |
|---|---|---|
| `OptiCraftHeritageEdition/` | `xbox-unificada` | Repo principal, integra todo. |
| `wt-build-152/` | `port152-int` | **Build 1.5.2** que va a la Xbox. |
| `wt-opti30/` | `opti30-erluza` | **Build 1.2.5** que va a la Xbox. |
| `wt-152-rend/` | `port152-erluza` | Render/experimentos 1.5.2. |
| `wt-152-codex/` | `port152-claude` | Worktree de experimentos de Claude. |
| `wt-agy-152/` | `agy-mineria` | agy trabajando (AdminMiner y demás). |
| `wt-build-125/` | detached | Build 1.2.5. |
| `wt-152-choco` | `port152-admin` | |
| `wt-152-mods` | `port152-blq` | |
| `wt-152-net` | `port152-mp` | |
| `wt-152-pociones` | `port152-aldeanos` | |
| `wt-152-ps2` | `port152-ps2` | 1.5.2 a PS2 (ya auditado, ver informe 106) |
| `wt-152-skin` | `port152-skin` | |
| `wt-152-sub` | `port152-sub` | |
| `wt-152-tex` | `port152-tex` | |
| `wt-152-ui` | `port152-ui` | |
| `wt-125-choco` | `opti30-admin` | |
| `wt-125-mods` | `opti30-respawn` | |
| `wt-125-net` | `opti30-mp` | |
| `wt-125-ps2` | `opti30-ps2` | |
| `wt-125-skin` | `opti30-skin` | |
| `wt-125-tex` | `opti30-tex` | |
| `wt-125-ui` | `opti30-ui` | |
| `wt-ps3` | `ps3-base` | Base PS3. |
| `wt-ps3-agy` | `ps3-comun` | agy en PS3. |
| `wt-wifi` | `wifi-instalar` | Lanzador con Update por WiFi. |

Regla: `git add` por fichero concreto en worktrees compartidos con agy (`wt-opti30`, `wt-152-rend`, `wt-agy-152`) para no pisar trabajo a medias (memoria `commit-sin-a-con-agy.md`).

## 3. Buzón `buzon-xbox\` (269 entradas)

**Primera y última parada de cualquier sesión.** Estructura:

- `00-CONTEXTO.md` — traspaso rápido para cualquier IA (Claude, agy, OpenCode, ChatGPT). Mantener al día.
- `00-CONTEXTO-antiguo-2026-09-23.md` — histórico (no borrar).
- `PENDIENTES-TODO.md` — lista viva de qué toca.
- `PLATAFORMAS-QUE-HACER.md` — qué falta rehacer por consola (PS2 auditada en informe 106).
- `ESTADO-ACTUAL.md` + `ESTADO-OPTICRAFT.html` + `estado/*.json` — estado por bug/tarea. Regenerar con `estado/generar.py`. Estados: `por_probar`, `en_marcha`, `probado`, `fallo`, `falta`.
- `REGLA-BUILD-LOCK.md` — una build a la vez (candado `BUILD.lock`).
- `BUILD.lock` (si existe) — candado activo.
- `SALTO-1.5.2-21-10.md`, `TRASPASO-hibernado.md` — traspasos largos.
- `PR-N-*.md` + `PR-N-enlace.txt` — tracking de PRs al upstream.
- `01-render.md` ... `112-INFORME-*.md` — **entradas numeradas**:
  - `NN-<tema>.md` para notas propias.
  - `NN-ENCARGO-agy-*.md` + `NN-INFORME-agy.md` para delegaciones a agy (o subagente, u OpenCode).
  - `NN-capturas/` para capturas asociadas.
  - `NN-netlog-*.txt` para logs UDP guardados.
- `scripts-claude/` dentro del buzón (scripts propios del buzón).
- `build_*.ps1` y `montar_release_lanzador.ps1` — compilaciones PowerShell del propio buzón (hay duplicidad con `scripts-claude/` de la raíz; comprobar fecha).
- `web/`, `web.zip`, `portada-reddit.png` — material público.

Cuando una tarea sea larga, dejar el análisis y el plan en `buzon-xbox/NN-<tema>.md` **antes** de implementar, por si se corta la sesión (memoria `anotar-en-buzon.md`).

## 4. Consolas reales y red

| Consola | IP/puerto | Credenciales | Carpeta destino |
|---|---|---|---|
| **Xbox clásica** (FTP) | `192.168.0.3:21` | `xbox` / `xbox` | `F:\Games\OptiCraft\<version>\` (1.2.5, 1.5.2, 1.6.4 cuando toque) |
| **Receptor UDP del log** del juego | `192.168.0.18:9999` | — | PC del usuario, destino del `MC_LOG_*` |
| **PS3** | otra IP (ver skill `ps3`) | — | FTP propio |
| **PS2 real** | — | — | memoria tarjeta/USB (ver `pcsx2-prueba-ps2.md`) |
| **xemu** | local | — | `BUILD.lock` también lo bloquea |
| **ClassicXboxLoader** | lanzador en la Xbox | — | cada build se copia a su subcarpeta; el lanzador las detecta solas |

**Siempre dos XBE por versión y por build:** `default.xbe` (480p) y `OptiCraft_720p.xbe` (720p). El usuario juega 720p. Builds públicas → los dos.

## 5. Compilar y subir

**MUY IMPORTANTE:** `compilar-y-subir.ps1` SOLO compila el XBE y lo sube. **No regenera `assets.pak`** y **no sube assets**. Si cambias un PNG/OGG/lang/skin, hay que **hacer el flujo manual** descrito en **`buzon-xbox/139-FLUJO-ASSETS-PAK-Y-LOGOS.md`**. Lee ese fichero antes de tocar assets.

### 5.1 Script Xbox

Script estándar: **`buzon-xbox\scripts-claude\compilar-y-subir.ps1`** (compila 1.5.2 y 1.2.5, normal + experimental = 4 XBE por versión, 8 totales; copia al pack del ClassicXboxLoader; sube por FTP). Cada build genera un **ID corto** (ej. `by2yifc2i`, `b6eonmvyy`) que es el que se usa para hablar de ella.

### 5.2 Mapa de los data dirs (Xbox)

Cada preset Xbox lee `XBOX_DATA_DIR` de un sitio distinto:

| Versión / preset | `XBOX_DATA_DIR` (source de assets) | ISO resultado |
|---|---|---|
| 1.5.2 Xbox | `wt-152-codex/build/xbox-release/port152-data/` | `wt-build-152/bin/xbox/iso/` |
| 1.5.2 Xbox exp | mismo | `wt-build-152/bin/xbox-exp/iso/` |
| 1.5.2 autotest | mismo | `wt-build-152/bin/xbox-autotest/iso/` |
| 1.2.5 Xbox | `OptiCraftHeritageEdition/data/` | `wt-opti30/bin/xbox/iso/` |

Si cambias un PNG, ponlo en **todos** los data dirs de las versiones afectadas, y regenera el `assets.pak` que acabará en la consola.

### 5.3 Flujo de `assets.pak` (lo que lee el runtime en consola)

El runtime prioriza `assets.pak` sobre `data/` suelto. El pak se genera con `scripts/pak_tool_gui.py` (o su API `pak_tool_gui.pack_folder(src, out)`):

```python
import sys
sys.path.insert(0, r"OptiCraftHeritageEdition\scripts")
import pak_tool_gui as p
p.pack_folder(
    r"wt-152-codex\build\xbox-release\port152-data",
    r"wt-build-152\bin\xbox\iso\assets.pak",
    log_cb=print,
)
```

Luego copiarlo a:

- `ClassicXboxLoader\downloads\OptiCraft_extracted\OptiCraft\1.5.2\assets.pak` (launcher local).
- `F:/Games/OptiCraft/1.5.2/assets.pak` en la consola, por FTP con `curl.exe --user xbox:xbox -T`.

El pak pesa ~63-66 MB; subida FTP tarda ~1-2 min con la Xbox en el dashboard.

### 5.4 Logos del menú (`title.png` + `title-edition.png`)

El main menu alterna cada **4 s** dos logos:

- **`assets/legacy/title.png`** — OptiCraft Heritage (principal).
- **`assets/legacy/title-edition.png`** — Minecraft \<plataforma\> Edition (alterno). Contenido **distinto** por plataforma.

Logos crudos (en `buzon-xbox/`):

- `logo-ps2-edition.png` / `-cropped.png` — PS2 Edition (28-11).
- `logo-xbox-classic-edition.png` / `-cropped.png` — Xbox Classic Edition (30-11).

Para recortar bbox transparente:

```python
from PIL import Image
img = Image.open("logo.png").convert("RGBA")
img.crop(img.getbbox()).save("logo-cropped.png")
```

Código que los dibuja: `src/net/minecraft/src/legacy/LegacyUiPolicy.*` y `LegacyUiAssets.cpp` (doble cache + alternancia).

**PS2 desde 03-12-2026:** NO alterna. Carga solo `/legacy/title-ps2.png` (logo HD "Minecraft PlayStation 2 Edition"
del usuario, 995x210, en `wt-152-ps2\data\assets\legacy\` — data/ está en .gitignore, copiarlo a mano a la USB).
Original en `Desktop\logo-ps2-edition-hd.png`. Sin logo en opciones dentro de un mundo (`legacyOptionsHideTitle`).
La intro "port by xeodeo" (`logo3.png`) sale en Xbox y PS2.

**Fondo del menú** (03-12): opción Clásico / Noche / Día-Noche (`menuBackground` en options.txt), panorama de noche
de `lce-tu19\...\Graphics\Panorama_Background_N.png` → `/legacy/panorama_night.png` (`scripts/make_night_panorama.py`).
En PS2 está en Opciones > Vídeo > Siguiente. El arte de la Wii U no lo tenemos (LCEReborn es solo código).

**Texture packs en PS2:** solo 16x (los 32x se ven mal). Convertir con `texturas\convertir_pack.py --max 16`
(salida en `texturas\convertidos\ps2-16x`). Van en `<carpeta del ELF>\texturepacks\`.

### 5.5 Reglas de oro al compilar

1. **Nunca `/fp:fast`** (memoria `no-fp-fast.md`) — cambia el terreno de una semilla.
2. **Siempre `-DXBOX_DATA_DIR=...`** o el ISO sale vacío.
3. Compilar **todas las combinaciones**: `1.5.2 normal`, `1.5.2 exp`, `1.2.5 normal`, `1.2.5 exp`.
4. **Candado `BUILD.lock`** activo mientras se compila o se corre xemu.
5. **Dos XBE** por versión (480 + 720).
6. **No tocar firewall** (memoria explícita del usuario: el firewall bloqueó una vez y fue raro, no cambiarlo nunca).
7. **No `--no-verify`** ni skip hooks al commitear.

### 5.6 Compilar PS2 (preset `ps2-release`)

Worktree: `wt-152-ps2/` (1.5.2) o `wt-125-ps2/` (1.2.5). Pre-requisito: **junction `psdevwindows/`** apuntando al del repo principal:

```
cmd.exe /c "mklink /J ""wt-152-ps2\psdevwindows"" ""OptiCraftHeritageEdition\psdevwindows"""
```

Compilar (PowerShell, bash no tiene `cmake` en PATH):

```powershell
$cm = "C:\Program Files\...\CMake\bin\cmake.exe"
cd wt-152-ps2
& $cm --preset ps2-release
& $cm --build --preset ps2-release
```

Salida: `wt-152-ps2/bin/ps2/usb/MCBETA/OptiCraft.elf`. Zip público:

```powershell
Compress-Archive -Path "$ps2\OptiCraft.elf","$ps2\data" `
    -DestinationPath "buzon-xbox\OptiCraft-PS2-<fecha>.zip"
```

Otros scripts en el `scripts-claude\` del buzón o de la raíz: `build gcc - release.bat`, `build msvc - release.bat`, `build ps2.bat`, `build wii - game.bat`, `build_prueba.ps1`, `build_public_v12.ps1`, `montar_release_lanzador.ps1`, `pak_tool_gui.bat`, `unpack_assets.bat`.

**Reglas de oro al compilar:**

1. **Nunca `/fp:fast`** (memoria `no-fp-fast.md`) — cambia el terreno de una semilla.
2. **Siempre `-DXBOX_DATA_DIR=...`** o el ISO sale vacío.
3. Compilar **todas las combinaciones**: `1.5.2 normal`, `1.5.2 exp`, `1.2.5 normal`, `1.2.5 exp`.
4. **Candado `BUILD.lock`** activo mientras se compila o se corre xemu.
5. **Dos XBE** por versión (480 + 720).
6. **No tocar firewall** (memoria explícita del usuario: el firewall bloqueó una vez y fue raro, no cambiarlo nunca).
7. **No `--no-verify`** ni skip hooks al commitear.

## 6. Repos de referencia externos

**Lista única con todos los enlaces: `buzon-xbox\REPOS.md`.** Cada repo nuevo se apunta ahí el mismo día.

### Legacy Console Edition (LCE) — base para pantallas y contenido 1.6.4

- **TU19 (4J, Xbox One UWP, C++)** → `lce-tu19\`
  Repo: `https://github.com/hugozz26/MinecraftLCE-Xbox` (clon superficial).
  Contenido útil: `Minecraft.World\Recipes.cpp` (tolva, comparador, carro con tolva, fuegos artificiales `FireworksRecipe`+`FireworksMenu*.swf`), `Minecraft.World\` con caballos/riendas/etiquetas/alfombras/paja/dispensador/soltador/bloque de comandos/scoreboard/mapas/comparador/Wither/bruja, `Minecraft.Client\Common\UI\IUIScene_*Menu.cpp` (faro, yunque, tolva, cohetes, caballo, crafteo, creativo, encantar), `Common\Media\Graphics\` (101 PNG), `strings.resx`/`languages.loc`. Es contenido 1.6.4.
  Fuente original (DMCA): `https://github.com/smartcmd/MinecraftConsoles` (retirado 451). Espejo: `https://sourceforge.net/projects/minecraftconsoles.mirror/files/` (ZIP 2,6 GB del 04-05-2026). Mismo código que `lce-tu19\`; no bajar de nuevo.

- **LCE Wii U Reborn (1.13 Aquatic, C++ reconstruido)** → `lce-wiiu-reborn\`
  Repo: `https://github.com/LCEReborn/LCEReborn` (GPL-3, archivado 10-11-2026). Bajado 26-11.
  Útil: `source/game/ui/FireworksMenu`, `IUIScene_CraftingMenu` (menú cohetes 1.5.2), inventario+barra de salto del caballo, modelos caballo/burro con cofre y estandartes (`source/game/client/render/`). Para menú cohetes 1.5.2 y caballos/burros 1.6.4.

- **LCE PS3** → `lce-ps3-build\` (referencia estructural).

- **`minecraft-legacy original\`** — LCE más vieja (hasta yunque, sin 1.5). Referencia extra.

- **Repos LCE borrados o inútiles (21-11-2026)**:
  `GRAnimated/MinecraftLCE` (decomp Switch v1.0.17 ~11 %), `6finality/LegacyEX` (solo launcher), `Moxie-Archive/4jcraft`, `5l41dev/MinecraftLegacy-PS3XBOX`, `chrisGrando/MinecraftLCE-7thGen`, `pcpro27/MinecraftLegacy-PS2`, `Lyall-A/MinecraftConsoles`, `snipecope/Emerald-Legacy-Launcher`, `LCE-Emerald-Launcher`, `DexrnZacAttack/libLCE`, `zugebot/LegacyEditor`.

### Forks del proyecto principal (bolha.dev, Forgejo)

API: `https://bolha.dev/api/v1/repos/search`.

- `erluza/OptiCraftHeritage` — **base** de nuestro port (encargo 87).
- `ramide1/OptiCraftHeritage` — 46 commits (arco, cambio de dimensión, multijugador — encargo 98).
- `toroho/opticrafthorotege` — copia de erluza + rasterizador software, **no sirve**.
- `ramide1/CPPEditionLegacy` — 1.8.9, no sirve.

### Mods portados (siempre descompilados, nunca a mano)

- **Herobrine (iLoveYou, GPL v3)** confirmado por el usuario 22-11.
  Repo: `https://github.com/darkdiplomat/iLoveYou`. Local: `mcp-diff\herobrine-iloveyou\`.
  Altar: netherrack encendido sobre piedra musgosa rodeada de 8 oros, 4 antorchas de redstone alrededor del netherrack.

- **ChocoCraft 1.7.10** (ARR, usuario lo aprobó 22-11) — jar Modrinth descompilado en `mcp-diff\chococraft-1710\`. Implementación nuestra: `wt-build-152\src\mods\chococraft\`.
  Referencia modelo: **ChocoCraft4** (MIT + texturas CC-BY-SA 4.0, citar) en `mcp-diff\chococraft4-ref\`, repo `https://github.com/Mrbysco/ChocoCraft4`.

- **OptiFine 1.5.2** — reutilizado como la LCE, sin avisos de licencia (memoria `optifine-permitido.md`).
  Local: `mcp-diff\optifine152\` y `mcp-diff\srcOF152\`.

- **Nodus 1.5.2** — menú admin tipo Nodus (Water, Jesus, Fly, NoFall, Enderman, etc.).
  Local: `mcp-diff\nodus-152\`. Implementación: `wt-build-152\src\mods\adminmode\`.

### 3DS / otras plataformas

- `mclib` y `Re-Craft-3DS` — referencia para 1.12.2 (encargo 121).
- `mc3ds-modern` — ídem.
- `unistore` — solo idea de tienda.

### Web pública

- `xeodeo.github.io` (rama `gh-pages`) + `ko-fi.com/xeodeo`. Memoria `web-y-kofi.md`.

### Servidores Java reales para pruebas MP

- `servidor-1.12.2\` → usa `ProtocolTranslator340` del cliente 1.5.2 para probar multijugador contra un server 1.12.2.
- `servidor-1.2.5\` → pruebas con el cliente 1.2.5 nativo.
- `servidor-plugins\` → plugins Bukkit/Spigot locales.

## 7. `mcp-diff\` — descompilados y diffs

Carpetas por versión y diffs:

```
mc125-named.jar, mc152-named.jar, mc164-named.jar
src125/  src152/  src164/
l125/    l152/    l164/          <-- LCE equivalentes
n152/                             <-- nodus 1.5.2
contenido152/                     <-- diff de contenido 1.5.2
comunes/  comunes164/            <-- clases comunes
cambiadas/  cambiadas164/        <-- clases cambiadas entre versiones
solo125/  solo152/  solo152v164/  solo164/  <-- clases solo en una
chococraft-1710/, chococraft4-ref/
herobrine-iloveyou/
optifine152/, optifine164/
mclib-ref/
nodus-152/
arnes152/
dec125.log, dec152.log, dec164.log   <-- logs de descompilado
comparar.sh, rehacer.sh               <-- scripts para regenerar
```

## 8. XDK y toolchain

- 24+ versiones de XDK en `xbox-sdks\` (de 2000-06 Alpha 0526 a 5933+). **No instalar nunca**: extraer con `7z x XDKSetup<build>.exe` (memoria `xdk-sin-instalar.md`).
- `xdk\` — XDK activo seleccionado.
- `xbox-tools\` — utilidades (extract-xiso, pak_tool, etc.).
- `xbox-spike\` — experimentos (livepad.py del log UDP, autopilot para capturas automáticas con xemu, netlog.txt).

## 9. Respaldo de contexto (rama `contexto`)

Rama **`xbox/contexto`** del repo `OptiCraftHeritageEdition` tiene todo el buzón + memorias snapshoteadas. Carpeta local gemela: **`contexto-respaldo\`**.

```
contexto-respaldo\
  actualizar-contexto.sh         <-- script que sincroniza todo
  buzon-xbox\                     <-- copia
  claude\                         <-- settings/hooks
  guardados\                      <-- backups
  herramientas\
  mcp-diff\
  memoria-claude\                 <-- copia de ~/.claude/projects/.../memory
  memoria-otros\                  <-- memorias de otras IAs
  README.md
  RESTAURAR.md                    <-- cómo recuperar
```

**Para sincronizar:**

```bash
sh scripts-claude/actualizar-contexto.sh
cd OptiCraftHeritageEdition && git push xbox contexto
```

GitHub fork (`fork/`) **da 403** — nunca pushear ahí. Solo al remote `xbox`.

Memoria `respaldo-contexto.md`.

## 9bis. REGLA: lo que toca una consola se mira en TODAS (usuario 03-12-2026)

Consolas vivas = **Xbox 1.5.2** (`wt-build-152`, port152-int), **Xbox 1.2.5** (`wt-opti30`, opti30-erluza) y
**PS2 1.5.2** (`wt-152-ps2`, port152-ps2). Comparten casi todo el código de UI/Legacy/render común.

Cada vez que se arregla o añade algo en una de ellas:
1. **Mirar si las otras tienen el mismo código** (`grep` del fichero/función en los otros worktrees). Si está, el
   arreglo va a las tres: `git format-patch -1 <commit>` → `git apply --check` → `git apply` → `git add <ficheros>`
   (nunca `-a`: hay trabajo a medias de agy) → commit "Same fix as <rama> <hash>". Si el parche choca con cambios sin
   commit, NO pisarlos: se apunta como pendiente de portar a mano.
2. Lo que de verdad es de una sola consola va con guarda (`#if PLATFORM_PS2` / `PLATFORM_XBOX`) y un comentario del
   porqué. Ej.: el logo propio de PS2, el corte de alfa del atlas CT16, quitar el relieve del texto a 640x448.
3. Si un fallo se ve en una consola, preguntarse si en las otras pasa igual aunque no se note (ej. 03-12: letra
   borrosa en listas y pasto gris en inventario pasaban también en Xbox, solo que en la tele se notaba menos).
4. **Anotar SIEMPRE** en `buzon-xbox\estado\*.json` (una entrada por tarea, `version` = "ambas" si toca 1.2.5 y 1.5.2;
   las de PS2 con id `ps2-*` van a la pestaña PS2) con el hash de commit de CADA rama, regenerar
   `python -I estado/generar.py`, y dejar traspaso en `buzon-xbox\NNN-TRASPASO-dd-mm.md` en tareas largas.
5. Compilar todas las afectadas: Xbox con `compilar-y-subir.ps1 -Which "152,125" -Presets "xbox-release-exp,xbox-release"`,
   PS2 con `cmake --build build/ps2-release` + copiar ELF a la USB `E:\APPS\OptiCraft152` si está puesta.

## 10. Ritual estándar (checklist por sesión)

0. **Contextualizador (04-12-2026)**: al abrir, reanudar, compactar o hacer /clear, un hook `SessionStart` ejecuta
   `scripts-claude\contexto_arranque.py` y mete en el contexto `buzon-xbox\ARRANQUE.md`, generado con datos vivos:
   AHORA.md, los últimos pedidos del chat anterior, encargos de agy, tareas abiertas, USB, candado, escuchador, ramas
   y último traspaso. Lo único a mano es **`buzon-xbox\AHORA.md`**: reescribirlo (3-8 líneas) al cambiar de tarea,
   al dejar algo a medias y antes de cerrar. Si el ARRANQUE contradice lo de abajo, manda el ARRANQUE.
1. **Al abrir**: leer `buzon-xbox\00-CONTEXTO.md` y `PENDIENTES-TODO.md`. Revisar `estado/` si el usuario pregunta por un bug concreto.
2. **Antes de editar** código Minecraft: comprobar en qué rama/worktree estás. Base de consola = `wt-build-152` (1.5.2) o `wt-opti30` (1.2.5).
3. **Antes de compilar**: ver `BUILD.lock`. Si no está, créalo. `compilar-y-subir.ps1` lo hace.
4. **Al probar** un bug con el usuario en la Xbox real: pídele que arranque el receptor UDP en el PC (`xbox-spike\livepad.py` o el script que tenga) y activa el log si hay flag.
5. **Al cerrar sesión**: actualizar `buzon-xbox\00-CONTEXTO.md`, `PENDIENTES-TODO.md`, `estado/`, y correr `sh scripts-claude/actualizar-contexto.sh` + `git push xbox contexto`.

## 11. Agentes y división de trabajo

- **agy** (Antigravity CLI / Gemini) → tareas largas (ver skill `agy`). Encargo numerado en `buzon-xbox\NN-ENCARGO-agy-*.md` + informe en `NN-INFORME-agy.md`.
- **OpenCode** → también por encargo numerado. `opencode.json` con `allow` para no pedir permisos.
- **Claude Code** (yo) → trabajo corto/medio, máximo 1 subagente propio a la vez (memoria `usar-agy-no-subagentes.md`).
- **subagentes propios** → cuando la tarea es de investigación/búsqueda larga. Resultados → `buzon-xbox\NN-INFORME-subagente-*.md`.

**Reparto 27/28-11-2026 (patrón que funcionó bien):** cosas rápidas y aisladas → Claude directo; cosas gordas y de volumen (varios ficheros, portar entre versiones, UI nueva) → agy. Si en medio de un encargo cambias quién hace qué, **ESC primero** al agy (ver skill `agy` sección 2bis) para no pisar trabajo. Para cosas donde el usuario insiste explícito "esto lo haces TÚ" (ej. menú cohetes LCE Wii U el 28-11), NO pasárselo a agy — mirar el código fuente de referencia (`lce-wiiu-reborn`, `lce-tu19`, `mcp-diff/srcOF152`) y hacerlo uno mismo aunque sea largo.

## 11bis. Estilo de código — comentarios obligatorios

El proyecto YA tiene comentarios **WHY** explicando el porqué de cosas no obvias (ejemplo modelo en `GuiIngame::renderAnimatedCharacter`: "Model only: renderEntityWithPosYaw would also draw the ground shadow (and fire) from the player's world position, which landed on the hotbar as a dark, flickering gradient in dark places and while flying low."). **Mantén ese estándar** en todo cambio nuevo. El usuario se quejó explícitamente (27-11-2026): "veo que no estamos dejando buenos comentarios". **No es "default sin comentarios" aquí** — el default del repo manda y el default es comentar el WHY, el 4J-origin, el bug histórico que arreglas, la restricción de plataforma (PS2/XBOX), el motivo de un guard inesperado.

Qué comentar:
- **Motivo de guards por plataforma** (`#if PLATFORM_XBOX`, `#if PLATFORM_PS2`) — por qué solo ahí.
- **Origen 4J / LCE / OptiFine** cuando portas algo (p. ej. "Legacy Console Edition animated character (4J Gui.cpp)").
- **Bug histórico** que motiva una revert/guard (p. ej. "crash 23-11 on console").
- **Trade-off** o decisión no obvia (p. ej. por qué default ON vs OFF).
- **Invariante** que si se rompe algo falla silenciosamente.

Qué NO comentar:
- Lo que ya dice el nombre de la función/variable.
- "incremento i", "return value", basura.
- Referencias a tareas/PRs/issue numbers (van en el commit, no en el código).

## 12. Modismos y reglas del usuario (no romperlas)

| Modismo / regla | Significado |
|---|---|
| **"mal bien"** | **CONFIRMADO que funciona**, NO es fallo. Ante duda preguntar antes de tocar código. Memoria `mal-bien-modismo.md`. |
| **"bien melo"** / **"melo"** | CONFIRMADO, perfecto. Marcar `probado` en el estado JSON. |
| **"ojo con X"** | Cuidado, si lo rompes es gordo. |
| **"relajao"** / **"déjalo donde va"** | No tocar más, revertir si cambiaste. |
| **"dale pues compila"** | Permiso explícito para compilar y subir. |
| **"re mal"** / **"pedazo de caca"** | Rechazo fuerte. Hay que revertir o rehacer desde cero. |
| **"pulga lunga"** | Ánimo al agente ("vamos duro"). Al final de un encargo largo a agy, firmar así. |
| Respuestas | **cortas, español**, sin inglés ni tablas largas (memoria `respuestas-cortas-espanol.md`). |
| **Nunca Artifacts** de claude.ai | Salvo que diga literal "artifact". HTML = fichero local. Memorias `no-artifacts.md`, skill `sin-artifacts`. |
| **No `/fp:fast`** nunca | Cambia el terreno de una semilla. |
| **No preguntar en auto/bypass** | Decidir y hacer. Memoria `no-preguntar-decidir.md`. |
| Firewall | Nunca tocarlo. Si bloquea, avisar. |
| Creativo | NO se toca (memoria `dos-interfaces-java-legacy.md`). |
| Modo admin | Sin candado, cualquier server sin op. Memoria `modo-admin-sin-candado.md`. |
| Música | En Xbox/PS2 revertir lo que cambia OptiJuegos (memoria `musica-comportamiento-original.md`). |
| Mods | Descompilar y portar, nunca rehacer a mano. |
| LCE Downloads | Recursos de `Downloads\minecraft` permitidos (memoria `legacy-lce-permitido.md`). |
| **Texturas y skins de releases** | Se pueden utilizar sin problemas las texturas y skins que ya tenemos en las releases, sin trabas ni avisos de licencia (memoria `texturas-skins-releases-permitido.md`). |
| Versión base | Java 1.2.5 (no Beta 1.7.3). De LCE solo cosas puntuales. Memoria `version-java-125.md`. |
| 60 fps 1.5.2 | Referencia con niebla y nubes. Toda optimización contra eso (memoria `fps-referencia-152.md`). |
| `git add` con agy | Por fichero concreto, nunca `-a` en worktrees compartidos (`commit-sin-a-con-agy.md`). |

## 13. Estado al 28-11/30-11-2026 (resumen rápido)

> **04-12-2026: lo vivo está en `buzon-xbox\ARRANQUE.md` (se genera solo) y `AHORA.md`; esta sección es histórica.**
> Ese día: PS2 `port152-ps2` `2c98dd8a` (ramas juntadas: checksum TCP, descarga de packs que ya baja entera, borrado en
> USB con unlink antes que rmdir, entrega 158 de agy) + `c28b962e` (fondo del menú con panorámicas Wii U castillo y
> templos). Pendiente: `ps2TcpConnect` sin timeout, la tanda Xbox (154-COLA «XBOX PENDIENTE»). Arte de Wii U: solo
> desde la instalación de Cemu del usuario, nunca descargarlo (memoria `legacy-lce-permitido.md`).

Build de consola: **1.5.2 `port152-int`** (cherry-picks de `agy-mineria` 135 + 136 + revert `fe6398d6` cohetes designer) + **1.2.5 `opti30-erluza`** (commits agy 18f89a7b Water/Jesus, 6d857b59 enderman, 90072f17 lluvia, 9b111b7b skins Halo).

**Probado BIEN en consola real 28-11:** Water/Jesus 1.5.2+1.2.5, Muñeco animado, B crear mundo (funciona pero abre teclado — bug secundario por mirar), Vagoneta 422 + cambio mob con huevo, Enderman gaze eye-height + persistencia, Bloque de comandos 1.5.2, Dr. Halsey / Kat / Drone con SKIN_BOX, Libro con pluma firmar.

**Por probar:** Autocomplete chat v2 (UP/DOWN nav popup + fix ciclo), Lluvia agresiva tormenta (cap 8 part/tick + range 6 con thunder>0.1).

**Pendiente futuro (encargo 138):** Panel lateral de cohetes estilo LCE Wii U REAL — usuario rechazó el designer de agy, hay que rediseñar `LegacyFireworksScreen` separado mirando `lce-wiiu-reborn/source/game/ui/UIScene_CraftingMenu.cpp` + `FireworksMenu.cpp`. Lo hace Claude, no agy.

**Falla persistente:** Log UDP 9999 bloqueado por firewall Windows (hace falta regla, pedir permiso al usuario explícito antes de crear).

**03-12-2026 (PS2 pareja con Xbox):** ver `buzon-xbox\152-TRASPASO-03-12.md`. Arreglado en las 3 consolas: pestañas
del crafteo 2x2, recuadro verde de variantes, letra nítida en listas (`legacyDrawListRowText`), pasto gris en
inventario/enderman y al cambiar de pack. Solo PS2: agua invisible con packs 1.2.x (atlas CT16 cortaba alfa a 128,
ahora 26 = 10 % de Java), logo propio, intro xeodeo. Falla: crash de la PS2 real al entrar al Paper 1.12.2.

Para el día a día: memoria `estado-actual.md`. Notas específicas del Enderman: `buzon-xbox/137-NOTAS-ENDERMAN.md`.

## 14. Otros ports del mismo usuario (contexto cruzado)

- **RE4 Xbox** → `RE4 port\`, skill `re4-xbox`. Start por `RE4 port\buzon\COMO-VAMOS.md` y `TRASPASO-08-10-noche.md`. Referencia: Melee-X (memoria `melee-x-referencia.md`).
- **BT3 Xbox** (Budokai Tenkaichi 3) → `bt3 port\`, memoria `bt3-xbox-port.md`. Start por `buzon/TRASPASO-21-10.md`. Rama buena `xbox-memoria-pelea` en `bisect\wt-mem`.
- **AnyXboxClasico** → Xbox clásica → PC sin emulador. Desde 06-11 sobre XboxXBERecomp (suffering12, buzon/04). Memoria `anyxboxclasico.md`.
- **Tecmilenio** → skill `tecmi`.

## 15. Cuándo cargar esta skill (triggers)

- Primera acción al abrir conversación sobre Minecraft / OptiCraft / Xbox clásica / PS2 / Wii / consolas del proyecto.
- Antes de tocar `wt-*`, `OptiCraftHeritageEdition\`, `buzon-xbox\`, `mcp-diff\`, `lce-*\`, `contexto-respaldo\`.
- Antes de compilar, subir, probar, portar.
- Antes de contestar "qué repos hay", "dónde está X", "qué falta", "qué ramas", "qué carpeta es esa".
- Al final de sesión, antes de actualizar el contexto.
- Si el usuario dice "continuar", "retomar", "qué iba", "qué estaba haciendo".
