# 167 — Encargo agy: bajón de FPS al abrir el inventario creativo (PS2 y Xbox)

## Qué pasa (dicho por el usuario 06-12)
Al abrir el inventario de creativo bajan mucho los FPS (PS2 real; mirar también Xbox). Queremos que el creativo
vaya fluido. **La pantalla del creativo NO se cambia** (regla del usuario: el creativo no se toca): mismo aspecto,
mismas pestañas, mismos objetos, mismo orden. Solo rendimiento.

## Tu árbol (solo tuyo)
- `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-agy-creativo`, rama **agy-creativo-fps**. No cambies de
  rama. Nadie más toca este árbol. Otro agente (Claude) trabaja en `wt-152-ps2`: NO lo toques.
- Ficheros probables: `src/net/minecraft/src/GuiContainerCreative.{h,cpp}`, `ContainerCreative.*`,
  `CreativeTabs.*`, `SlotCreativeInventory.*`, el render de objetos en GUI (`RenderItem`, `GuiContainer`), y la
  versión Legacy si el creativo se dibuja también por `src/net/minecraft/src/legacy/`.

## PASO 1 — SOLO LEER Y MEDIR (no cambies código todavía)
1. Lee el código del creativo y explica en `buzon-xbox/167-INFORME.md` qué hace por frame: cuántos objetos dibuja,
   si rehace la lista de objetos (filtrado/búsqueda/`displayAllReleventItems`) en cada frame, si recalcula pestañas,
   si dibuja objetos 3D (bloques) uno a uno con cambios de estado/textura, si hay tooltips o texto por slot, etc.
   Con fichero:línea de cada cosa cara.
2. Mide si puedes: en PCSX2 (`C:\RetroXeo\emulators\pcsx2\pcsx2-qt.exe -fastboot -elf <ELF>`, carpeta del ELF con
   `data\` al lado como en `wt-152-ps2\bin\ps2\usb\MCBETA`) el ms por frame con el creativo cerrado y abierto
   (si hay contador de FPS / log de frame, úsalo; el log del juego sale por `MC_LOG`).
3. Propón 1-3 arreglos con su ganancia esperada y su riesgo, sin cambiar el aspecto.
4. **PARA y pregunta** (ver abajo) antes de tocar código, con el resumen del informe.

## PASO 2 — cuando Claude te conteste
Implementa lo aprobado, `git add <fichero>` uno a uno (nunca `-a`), commit en tu rama con mensaje en inglés y
comentario WHY en el código. Compila `ps2-release` y `xbox-release`. Mide otra vez y apúntalo en el informe.

## Reglas / trampas
- Candado `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\buzon-xbox\BUILD.lock`: créalo antes de compilar o
  de abrir PCSX2/xemu, bórralo al acabar; si existe, espera.
- Compilar (PowerShell, dentro de tu árbol):
  `& "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" --preset ps2-release`
  y luego `--build --preset ps2-release` (igual con `xbox-release`). La primera vez tarda.
- Guardas de plataforma con valor: `#if PLATFORM_PS2` / `#if PLATFORM_XBOX` (nunca `#ifdef`).
- Paridad: lo que arregles en PS2 mira si aplica a Xbox.
- Nunca /fp:fast. No push, no reset, no rebase. No toques `xbox-spike/netlog.txt`.
- Sin logs ruidosos nuevos en el código final.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece por la marca (las palabras PREGUNTA y AGY unidas por un guion, y luego dos puntos),
con tu pregunta, y espera en el prompt sin hacer nada más. Al final del PASO 1 pregunta SIEMPRE así.

## Señal de fin
Al acabar el PASO 2: escribe `CREATIVO FPS LISTO <commit>`.
