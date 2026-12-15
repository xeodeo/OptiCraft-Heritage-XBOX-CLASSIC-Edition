---
name: ninja-deps-codepage
description: "Al compilar Xbox, la consola tiene que tener la MISMA página de códigos que el prefijo de rules.ninja de ese árbol, o quedan .obj viejos"
metadata:
  node_type: memory
  type: project
  originSessionId: c442c527-a64a-49b6-90a0-3668c0534cec
  modified: 2026-12-11T00:06:46.593Z
---

cl.exe está en español y escribe "Nota: inclusión del archivo:" con la página de códigos que tenga la consola. Ninja solo apunta las dependencias si ese texto coincide byte a byte con el `msvc_deps_prefix` de `build/<preset>/CMakeFiles/rules.ninja`. CMake guarda ese prefijo al CONFIGURAR, con la consola que hubiera en ese momento, así que cada árbol puede tenerlo distinto. Comprobado el 10-12:
- `wt-xbox-igualada`: cp850 (ó = A2);
- `wt-opti30`: UTF-8 (ó = C3 B3).

Si no coinciden, ninja guarda 0 dependencias por .obj, y al cambiar una cabecera no se recompila nada de lo que la incluye.

**Why:** el 10-12-2026 una virtual nueva en Entity.h dejó unos 1000 .obj viejos: cámara dentro de la cabeza, luz rara en la barra y crash en el comercio. Después, forzar cp850 en todos los árboles rompió las dependencias de `wt-opti30`, que tiene el prefijo en UTF-8.

**How to apply:**
- No fijes una página a ciegas: lee el byte que va tras "inclusi" en `rules.ninja` y pon la consola en esa página antes de `cmake --build`. A2 es cp850; C3 B3 es UTF-8.
- La función `Set-DepsCodepage` ya hace eso. Está en `buzon-xbox/scripts-claude/compilar-y-subir.ps1`, que la llama después de configurar, y en `depsfix.ps1`/`bx.ps1` del scratchpad.
- Comprueba con el `ninja.exe` del propio árbol: `ninja.exe -t deps <obj>` debe dar #deps > 0. El ninja de VS es más viejo y borra el log.
- Un árbol que se compiló con la página equivocada necesita una vez `--clean-first`.

Relacionado: [[compilar-todas-versiones]], [[una-compilacion-a-la-vez]].
