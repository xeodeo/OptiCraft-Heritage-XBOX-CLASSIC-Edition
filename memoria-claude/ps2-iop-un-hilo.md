---
name: ps2-iop-un-hilo
description: "PS2 real se colgaba con dos hilos hablando con el IOP a la vez; Ps2IopLock serializa fio/audsrv (commit bb674b5f, probado en consola 02-12)"
metadata:
  node_type: memory
  type: project
  originSessionId: 1d3ec115-2213-498b-a727-6600f49f755b
  modified: 2026-12-02T15:21:46.300Z
---

En la PS2 real (no en PCSX2) el juego se congelaba o daba "TLB load BadVAddr 0x10" en el fin de SIF RPC
(`_fio_cd`) cuando el hilo de música (fio + audsrv) y el principal (escaneo de recursos) usaban el IOP a la vez.
Arreglo: `src/ps2/system/Ps2IopLock.cpp` + `-Wl,--wrap=fio*/audsrv*` en cmake/ps2.cmake (port152-ps2 bb674b5f).
También: drivers USB/exFAT dentro del ELF (`Ps2UsbDrivers.cpp`) para arrancar como app de OPL.

**Why:** costó un día; `_gp`, prioridad, formato .adp y netlog resultaron NO ser la causa.
**How to apply:** cualquier hilo nuevo en PS2 que haga I/O o llame a otra librería RPC (mc, pad, netman...)
debe pasar por el mismo candado; si un bug solo sale en consola real, sospechar concurrencia en el IOP.
Probar en la PS2 sin cambiar USB: OPL APPS en E: o ps2link ([[ps2link-red-pc]]). Detalle en buzón 151.
