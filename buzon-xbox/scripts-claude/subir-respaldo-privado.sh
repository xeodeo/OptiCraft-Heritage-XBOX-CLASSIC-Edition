#!/bin/sh
# Sube Desktop/RESPALDO-OPTICRAFT a un repositorio PRIVADO. Espera hasta 2 h a que exista y se niega si es público.
set -e
SAL="${1:-/c/Users/xeodeo/Desktop/RESPALDO-OPTICRAFT}"; N="${2:-xeodeo/OptiCraft-respaldo-privado}"; U="https://github.com/$N.git"
export GIT_TERMINAL_PROMPT=0 GCM_INTERACTIVE=never
i=0; until git ls-remote "$U" >/dev/null 2>&1; do i=$((i+1)); [ $i -lt 360 ] || { echo "no existe $N"; exit 1; }; sleep 20; done
# Sin credenciales, un repo privado responde 404. Cualquier otra respuesta: no se sube.
c=$(curl -s -o /dev/null -w '%{http_code}' "https://github.com/$N"); [ "$c" = 404 ] || { echo "NO SE SUBE: $N no parece privado (HTTP $c)"; exit 1; }
cd "$SAL"; [ -d .git ] || git init -q -b main
git config user.name xeodeo; git config user.email "$(git -C "/c/Users/xeodeo/Desktop/Minecraft en xboox clasico/OptiCraftHeritageEdition" config user.email)"
git config core.autocrlf false; git config core.compression 0; git config http.postBuffer 157286400
printf '_*\n' > .gitignore
git remote get-url origin >/dev/null 2>&1 || git remote add origin "$U"
# Una parte por push: GitHub corta los de más de 2 GB
for p in LEEME.md 4- 1- 2- 3-; do
  git add .gitignore SHA256.txt ./$p*; git diff --cached --quiet || git commit -q -m "Respaldo $(date +%d-%m-%Y): $p"
  git push -q -u origin main && echo "subido $p"
done
[ "$(git rev-parse HEAD)" = "$(git ls-remote origin refs/heads/main | cut -f1)" ] && echo "VERIFICADO: GitHub tiene lo mismo que este PC"
