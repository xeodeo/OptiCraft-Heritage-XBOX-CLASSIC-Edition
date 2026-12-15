# 161 — Encargo: menú principal nuevo «101» de erluza, como opción (04-12)

Pedido del usuario 04-12: «de erluza implementa el menú principal nuevo 101 con su pantalla de bienvenida, como
opción; el Legacy se queda».

## Dónde
- Árbol: `wt-152-ps2` (rama `port152-ps2`). Es la rama buena de PS2 y la fuente de Xbox 1.5.2: el código debe
  compilar también para Xbox (guardas `#if PLATFORM_PS2` / `PLATFORM_XBOX` con valor, no `#ifdef`).
- Código de erluza: repo `OptiCraftHeritageEdition`, ref `erluza/main` (base 1.2.5, sin historia común: a mano).
  `git -C OptiCraftHeritageEdition show erluza/main:<ruta>`.
  - `src/net/minecraft/src/{NewMainMenu,NewMainMenuLayout,MainMenuStyle,GuiWelcome101,GuiPlayerSettings}.{h,cpp}`
  - Enganches en su `GuiMainMenu.cpp/.h` y `GameSettingsPersistence.cpp` (newMainMenu, default101).
  - Imágenes: `resources/newmainmenu/assets/gui/newmainmenu/*.png` (+ `assets/legacy/logo1.png`, `logo2.png`),
    `manifest.txt` describe el nine-slice de cada una.

## Qué
1. Opción nueva en ajustes «Menú principal: Legacy / Nuevo (101)» (`newMainMenu` en options.txt, por defecto
   **Legacy**, que el usuario sigue usando). Ponerla junto a «Fondo del menú» (LegacyHeritageOptions) y en la
   interfaz Java si existe sitio equivalente. Traducción ES en StringTranslate.
2. Con «Nuevo», GuiMainMenu dibuja NewMainMenu (como erluza: priority New > Legacy > Classic, MainMenuStyle).
   Mando: cruceta mueve, X/A activa, como en erluza. Acciones = las mismas pantallas que nuestro menú
   (Un jugador -> nuestra LegacyPlayGameScreen/selector actual, Multijugador, Mods, Skins, Opciones, Salir).
3. GuiWelcome101: la bienvenida que se ofrece una vez (tryOffer). Adaptar el texto a lo que tenemos.
4. GuiPlayerSettings (tarjeta del jugador): solo si encaja sin traer otras dependencias; si no, que la tarjeta
   abra nuestra pantalla de skins.
5. Fondo: el panorama que ya dibuja nuestro menú (respeta «Fondo del menú», incluidas las Wii U y Aleatorio).
6. Logo: nuestro `/legacy/title-ps2.png` en PS2 (ver LegacyUiPolicy/LegacyUiAssets), el de Xbox en Xbox.

## LO NUESTRO MANDA
No tocar el menú Legacy ni el clásico salvo para el desvío. No traer nada más de erluza (ni menú de música, ni
mods/autologin, etc.). Comentarios WHY «from erluza 997144c6 / 7dfa6be1» en lo traído.

## Trampas
- Las imágenes van a `wt-152-ps2/data/assets/gui/newmainmenu/` (data/ está en .gitignore: copiarlas también a
  `wt-152-ps2/bin/ps2/usb/MCBETA/data/assets/...`). Que todo funcione si faltan (erluza ya tiene fallbacks).
- PS2 VRAM 4 MB: no cargar texturas grandes; liberar las del menú nuevo al salir del menú si es fácil.
- `ModelBiped` / RenderHelper: comprobar que nuestras firmas coinciden (somos 1.5.2).
- No compilar con `/fp:fast`. Candado `buzon-xbox/BUILD.lock` para compilar.
- `git add <ficheros>` uno a uno, nunca `-a`. No push.

## Aceptación
- Compila `ps2-release` sin errores (cmake de VS 2022, ver skill opticraft 5.6).
- Con la opción en Legacy el menú es idéntico al de antes.
- Informe: lista de ficheros, qué se adaptó y qué se dejó fuera, en `161-INFORME.md`.
