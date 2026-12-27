# 246 - Trozos sin dibujar, rayas claras y ticks pendientes (26-12)

Aplicado con `scripts-claude/compilar/portar-246.py` (+ corrección del turno). Sin commit hasta que compile. Cola: `cola-246.sh`.

| Arreglo | 1.7.10 | 1.6.4 | 1.5.2 | 1.2.5 | PS2 |
|---|---|---|---|---|---|
| Turnos en PcLegacyMeshScheduler | escrito | escrito | escrito | escrito | FALTA: usa el planificador de RenderGlobal (PLATFORM_MESH_BUDGET), mirar si le pasa |
| insetQuadUvs en RenderAPI_D3D8_XBOX | escrito | escrito | escrito | escrito | no aplica (otro render); mirar si se ven rayas |
| NextTickListEntrySpreadHash | juntado (optgen) | escrito | escrito | escrito | escrito, sin compilar |

- Trozos: log de consola 1.6.4 26-12, quieto en la fortaleza: 214 publicaciones en 5 s y neverBuilt in view=10 sin bajar. El orden era solo por cercanía. Causa deducida del código y el log; simulación: viejo deja los 10, nuevo los llena en 26 cuadros. NO reproducido en xemu ni en consola todavía.
- Rayas: terrain.png fila 14 col 0 (ladrillo del Nether), a la derecha lana gris clara (154,161,161), arriba crema. v=224/256 en short normalizado = 0,874996 (fila de arriba). Filas 9-15 afectadas. Mitad de la causa probada con números; verlo en consola.
