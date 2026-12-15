# 174 — ENCARGO agy: escudo 1.16.5 + dibujar la mano secundaria (07-12-2026)

## Tu árbol
- Worktree: `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-agy-escudo`, rama `agy-escudo` (sale de a9099e0a).
- NO toques otros worktrees (wt-xbox-igualada es de Claude).
- Commits con `git add <fichero>` uno a uno, NUNCA `-a`. No push, no reset, no rebase.

## Contexto (léelo antes)
- Proyecto: Minecraft Java 1.5.2 porteado a C++ en la Xbox clásica (64 MB, Pentium III, sin SSE2). Las cosas 1.16.5
  van detrás de NewFeatures (`NewFeatures::enabledForWorld(world)`), código en `src/net/minecraft/src/NewFeature1165Items.cpp`
  (mira cómo está hecha la ballesta, `ItemCrossbow.cpp`, como ejemplo de objeto 1.16.5 portado).
- Claude acaba de hacer la mano secundaria (commit a9099e0a, léelo entero con `git show a9099e0a`):
  - `InventoryPlayer::offhandInventory` (índice 40, NBT Slot 150), `swapOffhand()`, cruceta izquierda cambia.
  - `Minecraft::clickMouse(1)`: si la principal no hace nada, prueba la secundaria (cambio temporal al hueco
    seleccionado) y `EntityPlayer::itemInUseOffhand` sigue el uso (comer, arco) en la secundaria.
  - HUD: hueco a la izquierda de la barra. Solo mundos locales NewFeatures (el servidor 1.5.2 no tiene hueco 40).
- Referencia Mojang 1.16.5: el código descompilado está en `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\mcp-diff\`
  (busca ShieldItem, ShieldModel, ItemInHandRenderer / FirstPersonRenderer, PlayerRenderer, HumanoidModel,
  LivingEntity.isDamageSourceBlocked / blockUsingShield, Player.disableShield). Si no está, pregunta.
  Texturas 1.16.5: jar 1.16.5 (en mcp-diff) `textures/entity/shield_base_nopattern.png`.

## Qué hay que hacer
1. **Dibujar la mano secundaria** (lo que falta de a9099e0a):
   - Primera persona: el objeto de `offhandInventory` en el brazo izquierdo (ItemRenderer, espejo del derecho como 1.16.5).
   - Tercera persona y vista del inventario: ModelBiped brazo izquierdo con el objeto (RenderPlayer).
   - Si la secundaria está vacía NO se dibuja nada nuevo (coste cero).
2. **Escudo (ShieldItem 1.16.5)**:
   - Objeto nuevo en NewFeature1165Items (id libre como el resto), durabilidad 336, receta
     `W#W / WWW / .W.` (W = tablones cualquiera, # = lingote de hierro), reparable con tablones en el yunque,
     pestaña Combate del creativo, nombre "Shield"/"Escudo".
   - Uso: acción BLOCK, duración 72000; bloquea tras 5 ticks de uso; para el daño que viene de delante
     (ángulo como `LivingEntity.isDamageSourceBlocked`), gasta durabilidad, flechas rebotan;
     un hacha que golpea al jugador que bloquea lo deja sin escudo 100 ticks (cooldown, como `Player.disableShield`).
   - Con el escudo en la secundaria y espada en la principal: el gatillo de usar (LT) usa el ESCUDO
     (en 1.16.5 la espada no bloquea). Hoy la espada 1.5.2 bloquea con su useItem y la secundaria nunca se prueba:
     arréglalo en `Minecraft::clickMouse` sin romper la espada sola.
   - Moverse lento mientras bloquea (como comer). Sonidos item.shield.block / break si existen en el pak; si no, avísalo.
   - Modelo 3D del escudo en la mano (ShieldModel, 1.16.5) en 1.ª y 3.ª persona, levantado al bloquear.
3. Mobs que pegan con hacha (vindicator no existe; piglin bruto sí) cuentan para desactivar el escudo.

## Trampas conocidas
- Xbox: sin SSE2, nunca `/fp:fast`. Guardas `#if PLATFORM_XBOX` con valor (0/1), no `#ifdef`.
- `World::getBlockId` puede CARGAR chunks: no lo uses en código de render.
- Comentarios en inglés que expliquen el PORQUÉ, citando la clase 1.16.5 de origen ("from Mojang 1.16.5 ShieldItem").
- No metas texturas sueltas fuera del flujo del pak: mira `buzon-xbox\139-FLUJO-ASSETS-PAK-Y-LOGOS.md`
  y cómo se cargan las de NewFeatures (`newfeatures.pak`, `/newfeatures_items.png`).

## Compilar
- Candado: antes de compilar comprueba `buzon-xbox\BUILD.lock`; si existe, espera. Créalo con "agy escudo build" y bórralo al acabar.
- PowerShell:
  ```
  $env:XBOX_XDK_ROOT="C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\xdk\5849\sdk\XDK\xbox"
  & "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" --preset xbox-release-exp -DXBOX_DATA_DIR="C:/Users/xeodeo/Desktop/Minecraft en xboox clasico/wt-152-codex/build/xbox-release/port152-data"
  & "...cmake.exe" --build --preset xbox-release-exp
  ```
  (mira `wt-xbox-igualada\build\xbox-release-exp\CMakeCache.txt` para copiar las mismas -D, incluida MC_LOG_LEVEL/NETLOG).
- Compila también `xbox-release` (normal). Las dos tienen que dar 0 errores.

## Aceptación
- Compila normal y exp sin errores ni avisos nuevos de "SSE2 left in".
- Escudo: se craftea, se pone en la secundaria (cruceta izquierda), LT bloquea con espada en la principal,
  un zombi/esqueleto de frente no hace daño, el hacha lo desactiva 5 s.
- La mano secundaria se ve en 1.ª y 3.ª persona.
- Sin bajada de fps con la secundaria vacía.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece por la palabra PREGUNTA, un guion, la palabra AGY y dos puntos, con la duda, y espera
en el prompt. No inventes cifras ni causas.

## Al acabar
Informe en `buzon-xbox\174-INFORME-agy.md` (qué ficheros, qué falta, qué no pudiste probar) y escribe en la
terminal: ESCUDO LISTO <commit>
