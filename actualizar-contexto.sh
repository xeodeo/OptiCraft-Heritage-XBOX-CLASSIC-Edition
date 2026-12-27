#!/bin/sh
# Copia el contexto del proyecto a esta carpeta y lo sube como rama "contexto" al remoto "xbox".
# Uso (Git Bash): sh actualizar-contexto.sh
set -e
AQUI="$(cd "$(dirname "$0")" && pwd)"
RAIZ="$AQUI/.."
MEM="/c/Users/xeodeo/.claude/projects/C--Users-xeodeo-Desktop-Minecraft-en-xboox-clasico-OptiCraftHeritageEdition/memory"

rm -rf "$AQUI/buzon-xbox" "$AQUI/memoria-claude" "$AQUI/mcp-diff" "$AQUI/claude"
mkdir -p "$AQUI/mcp-diff/optifine152" "$AQUI/claude/skills"

cp -r "$RAIZ/buzon-xbox" "$AQUI/buzon-xbox"
rm -f "$AQUI/buzon-xbox/BUILD.lock"
# GitHub rejects files over 100 MB (15-12: assets-ps2-04-12.pak, 412 MB). Big paks/zips stay only on the PC;
# their names go to GRANDES-NO-SUBIDOS.txt so it is known they exist.
find "$AQUI/buzon-xbox" -type f -size +90M > "$AQUI/GRANDES-NO-SUBIDOS.txt"
find "$AQUI/buzon-xbox" -type f -size +90M -delete
# 26-12: the test folders from 240 on hold compiled programs, Mojang's server.jar and dumps that can be
# made again (over 1 GB). Only sources, scripts, reports and photos go up.
filtrar() {
  find "$AQUI"/buzon-xbox/2[4-9][0-9]-* -type f \( -name '*.exe' -o -name '*.jar' -o -name '*.class' -o -name '*.o' \
    -o -name '*.obj' -o -name '*.lib' -o -name '*.pdb' -o -name '*.dll' -o -name '*.pak' -o -name '*.iso' -o -name '*.ogg' -o -name '*.mca' -o -name '*.ninja*' -o -size +1M \) "$@"
}
filtrar -print >> "$AQUI/GRANDES-NO-SUBIDOS.txt"
filtrar -delete
cp -r "$MEM" "$AQUI/memoria-claude"

# MCP: scripts, listas, arnés y herramientas (el código descompilado se regenera con rehacer.sh)
for f in rehacer.sh comparar.sh solo125 solo152 comunes cambiadas contenido152 urls125.txt l125 l152 n152 dec125.log dec152.log; do
  [ -e "$RAIZ/mcp-diff/$f" ] && cp -r "$RAIZ/mcp-diff/$f" "$AQUI/mcp-diff/"
done
cp -r "$RAIZ/mcp-diff/tools" "$RAIZ/mcp-diff/arnes152" "$AQUI/mcp-diff/"
rm -f "$AQUI/mcp-diff/arnes152/"*.class
for f in clases-tocadas.txt dec.log remap.log; do
  [ -e "$RAIZ/mcp-diff/optifine152/$f" ] && cp "$RAIZ/mcp-diff/optifine152/$f" "$AQUI/mcp-diff/optifine152/"
done

# Herramientas sueltas de la carpeta del proyecto (scripts de xemu/gdb/autotest, extract-xiso, servidor de prueba)
rm -rf "$AQUI/herramientas"
mkdir -p "$AQUI/herramientas/xbox-spike" "$AQUI/herramientas/xbox-tools" "$AQUI/herramientas/servidor-1.2.5"
for f in "$RAIZ"/xbox-spike/*.ps1 "$RAIZ"/xbox-spike/*.py "$RAIZ"/xbox-spike/*.sh "$RAIZ"/xbox-spike/autopilot*.txt; do
  [ -f "$f" ] && cp "$f" "$AQUI/herramientas/xbox-spike/"
done
[ -f "$RAIZ/xbox-tools/extract-xiso-Win64_Release.zip" ] && cp "$RAIZ/xbox-tools/extract-xiso-Win64_Release.zip" "$AQUI/herramientas/xbox-tools/"
for f in iniciar.bat server.properties; do
  [ -f "$RAIZ/servidor-1.2.5/$f" ] && cp "$RAIZ/servidor-1.2.5/$f" "$AQUI/herramientas/servidor-1.2.5/"
done

# Guías y skills de Claude/agy
cp /c/Users/xeodeo/Desktop/COMO-USAR-AGY.md "$AQUI/claude/" 2>/dev/null || true
cp /c/Users/xeodeo/.claude/CLAUDE.md "$AQUI/claude/CLAUDE-global.md" 2>/dev/null || true
cp /c/Users/xeodeo/.claude/settings.json "$AQUI/claude/settings.json" 2>/dev/null || true
for s in agy orca-cli orchestration orca-computer-use re4-xbox ps3 graphify opticraft; do
  [ -e "/c/Users/xeodeo/.claude/skills/$s" ] && cp -rL "/c/Users/xeodeo/.claude/skills/$s" "$AQUI/claude/skills/"
done

# Memorias de los otros proyectos de Xbox/consolas (los del trabajo NO se suben)
rm -rf "$AQUI/memoria-otros"
mkdir -p "$AQUI/memoria-otros"
for p in C--Users-xeodeo-Desktop-Minecraft-en-xboox-clasico-ps3 C--Users-xeodeo-Desktop-RE4-port \
         C--Users-xeodeo-Downloads-Desktop-de-kevin-Classic-Xbox-Loader; do
  [ -d "/c/Users/xeodeo/.claude/projects/$p/memory" ] && cp -r "/c/Users/xeodeo/.claude/projects/$p/memory" "$AQUI/memoria-otros/$p"
done
find "$AQUI/claude" -name "__pycache__" -type d -exec rm -rf {} + 2>/dev/null || true

cd "$AQUI"
[ -d .git ] || { git init -q -b contexto; git remote add xbox https://github.com/xeodeo/OptiCraft-Heritage-XBOX-CLASSIC-Edition.git; }
git add -A
NOMBRE="$(git -C "$RAIZ/OptiCraftHeritageEdition" config user.name)"
CORREO="$(git -C "$RAIZ/OptiCraftHeritageEdition" config user.email)"
git -c user.name="$NOMBRE" -c user.email="$CORREO" commit -q -m "Contexto del proyecto $(date +%d-%m-%Y_%H:%M)" || echo "sin cambios"
git push -u xbox contexto
