# 165 — Lo nuevo de erluza (04-12 → 05-12) y qué se trajo — para revisar (06-12)

erluza/main: 7b484725 → 713f5876 (8 commits, 221 ficheros). Rama nuestra: **`port152-erluza-0612`** (en
`wt-152-ps2`, sale de port152-ps2 e1231f63+026c38ec, o sea lleva también lo del multijugador PS2 de ayer).

## TRAÍDO
1. **Modo Rendimiento + Desbloquear FPS (PS2)** — `9a928986`. Opciones > Vídeo (Legacy, página 2) y Rendimiento
   (menú Java). Modo Rendimiento = distancia fija 32 bloques; con él activo, «Desbloquear FPS» quita el tope de 30.
   Cambio nuestro: al apagarlo vuelve a la distancia por defecto (erluza la ponía al máximo, 6 chunks). Compila PS2.
   PROBAR: activar los dos y ver FPS en mundo; apagar y ver que vuelve a 30 FPS y distancia normal.
## NO TRAÍDO (decidir si interesa)
- **Nether 1.16**: se trajo (4833b4aa, 4d6b5db7) y se QUITÓ con revert (d6aed1de, c70ea891) por orden del usuario: es
  un invento de erluza, no el 1.16 real (biomas en celdas fijas de 192 bloques al 20 %, terreno 1.5.2 pintado por
  encima, bastión = sala pequeña, lava/glowstone 4/6 en vez de 8/10). Rama = 9a928986 exacto; Nether como siempre.
- **Creativo 26.3** (nueva pantalla de creativo): regla tuya, el creativo no se toca.
- **F3 nuevo** (713f5876): cajas con nombre de CPU/GPU, pensado para PC. Poco valor en consola.
- **Skins con género** (opciones de skin femenina, física de pecho, sonido de daño femenino): no traído; dime si lo
  quieres.
- **Protocolos multiversión** (adaptadores Java modernos 1.13-1.21, Bedrock/RakNet, DNS SRV): lo nuestro usa el
  traductor 1.12.2 propio; muy grande y para 1.2.5. No traído.
- **Herramienta de rendimiento PS2** (PS2_PERF_HARNESS: arranca el tutorial y mide solo): de laboratorio; se puede
  traer si quieres medir FPS automático.
- PC (CUDA/OpenCL/multi-GPU), Dreamcast, Wii, 3DS, licencia MIT: no aplican.
- Arreglo de cifrado (CryptoStreamBuf 0xFF): ya lo teníamos.
