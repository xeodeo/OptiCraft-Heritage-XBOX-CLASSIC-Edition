# 237 — Traspaso 25-12 noche (todo parado por el usuario a las 20:12)

## Estado de cada cosa
- **1.7.10 COMPLETA juntada:** `wt-1710`, rama `port1710`, merge 87f9a7d9 (port1710-juego dentro), push hecho.
  - Generación terminada e igual al jar (17 zonas, 0 desfases): informe 227 + "TRASPASO 25-12 noche".
  - Juego completo (pesca, Super Secret Settings, logros 1.7.10, comandos, chat JSON, maceta, harina de hueso, IA mobs, OptiFine CTM cristal, F3, estadísticas): informe 232 + traspaso. IA de mobs SIN ver en juego.
  - Datos: `wt-1710/build/port1710-data` ya con los iconos nuevos (add_game_assets_1710.py hecho). Pak con sonidos PCM: `wt-1710/build/port1710-assets-pcm.pak` (159 827 776 B, hecho 20:09).
  - **Compilación del merge PARADA a medias (20:12)**: falta `bx1710.ps1` (exp+normal), copiar los 4 XBE + el pak a `ClassicXboxLoader\...\OptiCraft\1.7.10\` y version.txt (ver script en scratchpad full1710.sh o este paso a paso). La carpeta del lanzador 1.7.10 tiene hoy la PREVIEW de las 16:01.
  - Subir con `scripts-claude/compilar/subir1710.sh` (carpeta entera la 1.ª vez). La Xbox estuvo apagada toda la tarde.
- **1.6.4 / 1.5.2 CTM al primer mundo:** d807b906 / ab82096f, compilado, en el lanzador, push. **Falta subir** (`subir164.sh xbe`, `subir152.sh`). Tarjeta ctm-primer-mundo.
- **Push buffer:** descartado, port164 f71a67d1/d07f7d1d/6f5cbcf7 (informe 234). Sin probar en consola nada.
- **Revisión exp/normal:** sin fallos (informe 236).
- **Nether/autoguardado/HUD:** rama `port164-opt` = e6a16c65 (HUD 1f44a76d + autosave e6a16c65, verificados en xemu, SIN integrar en port164). Hilo del Nether en `port164-opt-nether-wip` (b65fffd6, 96a4e7aa). Informe 235.

## PRIORIDAD mañana
1. **Posible fallo real de la exp:** bloques del mundo normal dentro del Nether (capturas del usuario 17:00/17:16) con el hilo nuevo APAGADO → planificador async del mundo normal con ~10 chunks en vuelo al cambiar de dimensión. Reproducir con port164 sin tocar + portal real; arreglar etiquetando resultados con el mundo. Mirar 1.5.2/1.2.5. (235 traspaso, 223)
2. Terminar compilación 1.7.10 completa y subir todo a la Xbox (1.7.10, CTM 1.6.4/1.5.2).
3. Portar a 1.6.4/1.5.2/1.2.5 (223): caña sobre arena (BlockReed), giro de ganchos/BlockDirectional en StructureComponent, gancho que se empareja en onBlockAdded; orden de evaluación nextInt (cofre bonus, Nether, murciélago).
4. Pak 1.6.4 regenerar (oak.png del barco + 59 sonidos sin PCM).
5. Integrar HUD + autoguardado de port164-opt en port164 tras probar; decidir el hilo del Nether (decoración de bordes cambia 41 %).

## Agentes
Todos cerrados. Ninguno con BUILD.lock ni xemu. Servidores 1.20.1 :25569 y 1.2.5 :25565 siguen abiertos (no tocar sin preguntar).

## erluza (revisado 25-12 20:20): 17 commits nuevos en erluza/main (5692302d..5653d1a1, 10-12 a 25-12), 246 ficheros
- 10-12 PS2: F3 extendido estilo PC (combo oculto F3+1 / SELECT+TRIÁNGULO para modo), Target FPS exacto en PAL (acumulador, parada 35), pantalla Tuning ordenada.
- 21-12: quita el New Main Menu y vuelve el menú Legacy clásico; New Features APAGADO por defecto; logo PS2 Edition y panorama SD-OptiCraft (opción Original Logo); avisos de faltan assets / memory card estilo Legacy; muñeco (paper doll) Legacy en PS2; HUD estilo Wii, gamma como Wii (pow 1/1.7); PS2 creativo: Triángulo inventario, Cuadrado menú creativo; arreglos de VRAM.
- 22-12: iconos de modo en la lista de mundos, orden por última partida, importar mundos; arreglos de respawn/cama y transición de portal; equipar armadura con clic derecho; repetición al mantener en el crafteo PS2.
- 25-12: modo de salida de vídeo configurable; quita el 2.º jugador en PS2; paper doll apagado por defecto; guardado en memory card/Anvil más robusto; traductores de protocolo y política de servidor por defecto; colisión al agacharse en bordes; tests.
- Interesante traer (memoria aporte-erluza-152: traer lo suyo antes de mandar lo nuestro): respawn/cama + portal, armadura con clic derecho, colisión al agacharse, guardado Anvil, lista de mundos. Revisar choques con lo nuestro (menú, New Features, crafteo PS2).
