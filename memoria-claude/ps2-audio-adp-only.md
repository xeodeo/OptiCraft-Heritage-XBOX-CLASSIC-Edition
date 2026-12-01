---
name: ps2-audio-adp-only
description: En PS2 el SoundManager solo acepta ADPCM .adp (SFX) y .adp/.wav/.pcm (música y streaming). Los .ogg NO sirven y se descartan silenciosamente.
metadata:
  node_type: memory
  type: project
  originSessionId: 81bbb240-6c98-4d44-86cb-40a6cd5a7d32
  modified: 2026-12-01T16:33:36.266Z
---

En consola real PS2 el audio **no** reproduce `.ogg` aunque `audsrv.irx` cargue bien. `SoundManager_PS2::addSound()` solo acepta `.adp` (ADPCM Sony), y `addMusic()`/`addStreaming()`/`playMusicFileNow()` aceptan `.adp`/`.wav`/`.pcm`. El escaneo de `data/resources/` deja `sfx=0 music=0 streaming=0` si solo hay `.ogg`, y `playMusicFileNow()` responde `No playable calm music found for this platform`.

**Why:** El PS2 no tiene decodificador Vorbis en runtime. Las consolas usan el ADPCM del SPU2. Convertir con `psdevwindows/ps2sdk/bin/adpenc.exe` (via stb_vorbis) a 22050 Hz mono (SFX) o estéreo (música/streaming). Excluir `newsound/ambient/cave` y `sound/loops` (no sirven en PS2).

**How to apply:** Cualquier build PS2 que vaya al USB o al ISO necesita los `.adp` en `data/resources/` + `resources.manifest`. Nunca los `.ogg` solos. El preconvertido de 330 ficheros está en `wt-152-ps2/bin/ps2/usb/MCBETA/data/resources/` (58 MB, 01-12-2026). Mantener en el USB, no solo el ELF.

Descubierto 01-12-2026 por agy durante el encargo 148 (commit `15491ce4`); confirmado en consola real con el log `[PS2] audio stream started: music/calm3.adp`.
