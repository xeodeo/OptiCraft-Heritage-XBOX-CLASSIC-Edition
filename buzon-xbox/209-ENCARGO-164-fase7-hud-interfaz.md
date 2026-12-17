# 209 — 1.6.4 fase 7: HUD e interfaz (subagente de Claude)

Árbol: `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-164` (rama port164, HEAD 37a13481 o posterior).
Plan general: `buzon-xbox/196-PLAN-1.6.4.md` (punto 7). Java de referencia: `mcp-diff/src164` (y `mcp-diff/cambiadas164`
para ver qué cambió frente a 1.5.2). LCE TU19 en `lce-tu19\` para la interfaz Legacy.

## Ya hecho (no rehacer)
- Barra de salto del caballo y corazones de la montura (204 parte B, `GuiIngame`).
- Corazones amarillos de absorción: los hace **agy en el encargo 205** en otro árbol (wt-agy-164). NO toques la parte
  de corazones de absorción de GuiIngame ni pociones/zombis/arañas/bruja: chocaríais al mezclar.

## Qué hacer
1. **GuiIngame**: comparar `src164/.../GuiIngame.java` con el nuestro y portar lo que falte del HUD 1.6.4 (salvo absorción).
   Hacer lista en el informe de cada diferencia: hecha / no aplica / se deja (y por qué).
2. **Selector de idioma 1.6.4** (GuiLanguage nuevo, lista con desplazamiento) en las DOS interfaces (Java y Legacy,
   ver memoria `dos-interfaces-java-legacy`: `legacyUI`). Que lea los 57 idiomas del pak 1.6.4.
3. **Opciones** que cambian en 1.6.4 (GameSettings/GuiOptions/GuiVideoSettings...) y tengan sentido en consola.
   Lo que no aplique en Xbox (p. ej. pantalla completa) se anota y se deja.
4. **Creativo**: comprobar que TODOS los bloques/ítems nuevos de 1.6.4 están en su pestaña como en Java 1.6.4
   (paja, bloque de carbón, arcilla endurecida y teñida, alfombras, armaduras de caballo, correa, etiqueta, huevos
   de caballo/burro/mula...). El creativo no se rediseña, solo se añaden ítems.
5. **Espacio duro (U+00A0)**: en es_ES `commands.time.set` sale "Tiempoajustadoa": el FontRenderer dibuja U+00A0
   con ancho 0. Hacer que se dibuje como un espacio normal. Anotar en `buzon-xbox/PLATAFORMAS-QUE-HACER.md` si
   también pasa en 1.5.2/1.2.5/PS2 (mirar el código de cada una; no tocar esos árboles).

## Reglas
- Comentarios WHY en el código (origen Java 1.6.4/LCE, por qué el guard). Traducciones en TODOS los idiomas.
- `git add <fichero>` uno a uno, nunca -a. Nunca commitear `xbox-spike/netlog.txt`.
- Compilar normal + exp con el candado `buzon-xbox/BUILD.lock` (crear antes, borrar después; si existe, esperar):
  `powershell -File C:\Users\xeodeo\AppData\Local\Temp\claude\s\931063037882\scratchpad\bx164.ps1`.
- xemu: solo tu propia instancia y con el candado. Nunca cerrar el emulador del usuario. Nunca /fp:fast.
- No tocar servidores del usuario (25569-25571). No push, no FTP: eso lo hago yo.
- Medir en xemu: KB libres, fps (referencia ~60), sin `nan`/`[X87]`/`[E]` en el log.

## Entrega
Informe `buzon-xbox/209-INFORME.md` en español: commits, lista de diferencias de GuiIngame, qué probaste y fotos si
las haces (PrintWindow de tu xemu, no la pantalla entera).
