# 186 — Novedades de erluza (revisado 14-12)

Remote `erluza` (bolha.dev/erluza/OptiCraftHeritage), main = 5692302d (10-12). Base 1.2.5.

## Lo grande: capa multi-versión de red (commit 8087fd86, 04-12)
`src/net/minecraft/src/protocol/` (~500 KB) + `ProtocolTranslator189` + `ProtocolVersion.h`:
- Nativo 1.2.5 (29).
- PreNettyLegacyAdapter: Beta 1.7.3 – 1.6.4.
- PreFlatteningAdapter (+Mappings, PalettedSection): Netty 1.7.2 – 1.12.2.
- ModernJavaAdapter: 1.13 – 26.3 (JavaNettyPipeline, SnappyCodec, NbtWire, WireCodec).
- BedrockAdapter + RakNetClient + BedrockCrypto: Bedrock (UDP, auth offline).
- DnsSrv (registros SRV), ProtocolRegistry/Factory (autodetectar versión), scripts protocol_probe/relay.
Nosotros: solo ProtocolTranslator340 (1.12.2) en la 1.5.2.
Pendiente: encargo a agy (tras el 185) para medir si funciona de verdad contra servers reales y portarlo a
1.2.5 Xbox (misma base) y luego a 1.5.2 (cliente 61 en vez de 29), cuidando RAM 64 MB y PS2.

## Otros
- 3bedb03b PS2: leer mundos 1.2.5 desde USB real (mass:/), solo lectura.
- 2897f18c PS2: perfil de ajuste (Tuning) en tiempo real + presets + menú solo PS2.
- 5692302d build_assets_gui.py (constructor de packs).
- 12-05: aceleradores OpenCL/CUDA (solo PC), F3 nuevo, licencia MIT OptiProjects & Erluza.

## Para la versión Windows (usuario 14-12)
Si algún día hacemos la de Windows, SÍ hacen falta: servidor dedicado, Abrir a LAN y cifrado (CryptManager /
login online). En consola no.
