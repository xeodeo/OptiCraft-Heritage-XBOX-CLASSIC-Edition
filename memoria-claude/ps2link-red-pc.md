---
name: ps2link-red-pc
description: Probar en PS2 real por ps2link cambia la red del PC; usar los .bat PONER/QUITAR y dejarla siempre restaurada
metadata:
  node_type: memory
  type: feedback
  originSessionId: 1d3ec115-2213-498b-a727-6600f49f755b
  modified: 2026-12-02T14:50:17.909Z
---

Para lanzar el juego en la PS2 real por red (ps2link + ps2client, `ps2-tools\`) hay que tocar la IP del
cable Ethernet del PC; el usuario tiene miedo de que se le dañe la red y no quiere que quede nada distinto.
Usar SOLO `buzon-xbox/scripts-claude/ps2link/red-PONER-ps2link.bat`, `lanzar-juego-ps2link.bat` y
`red-QUITAR-ps2link.bat` (este último al terminar, siempre). Nunca el firewall.

**Why:** 02-12-2026 un `New-NetIPAddress` mío apagó el DHCP del cable y borró 192.168.0.18 (la IP del log
UDP); además `-SkipAsSource` impedía conectar. Lo pidió: "déjalo anotado... un .bat por si volvemos a hacer
todo eso, no quiero dejar nada abierto diferente".

**How to apply:** ps2link desde OPL arranca en 192.168.1.10 (no lee su IPCONFIG.DAT). Antes de pedirle
comandos de admin, dar el .bat; al acabar la sesión de pruebas recordarle QUITAR. Detalle en buzón 151.
Ver [[pcsx2-prueba-ps2]], [[pocas-pruebas-consola]].
