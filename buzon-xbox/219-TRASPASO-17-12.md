# 219 — Traspaso 17-12 tarde (fin de chat)

## Estado de las ramas (todo con push a `xbox`, todo SUBIDO a la Xbox 17:20, md5/tamaño OK)
- 1.6.4 `port164` (wt-164) = baa1da0d (incluye Wurst del otro chat, buzon 218, y 217).
- 1.5.2 `xbox-igualada-0612` (wt-xbox-igualada) = 6e861b67.
- 1.2.5 `opti30-erluza` (wt-opti30) = a14b4b92.

## Hecho hoy (informes en buzon)
- 212/214 caballos en TODOS los traductores (1.7-26.3). 213 auditoría tanda 2 + tope Xbox objetivo 16/camino 32 (ad64cb1c).
- 215 cielo negro en servidores superplanos (WorldClient re-registra el provider) en las 3.
- 216 la 1.6.4 entra a servidores 1.2.5 (proto 29) y 1.5.2 (61): OK en xemu, sin cambios.
- 217 soltar objetos/creativo (uso tras liberar, SetSlot ventana 0, traductores ranura -1, ids reales) en las 3 + espada en creativo no rompe (solo 1.6.4).
- Consola real: round/lround/llround de la UCRT usan SSE2 -> versiones x87 en src/xbox/runtime/XboxP3Math.c (cuelgue al entrar a 1.20.1).
- fps: sonda GPU apagada (daba tirón cada 10 s) + vsync D3DPRESENT_INTERVAL_ONE_OR_IMMEDIATE (lluvia se clavaba en 30.0). Usuario: lluvia/inventario PERFECTO.
- Usuario confirmó 1.6.4: generación (f6), HUD (f7), comandos/chat (f8), red 78 (f9).

## Pendiente (orden sugerido)
1. Que el usuario pruebe: modo Wurst en su servidor 3DS (tarjeta 164-admin-wurst; luego portar a 1.5.2/1.2.5), 1.20.1 soltar+caballos, superplano, 1.6.4 en servidores 1.2.5/1.5.2.
2. Chunks que no cargan tras teletransportarse (tarjeta todas-chunks-cola) — ¿cola de mallas o el servidor no los manda?
3. Auditoría 1.6.4 tanda 3: barca/vagoneta; lava y redstone (medir antes en consola); estadística de daño; cabeza de pistón en creativo.
4. Traductores: claves de chat sin traducir (commands.summon.success); sin probar 1.9.x/1.12/1.12.1; PreFlattening ignora "Set Held Item"; arenisca cincelada blanca en la tabla del pak; herramientas dañadas desde creativo sin NBT a 1.13+.
5. Nubes negras en mundo normal en servidor: no reproducidas; si vuelve, foto + posición.
6. PS2: ver final de PLATAFORMAS-QUE-HACER.md (lluvia/vsync, 217, PreFlattening, cherry-picks).

## Servidores del usuario abiertos (NO apagar sin preguntar)
- 1.6.4 `servidor-1.6.4-prueba` :25574 (RCON 25584 pw opticraft), enable-command-block=true; zona de bloques de comandos en -122,66,545 (región r.-1.1 creada a mano).
- 1.20.1 `servidor-1.20.1` :25569 (RCON 25577) en creativo; caballos junto al spawn 216,101,-462.
- El PC va justo de RAM: Claude Code ya mató una vez servidores y escuchador. Escuchador UDP: `python -I escuchar_log.py 9999` en OptiCraftHeritageEdition/xbox-spike.

## Trucos aprendidos hoy
- Crash en consola: `map address` = dirección + 0x3F0000; buscar en el .map de ESA build (normal vs exp distintos). Guardar el .map antes de recompilar.
- SSE2 que queda en la UCRT: `scripts/xbox/patch_sse2_moves.ps1` lista "SSE2 left in ..." (dumpbin x86 de VS2022 14.44). Toda función de librería de esa lista que el juego llame = cuelgue en consola real.
- Scripts de compilar/subir estaban en el scratchpad de este chat (se pierde): compilar = cmake --build presets xbox-release y xbox-release-exp en cada worktree con BUILD.lock; subir = FTP a F/Games/OptiCraft/<ver> (ver memoria subir-a-consola-ftp).
