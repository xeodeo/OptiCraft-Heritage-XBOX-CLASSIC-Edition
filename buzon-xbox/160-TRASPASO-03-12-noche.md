# 160 — Traspaso 03-12 noche (PS2 a tope, Xbox pendiente)

## Dónde está todo
- Rama buena PS2+Xbox 1.5.2: `wt-152-ps2` (port152-ps2). Últimos commits: 9b926a53 (login MS de agy, solo PS2),
  764e2b27 (Claude: readUrl/postUrl stub en PS2, 403, teclado USB apagado), 23336aa8 (connect con timeout: refrescar
  Multijugador con server muerto congelaba), 89a3a3cd (socket no falla por errno viejo + logs de por qué se corta HTTPS).
- ELF de prueba (sin login): worktree `wt-ps2-usb` (detached, cambios sin commit = los mismos arreglos) →
  `buzon-xbox\OptiCraft-ps2-157-arreglado.elf`. PENDIENTE copiarlo a la USB `E:\APPS\OptiCraft152\OptiCraft.elf`.
- Irx de teclado/ratón quitados de la USB (colgaban el arranque): en `%TEMP%\irx-usb-quitados`.
- Netlog UDP 9999 escuchando (xbox-spike\escuchar_log.py → xbox-spike\netlog.txt; lo de hoy desde la línea 441124).

## Probado en PS2 real hoy
- Skins: buscar OK (minotar HTTP). Usar: dice guardada pero no se ve ni sale en la lista (se guarda en la MC) → agy 158 p.21: a la USB.
- Modrinth: búsqueda HTTPS OK; descarga se corta a 32 KB (NoConnection) → 89a3a3cd añade SO_ERROR + logs; volver a probar.
- Multijugador: refrescar con server apagado → muy lento (no cuelgue) → 23336aa8.
- Con usbd/ps2kbd/ps2mouse.irx en data/irx NO arranca (log `158-debug-cuelgue-kbd.log`).

## agy
Sin cuota hasta ~17:10. Al volver: lee el final de `158-ENCARGO-agy-login-microsoft.md` (puntos 4-21, orden: 10, 21,
4-9, 11-20). Escuchador: `--hecho "LOGIN LISTO [0-9a-f]{7,}" --informe ...158-INFORME-agy.md`.
Regla: Claude lee TODO el diff de agy antes de aceptarlo (memoria revisar-codigo-agy).

## Documentación
`159-PS2-HILOS-HARDWARE.md` (la escribe un agente: hilos, prioridades, IOP, aprovechamiento VU0/VU1/IOP/SPU2/IPU/scratchpad).

## Xbox pendiente
Sección "XBOX PENDIENTE" de `154-COLA-TRAER-DE-ERLUZA.md`. Tras 89a3a3cd hay que compilar Xbox (ConsoleTls.cpp incluye platform/Log.h).

## Añadido después
- af057077: skins descargadas en PS2 → <USB>/skins (la MC solo se lee).
- d6c0e26e: newfeatures.pak generado por Claude (jar oficial 26.3 en `mc-26.3\`, herramienta de erluza en
  `tools/`, doc `docs/NEWFEATURES.md`). Copia lista en `buzon-xbox\newfeatures.pak` → USB `APPS\OptiCraft152\`.
  Xbox: copiarlo junto al XBE (pendiente Xbox).
- 159-PS2-HILOS-HARDWARE.md escrito: std::thread en PS2 = prioridad 60 (por encima de main y lwIP), errno global,
  VU1 solo terreno opaco y se apaga si el atlas no es 256, vsync en bucle; ver sus 5 oportunidades.
