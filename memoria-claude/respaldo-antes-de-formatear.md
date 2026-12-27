---
name: respaldo-antes-de-formatear
description: El usuario va a formatear el PC (dicho 27-12-2026); cómo se hace el respaldo privado cifrado y qué queda fuera
metadata:
  type: project
---
El 27-12-2026 el usuario dijo que va a formatear y no quiere perder nada de lo que se usa para compilar (paks de todas las
versiones, iconos, datos). Quiere el archivo con contraseña y en GitHub.

**Why:** los datos, paks, XDK y PS2 no están en git, y el repo `xbox` es PÚBLICO.
**How to apply:** `CLAVE=... sh buzon-xbox/scripts-claude/respaldo-privado.sh`, repetido justo antes de formatear, y también
[[respaldo-contexto]]. Subirlo solo a un repo privado. No guardar la contraseña en memorias ni en el buzón: la rama
`contexto` es pública. Ver también [[paks-respaldo]].
