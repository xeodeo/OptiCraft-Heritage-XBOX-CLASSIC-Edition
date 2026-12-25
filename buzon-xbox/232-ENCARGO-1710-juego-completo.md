# 232 — 1.7.10 completa: todo lo que no es generación (25-12-2026)

Pedido del usuario: "debe quedar 1.7.10 completo, añade todo, que no falte nada, y lo de Super Secret Settings sí lo
quiero". La generación la hace otro agente (gen-1710-b) en `wt-1710` (rama `port1710`, informe 227). Tú haces el
resto en tu propio worktree:

```
git -C "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-1710" worktree add "../wt-1710-juego" -b port1710-juego port1710
```
NO toques `wt-1710` ni ficheros de generación (GenLayer*, Terrain1710*, Decorate1710*, WorldGen*, BiomeGen*,
ChunkProviderGenerate, MapGen*). Si necesitas algo de ahí, apúntalo y avísame. Mergea `port1710` en tu rama de vez en
cuando (git merge, sin rebase) para no divergir; al final lo junto yo.

Antes lee: skill `C:\Users\xeodeo\.claude\skills\opticraft\SKILL.md`, `buzon-xbox/196-PLAN-1.6.4.md` (reglas: lo de
Java se saca de NewFeatures, traducciones a todos los idiomas, dos interfaces Java y Legacy, el creativo no se toca
salvo pestañas/objetos nuevos), `buzon-xbox/227-INFORME-generacion-1710.md` (PROGRESO/HANDOFF: dónde están el jar,
el data dir `build/port1710-data` y el pak `build/port1710-assets.pak`).

Fuente de verdad: Java 1.7.10 descompilado en `mcp-diff/src1710` (comparar con `mcp-diff/src164` y nuestro C++).
Texturas, sonidos y lang: del jar 1.7.10 (`mcp-diff/v1710`), nunca de NewFeatures; el pak 1.7.10 se regenera entero.

## Qué hay que meter (haz primero un inventario clase por clase 1.6.4 → 1.7.10, fuera generación, y apúntalo)
1. **Pesca 1.7**: tesoros y basura (tabla de `EntityFishHook`), peces nuevos (salmón, pez payaso, pez globo con
   veneno/náusea/hambre) crudos y cocinados, encantamientos Suerte marina y Atracción, estela de burbujas.
2. **Super Secret Settings** (botón en Opciones; shaders de post-proceso de `assets/minecraft/shaders/post/*.json`):
   en la Xbox no hay GLSL: reimplementarlos con lo que da la NV2A en D3D8 (render a textura + pixel shaders ps.1.x /
   combinadores, o CPU solo si es barato). Haz los que se puedan a 60 fps (invertir, desaturar, pixelado, notch,
   blobs, bits, deconverge, wobble, green, ntsc, etc.) y explica los que no. Que apagado no cueste nada. Mide fps.
3. **Comandos 1.7**: `/setblock`, `/summon` con NBT, `/tellraw`, `/testfor`, `/testforblock`, `/achievement`,
   `/setworldspawn`, y lo que cambie en los existentes (`/give` con NBT, `/scoreboard`…). Bloque de comandos y
   **vagoneta con bloque de comandos**.
4. **Chat con formato JSON** (ChatComponent: colores, clickEvent, hoverEvent) en pantalla y desde servidor.
5. **Mobs**: gallina jinete y cualquier otro cambio de IA/aparición 1.7.
6. **Bloques/objetos que falten** de 1.7.10 que no hizo gen-1710-b: maceta con flores nuevas, harina de hueso en
   plantas dobles, sonidos 1.7.10 (Block.SoundType), logros nuevos/cambiados, estadísticas, cambios de recetas,
   tooltips, nombres. Pregunta a gen-1710-b (SendMessage) antes de tocar bloques que él ya hizo.
7. **Lista de servidores**: icono del servidor y lista de jugadores al pasar por encima (si el ping 1.7 lo da: mira
   cómo hacemos hoy el ping/traductores 1.7; los traductores a servidores 1.7 ya existen en el port).
8. Todo lo demás que salga en el inventario (opciones nuevas, F3, pantallas). Fuera: Twitch, Realms, Amplificado.

## Reglas
- Xbox: x87, nada de SSE2 nuevo, 64 MB (mide memoria libre), fps de referencia 60. Comentarios WHY con fichero:línea
  de Java 1.7.10. Traducciones en todos los idiomas (del lang del jar). Interfaz Java y Legacy.
- `buzon-xbox/BUILD.lock` al compilar o usar xemu (hay otros agentes: espera). Nunca cierres un xemu que no sea tuyo.
  Builds de prueba en xemu con `-DXBOX_NETLOG_PORT=9998` (no mezclar con la consola real en 9999).
- Script de compilar: `buzon-xbox/scripts-claude/compilar/bx1710.ps1` (míralo; apúntalo a tu worktree con una copia
  propia si hace falta).
- Commits pequeños, `git add` por fichero, mensaje en inglés, `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`
  (tu modelo real). Sin push, sin subir nada a la Xbox ni al lanzador.

## Entrega
Progreso vivo en `buzon-xbox/232-INFORME-1710-juego.md` (inventario + hecho/pendiente), para que sobreviva si se corta
la sesión. Avísame (SendMessage al líder) tras el inventario, tras Super Secret Settings y al acabar.
