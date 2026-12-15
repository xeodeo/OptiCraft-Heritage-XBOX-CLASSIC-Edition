# 161 — Informe: menú principal «101» de erluza como opción (04-12)

Rama `port152-ps2` (wt-152-ps2), commit **d9c8b04a** (encima de 16bc522e de flechas, sin tocarlo). Sin push.

## Ficheros
Nuevos (src/net/minecraft/src): `MainMenuStyle.{h,cpp}`, `NewMainMenuLayout.{h,cpp}` (tal cual de erluza),
`NewMainMenu.{h,cpp}`, `GuiWelcome101.{h,cpp}` (adaptados).
Cambiados: `GuiMainMenu.{h,cpp}`, `GameSettings.{h,cpp}`, `GameSettingsPersistence.cpp`, `StringTranslate.cpp`,
`legacy/LegacyHeritageOptions.{h,cpp}`, `legacy/LegacyVideoOptions.cpp`.
PNG (no van en git, data/ ignorado): `data/assets/gui/newmainmenu/` y `bin/ps2/usb/MCBETA/data/assets/gui/newmainmenu/`:
icons, tabbar, tab_selected, player_card(_focus), play_panel, button_play, button_exit, welcome_panel.

## Qué se adaptó
- Opción `newMainMenu` (options.txt, **por defecto false = Legacy**) + `welcome101Seen`.
- Fila «Menú principal: Legacy / Nuevo (101)» justo después de «Fondo del menú»: en Herencia si caben las dos filas;
  si no (480 líneas, PS2), en Opciones de vídeo (paginada).
- GuiMainMenu: solo si la opción está activa usa NewMainMenu (prioridad Nuevo > Legacy > Clásico). Con la opción en
  Legacy el código hace exactamente lo de antes (el único cambio en ese camino es una condición `|| newTitle` que es false).
- Fondo: el mismo panorama Legacy (respeta Fondo del menú, Wii U, Aleatorio); si falta, el cubemap.
- Logo: `legacyDrawTitleTexture` (title-ps2.png en PS2, el de Xbox en Xbox), el splash sigue al logo dibujado.
- Personaje 3D y cara: de `SkinManager::getActiveSkinTexture()` con ModelBiped 64x32 / ModelPlayer 64x64 (slim),
  igual que GuiSkinSelector (el ModelBiped(0) de erluza pintaría mal las skins 64x64).
- Acciones: Jugar → Crear mundo (Legacy o Java según legacyUI, como erluza); Un jugador → LegacyPlayGameScreen /
  GuiSelectWorld; Multijugador; Mods; Skins; Opciones → LegacyHelpOptions / GuiOptions; Salir (respeta hideQuitButton).
- Texturas del menú liberadas al salir a otra pantalla (VRAM PS2); se recargan al volver.
- GuiWelcome101: sale una vez y solo con el menú nuevo activo. Texto nuevo (manejo, tarjeta = skins, cómo volver);
  botones «Continuar» y «Volver a Legacy» (apaga la opción).

## Qué se dejó fuera
- GuiPlayerSettings: depende de la cuenta Microsoft de erluza (GuiMicrosoftLogin, LauncherAccounts…) → la tarjeta abre GuiSkinSelector.
- `newMainMenuDefault101` (forzaba el menú nuevo una vez) y el fichero marcador de la bienvenida (otra escritura en tarjeta/USB).
- Imágenes welcome_blocks/copper/netherite (cosas 1.16 que no tenemos), logo1/logo2 y arrow_down (no se usaban).
- Interfaz Java: «Fondo del menú» no tiene fila en las opciones Java, así que tampoco esta (solo Legacy).

## Mando
Opciones (Ayuda y opciones) → Herencia, o Vídeo si Herencia está llena → «Menú principal» → X/A cambia Legacy ↔ Nuevo.
En el menú nuevo: cruceta izquierda/arriba = anterior, derecha/abajo = siguiente (Jugar, 5 pestañas, Salir, tarjeta);
X (PS2) / A (Xbox) activa.

## Compilación ps2-release
Sin errores ni warnings en los ficheros tocados. Últimas líneas:
```
[6/7] Linking CXX executable ".../wt-152-ps2/bin/ps2/OptiCraft.elf"
-- PS2 ELF packaged: 8847096 file bytes, 8846088 LOAD bytes
label=packaged
text_bytes=7184032
bss_bytes=937620
gcc_except_table_bytes=204985
```
Xbox no compilado (solo guardas `#if PLATFORM_*`, mismas APIs que GuiSkinSelector/GuiMainMenu). Sin probar en PCSX2 ni consola.
