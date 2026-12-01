---
name: ps2-mc-log-level-gotcha
description: "PS2 preset ps2-release pasaba MC_LOG_LEVEL=0; eso elimina TODAS las macros MC_LOG_* y neutraliza McLog::openSessionFile y ps2NetLogSend. Ya no, cmake/ps2.cmake sube a 1 si PS2_NETLOG_HOST esta activo"
metadata:
  node_type: memory
  type: feedback
  originSessionId: cab11e84-d8db-436b-b7c2-f5ac49529d20
  modified: 2026-12-01T00:58:25.952Z
---

El preset `ps2-release` de CMake compilaba con `-DMC_LOG_LEVEL=0`. A nivel 0 las macros `MC_LOG_ERROR/WARN/INFO/DEBUG/TRACE` del `platform/Log.h` quedan como no-op, y `McLog::openSessionFile()`, `McLog::write()`, `ps2NetLogSend()` se expanden a nada porque todo su cuerpo esta dentro de `#if MC_LOG_LEVEL > 0`.

Sintoma: la build PS2 no escribe `mass:/MCBETA/debug.log` ni manda UDP a 192.168.0.18:9999 aunque el codigo parezca correcto. El usuario reporta "no llega ningun log".

Arreglo (30-11-2026, `05136e7a`): `cmake/ps2.cmake:338-344` detecta si `PS2_NETLOG_HOST` esta definido y sube automaticamente `_PS2_EFFECTIVE_LOG_LEVEL` a 1 cuando el nivel actual es 0.

**Why:** se nos fue medio dia buscando el bug en red/firewall/DHCP y eran las macros fuera; cualquier build PS2 que quiera log necesita `MC_LOG_LEVEL>=1`.

**How to apply:** antes de pedir a agy que depure red PS2, comprobar `MC_LOG_LEVEL` efectivo del preset. Si hay que forzarlo, pasar `-DMC_LOG_LEVEL=1` al CMake. Si se añade otro preset PS2 copiar la auto-subida del `cmake/ps2.cmake`.
