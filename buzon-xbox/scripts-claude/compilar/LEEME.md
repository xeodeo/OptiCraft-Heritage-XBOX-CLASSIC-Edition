# Scripts de compilar y subir (rescatados 17-12 del chat que murió)
- 1.6.4: `powershell -File bx164.ps1` (wt-164, exp + normal) -> copiar 4 XBE a ClassicXboxLoader\...\OptiCraft\1.6.4 -> `sh subir164.sh xbe`
  (cadena-164.sh hace todo con BUILD.lock; OJO: ruta con espacios, comillar).
- 1.5.2: `bx.ps1` (wt-xbox-igualada) + `subir152.sh`. 1.2.5: `bxopti30.ps1` (wt-opti30) + `subir125.sh`.
- `depsfix.ps1`: Set-DepsCodepage, igualar página de códigos con rules.ninja de cada árbol.
- Los logs de compilación se escriben aquí mismo (*.log).
