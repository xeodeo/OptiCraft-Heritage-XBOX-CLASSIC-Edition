#!/bin/sh
# Respaldo PRIVADO de todo lo que hace falta para compilar y NO está en el repo público (paks, datos, iconos, XDK, PS2...).
# Uso (Git Bash):  CLAVE='...' sh respaldo-privado.sh [carpeta de salida]     (sin CLAVE la pregunta por teclado)
# Repetirlo justo antes de formatear: los agentes siguen haciendo commits.
# Lleva material de Mojang, Microsoft, Sony y la LCE: solo para un repositorio PRIVADO, nunca el público.
set -e
R="/c/Users/xeodeo/Desktop/Minecraft en xboox clasico"
LANZ="/c/Users/xeodeo/Downloads/ClassicXboxLoader/downloads/OptiCraft_extracted/OptiCraft"
AST="/c/Users/xeodeo/Downloads/xeolauncher/assets"
Z="/c/Program Files/7-Zip/7z.exe"
SAL="${1:-/c/Users/xeodeo/Desktop/RESPALDO-OPTICRAFT}"
if [ -z "$CLAVE" ]; then printf 'Contraseña: '; stty -echo; read -r CLAVE; stty echo; echo; fi
[ -n "$CLAVE" ] || { echo "sin contraseña no se empaqueta"; exit 1; }
[ ! -e "$SAL" ] || { echo "$SAL ya existe: muévela antes"; exit 1; }
mkdir -p "$SAL"
T="$SAL/_montaje"; mkdir -p "$T"

# Enlaces duros: el montaje no ocupa disco y no se copia nada dos veces.
pon() { # origen destino-relativo-a-la-parte
  [ -e "$1" ] || { echo "FALTA: $1" | tee -a "$SAL/FALTAN.txt"; return 0; }
  mkdir -p "$(dirname "$T/$2")"; cp -rl "$1" "$T/$2"
}

# 1. Lo que va en la consola: los 4 assets.pak, newfeatures.pak, XBE, iconos .tbn y lanzador
pon "$LANZ" "1-paks-y-builds/OptiCraft"

# 2. Datos, iconos y fuentes para compilar las 4 versiones de Xbox
D=2-datos-y-herramientas/proyecto
pon "$R/OptiCraftHeritageEdition/data" "$D/OptiCraftHeritageEdition/data"
pon "$R/wt-152-codex/build/xbox-release/port152-data" "$D/wt-152-codex/build/xbox-release/port152-data"
pon "$R/wt-164/build/port164-data" "$D/wt-164/build/port164-data"
pon "$R/wt-1710/build/port1710-data" "$D/wt-1710/build/port1710-data"
pon "$R/contexto-respaldo/logos" "$D/contexto-respaldo/logos"
for v in v125 v152 v164 v1710; do pon "$R/mcp-diff/$v/jars" "$D/mcp-diff/$v/jars"; done
pon "$R/mcp-diff/v1710/jarassets" "$D/mcp-diff/v1710/jarassets"
pon "$R/mcp-diff/v1165/client.jar" "$D/mcp-diff/v1165/client.jar"
pon "$R/mcp-diff/v1165/sounds" "$D/mcp-diff/v1165/sounds"
pon "$R/mcp-diff/v263/client.jar" "$D/mcp-diff/v263/client.jar"
pon "$R/mcp-diff/optifine152/OptiFine_1.5.2_HD_U_D5.zip" "$D/mcp-diff/optifine152/OptiFine_1.5.2_HD_U_D5.zip"
pon "$R/mcp-diff/optifine164/OptiFine_1.6.4_HD_U_D1.jar" "$D/mcp-diff/optifine164/OptiFine_1.6.4_HD_U_D1.jar"
pon "$R/mcp-diff/chococraft-1710" "$D/mcp-diff/chococraft-1710"
# Iconos de botones, crafteo, casillas y panorámicas: de aquí los leen scripts/xbox/make_*.py
pon "$R/minecraft-legacy original/Minecraft.Client/Common/Media/Graphics" "$D/minecraft-legacy original/Minecraft.Client/Common/Media/Graphics"
pon "$R/minecraft-legacy original/Minecraft.Client/Common/res/TitleUpdate/DLC" "$D/minecraft-legacy original/Minecraft.Client/Common/res/TitleUpdate/DLC"
pon "$R/lce-tu19/Minecraft.Client/Common/Media/Graphics" "$D/lce-tu19/Minecraft.Client/Common/Media/Graphics"
pon "$R/texturas" "$D/texturas"
pon "$R/xdk/5849/sdk/XDK/xbox" "$D/xdk/5849/sdk/XDK/xbox"
pon "$R/xbox-tools/artifacts" "$D/xbox-tools/artifacts"
pon "$R/xbox-tools/extract-xiso-Win64_Release.zip" "$D/xbox-tools/extract-xiso-Win64_Release.zip"
pon "$R/wt-xbox-igualada/tools/pcm_sfx/pcm_sfx.exe" "$D/wt-xbox-igualada/tools/pcm_sfx/pcm_sfx.exe"
# Del launcher solo los sonidos e idiomas que usan los scripts, no los 1,2 GB
python -I - "$(cygpath -m "$AST")" "$(cygpath -m "$T/2-datos-y-herramientas/launcher-assets")" <<'E'
import json,os,sys
a,d=sys.argv[1:]
for i in ("pre-1.6.json","legacy.json","1.7.10.json"):
    os.makedirs(d+"/indexes",exist_ok=True); os.link(f"{a}/indexes/{i}",f"{d}/indexes/{i}")
    for o in json.load(open(f"{a}/indexes/{i}",encoding="utf-8"))["objects"].values():
        h=o["hash"]; p=f"objects/{h[:2]}/{h}"
        if not os.path.exists(f"{d}/{p}"):
            os.makedirs(os.path.dirname(f"{d}/{p}"),exist_ok=True); os.link(f"{a}/{p}",f"{d}/{p}")
E

# 3. PS2: datos con el audio ya convertido, pak, packs de texturas y herramientas de compilar
pon "$R/wt-152-ps2/bin/ps2/usb/MCBETA" "3-ps2/proyecto/wt-152-ps2/bin/ps2/usb/MCBETA"
pon "$R/buzon-xbox/assets-ps2-04-12.pak" "3-ps2/proyecto/buzon-xbox/assets-ps2-04-12.pak"
pon "$R/OptiCraftHeritageEdition/psdevwindows" "3-ps2/proyecto/OptiCraftHeritageEdition/psdevwindows"

# 4. Código que solo está en este PC: commits sin subir, stashes y cambios sin commit de cada worktree
G="$T/4-codigo-sin-subir"; mkdir -p "$G/worktrees"
git -C "$R/OptiCraftHeritageEdition" fetch -q xbox
if [ "$(git -C "$R/OptiCraftHeritageEdition" rev-list --count --branches --not --remotes=xbox)" -gt 0 ]; then
  git -C "$R/OptiCraftHeritageEdition" bundle create "$(cygpath -m "$G/ramas-sin-subir.bundle")" --branches --not --remotes=xbox 2>&1 | tail -1
fi
# Ramas quitadas de GitHub (refs/archivo/*, ver 253-RAMAS-BORRADAS): las que tengan commits que ya no estén en ninguna rama
if [ "$(git -C "$R/OptiCraftHeritageEdition" rev-list --count --glob='refs/archivo/*' --not --remotes=xbox)" -gt 0 ]; then
  git -C "$R/OptiCraftHeritageEdition" bundle create "$(cygpath -m "$G/ramas-archivadas.bundle")" --glob='refs/archivo/*' --not --remotes=xbox 2>&1 | tail -1
fi
git -C "$R/OptiCraftHeritageEdition" stash list > "$G/stashes.txt"
n=0; while [ $n -lt "$(wc -l < "$G/stashes.txt")" ]; do
  git -C "$R/OptiCraftHeritageEdition" stash show -p --binary "stash@{$n}" > "$G/stash-$n.patch"; n=$((n+1)); done
for w in "$R"/OptiCraftHeritageEdition "$R"/wt-*; do
  b=$(basename "$w"); [ -n "$(git -C "$w" status --porcelain 2>/dev/null)" ] || continue
  o="$G/worktrees/$b"; mkdir -p "$o"
  { git -C "$w" branch --show-current; git -C "$w" rev-parse HEAD; git -C "$w" status --porcelain; } > "$o/estado.txt"
  git -C "$w" diff --binary HEAD > "$o/cambios.patch"
  git -C "$w" ls-files --others --exclude-standard -z | (cd "$w" && xargs -0 -r cp --parents -t "$o")
done

cat > "$SAL/LEEME.md" <<'E'
# Respaldo privado de OptiCraft

NO subir a un repositorio público: lleva archivos de Mojang, Microsoft, Sony y la Legacy Console Edition.

Abrir el `.7z.001` de cada parte con 7-Zip o WinRAR, con todos sus trozos en la misma carpeta. Pide la contraseña.

- `1-paks-y-builds`: carpeta `OptiCraft` del lanzador (los `.pak`, los `.xbe` y los iconos de 1.2.5, 1.5.2, 1.6.4 y 1.7.10).
- `2-datos-y-herramientas`: `proyecto/` se copia encima de `Desktop\Minecraft en xboox clasico\` (cada cosa ya está en su
  ruta). `launcher-assets/` es la carpeta `<A>` de docs/GAME_DATA.md.
- `3-ps2`: igual, `proyecto/` encima de la carpeta del proyecto.
- `4-codigo-sin-subir` (las ramas quitadas de GitHub van en `ramas-archivadas.bundle`, con `refs/archivo/*`): `git fetch ramas-sin-subir.bundle 'refs/heads/*:refs/heads/rescate/*'`; los `cambios.patch` van con
  `git apply` sobre el commit que dice su `estado.txt`.

Fuera de aquí: el código (repo público), el buzón y las memorias (rama `contexto`), Visual Studio 2022, Python, ffmpeg, y los
otros proyectos del PC (RE4, BT3, PS3, lanzador).
`SHA256.txt` tiene la suma de cada trozo.
E

# Trozos de 95 MB: GitHub no admite archivos de más de 100 MB. -mhe cifra también los nombres.
# La contraseña va como argumento: por la entrada estándar 7-Zip crea el archivo pero luego no lo puede comprobar.
export MSYS2_ARG_CONV_EXCL='-p'   # que Git Bash no la convierta en una ruta si lleva /
for p in "$T"/*/; do
  p=$(basename "$p")
  ( cd "$T/$p"
    "$Z" a -t7z -mx=5 -m0=lzma2:d=128m -mmt=4 -mhe=on "-p$CLAVE" -v95m -bso0 -bsp0 "$(cygpath -w "$SAL")\\$p.7z" . > "$SAL/_$p.log" 2>&1 \
      && "$Z" t "-p$CLAVE" -bso0 -bsp0 "$(cygpath -w "$SAL")\\$p.7z.001" >> "$SAL/_$p.log" 2>&1 \
      && echo "OK $p" || echo "FALLO $p (ver _$p.log)" ) &
done
wait
rm -rf "$T"
(cd "$SAL" && sha256sum ./*.7z.* > SHA256.txt)
ls -la "$SAL"
