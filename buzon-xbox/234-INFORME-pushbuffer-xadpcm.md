# 234 - Informe: push buffer y sonidos XADPCM (Xbox)

Agente: claude-opus-5-5. Fecha: 25-12-2026. TERMINADO.

## Resumen
- **#2 Push buffer: no mejora nada en xemu.** Se deja el valor por defecto del XDK (512 KB, kickoff 32 KB).
  Queda el código listo (constante a 0 = no llamar) y una línea en el log con lo que gasta el device.
- **#3 XADPCM: descartado por el jefe de equipo** (el usuario eligió calidad: el pak ya lleva los efectos en
  PCM sin pérdida, "MCPC", desde el 10-12). No se ha commiteado nada de XADPCM ni se ha tocado ningún pak.

## #2 Push buffer: medidas (xemu, 1.6.4, build normal con autopilot)
Escena fija (`D:\bench.txt`, `src/client/XboxBench.cpp`): mundo Limited creativo semilla 20261225,
64 animales alrededor (fase "solo", 60 s) y luego jugador 2 (fase "split", pantalla partida, 60 s).
Media de los informes `xbox.perf` de cada fase (cada 5 s, quitando los 2 primeros). Pak de sonido: el del lanzador.

| Push / kickoff | Memoria del device | fps solo | fps split | frame split |
|---|---|---|---|---|
| defecto 512/32 (1ª) | 4072 KB | 50,3 | 57,4 | 17,4 ms |
| defecto 512/32 (2ª) | 4072 KB | 52,1 | 61,5 | 16,3 ms |
| 1 MB / 32 KB | 4584 KB (+512) | 52,0 | 58,1 | 17,2 ms |
| 1 MB / 16 KB | 4584 KB (+512) | 50,7 | 60,6 | 16,5 ms |
| 2 MB / 32 KB | 5608 KB (+1536) | 52,2 | 57,7 | 17,3 ms |
| 2 MB / 16 KB | 5608 KB (+1536) | 52,7 | 59,8 | 16,8 ms |

- Las dos ejecuciones con el valor por defecto ya se separan 2-4 fps entre sí: todas las demás caen dentro de ese ruido.
- `present` = 0,0 ms en todas: la CPU nunca espera a la GPU ni a que haya sitio en el push buffer. El frame lo
  marca la CPU (~20 ms de render en CPU), así que un push buffer más grande no tiene nada que quitar.
- Logs: `buzon-xbox/scripts-claude/compilar/netlog-234-*.txt`; tabla con `bench234_resumen.py`.

### "¿No afectará a nada más?" (pregunta del usuario)
- **Memoria**: sí cuesta. El push buffer sale de la memoria contigua al crear el device: 1 MB = 512 KB menos
  para chunks, 2 MB = 1,5 MB menos. En una consola de 64 MB, y con el Nether ya rozando el límite, no compensa
  sin ganar fps. Por eso no se cambia.
- **Riesgo**: con el valor por defecto no hay ninguno (el juego hace exactamente lo de antes). Si algún día se
  sube, el XDK pide que el tamaño sea múltiplo del kickoff y al menos 4 kickoffs (1 MB/32 KB lo cumple); el
  único riesgo real es la memoria.
- **Aviso**: xemu no es la NV2A real. Solo valdría la pena probar en la consola si un log de la Xbox real
  en pantalla partida enseña `present` alto (varios ms) de forma sostenida.

## #3 Comprobación MCPC (lo que pidió el jefe tras descartar XADPCM)
Leído del propio `assets.pak` del lanzador:
- **1.6.4** (16-12): 989 efectos en MCPC; **59 siguen en Ogg** (58 en `resources/sound3`, 1 en `newsound`:
  sonidos añadidos después de hacer el pak). Esos aún se decodifican con stb_vorbis la primera vez. Se arregla
  al regenerar el pak de 1.6.4 con `tools/pcm_sfx/make_pcm_pak.py` (NO hecho, como se pidió).
- **1.5.2**: todo MCPC salvo 2 (1 en sound3, 1 en newsound).
- **1.2.5**: todo Ogg, sin MCPC (a propósito).
- Dato del bench (pak MCPC 1.6.4): cargar un efecto MCPC cuesta ~3,4-3,8 ms de media en xemu; con 55 sonidos
  distintos seguidos la caché de 3,5 MB rota (llena con ~40 efectos).
- El trabajo XADPCM (codificador, script de pak, cargador) quedó guardado fuera del repo, solo por si acaso:
  `C:\Users\xeodeo\AppData\Local\Temp\claude\s\788894935159\scratchpad\xadpcm-descartado\` (pak de 1.6.4 de
  155 MB a 99 MB, SNR media 34 dB, efectos ruidosos en PCM). No es para usar sin que lo pida el usuario.

## Commits (rama port164, wt-164; hechos en wt-164-pbxa y traídos con fast-forward)
- `f71a67d1` Xbox netlog: opción XBOX_NETLOG_PORT (igual que port1710 8427b830).
- `d07f7d1d` Xbox: tamaño del push buffer como constante, se queda en el valor del XDK; log de memoria del device.
- `6f5cbcf7` Builds de prueba: bench de render sin manos (`D:\bench.txt`), solo XBOX_AUTOPILOT.

**1.5.2 (xbox-igualada-0612) y 1.2.5 (opti30-erluza): no se porta nada**, porque el cambio no cambia el
comportamiento (el push buffer se queda igual). Si se quiere la línea de log o el bench allí, los parches salen
con `git -C wt-164 format-patch -3 6f5cbcf7`.

## Qué probar en la consola
Nada obligatorio: la build se comporta igual que antes. Opcional: en el log UDP de la Xbox real sale ahora
`push buffer 0KB kickoff 0KB ... device took NNNNKB` al arrancar; si en pantalla partida `xbox.perf` enseña
`present` de varios ms, avisar y se prueba 1 MB en consola.

## Notas
- Worktree `wt-164-pbxa` (rama `port164-pbxa`, = port164) se puede borrar: `git worktree remove ../wt-164-pbxa`.
- En el disco duro de xemu quedaron 6 mundos `bench234*` (partidas de prueba, se pueden borrar).
- Scripts: `buzon-xbox/scripts-claude/compilar/bench234.ps1|.sh` (compilar con candado), `bench234.py`
  (una ejecución en xemu, log a UDP 9997 porque el 9998 lo usan los agentes 1.7.10), `bench234_resumen.py`.
