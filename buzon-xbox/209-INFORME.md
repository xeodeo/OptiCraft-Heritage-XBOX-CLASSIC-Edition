# 209 — INFORME: 1.6.4 fase 7, HUD e interfaz

Rama `port164` (wt-164), encima de `c793fd53`. Sin push, sin FTP.

## Commits
- `706307b3` La fuente dibuja los espacios duros (U+00A0, U+202F) como espacios normales.
- `d4614b81` HUD: mensaje sobre la barra como en Java 1.6.4, y "mount.onboard" al montar.
- `c19a089b` Barra del jefe (dragón, Wither) con la vida en float y el nombre de la etiqueta, como `BossStatus.setBossStatus` de 1.6.4.
- `d4031774` Selector de idioma Legacy con lista que se desplaza. La pantalla Java ya no busca packs de texturas cada segundo.
- `804aa443` Textos de "Paquetes de recursos" (`options.resourcepack`, `resourcePack.*`).

## 1. GuiIngame: diferencias entre Java 1.5.2 y 1.6.4
- Barra de salto del caballo en vez de la de experiencia, sin número de nivel mientras se monta: **ya estaba** (204).
- Al montar, la comida se oculta y salen los corazones de la montura: **ya estaba** (204).
- Mensaje de encima de la barra ("Now playing", `func_110326_a`): **hecho**.
  - Sube de alto−48 a alto−68.
  - Se desvanece sobre 255 y no se dibuja por debajo de alfa 8.
  - Ahora es genérico: color que cambia para los discos, blanco para lo demás.
- "mount.onboard" ("Pulsa LS para bajarte"): **hecho**.
  - Java lo enseña en `handleAttachEntity`. Aquí se mira el paso de "no monta" a "monta" en el propio jugador, así vale para un jugador y para multijugador.
  - En Xbox el botón sale como LS/RS.
- Barra del jefe con vida float y nombre de la etiqueta: **hecho**.
  - Servidor 1.6.4 y un jugador: usa la vida float (slot 6).
  - Servidor 1.5.2 o traductores (protocolo 61): sigue con el slot 16 entero, que es lo único que mandan.
- Corazones con la vida máxima del atributo: **se deja**. Eso es varias filas de corazones si pasan de 20, la fila de armadura y burbujas encima de todas, y la regeneración con `% ceil(max+5)`.
  - Va junto con la Mejora de salud y la Absorción (fase 5). Lo hará quien haga la absorción.
  - Con vida máxima 20 y sin absorción se dibuja igual que ahora.
- Corazones amarillos de absorción: **no tocado**, como pedía el encargo.
- Texto de depuración "Minecraft 1.6.4": **no aplica**. Nuestro F3 pone "OptiCraft".
- `widgets.png` separado de `gui.png` y `ResourceLocation`: **no aplica**. Seguimos con nuestro pak y `gui.png`.
- Lista de jugadores y marcador: solo cambian nombres de métodos (`formatPlayerName`, `getScorePoints`). **Nada que hacer**.

## 2. Selector de idioma
- Java (`GuiLanguage`): ya era la lista de 1.6.4 (`GuiSlot` con desplazamiento, ordenada por código).
  - Lee `lang/languages.txt` del pak 1.6.4: 58 idiomas con su `.lang`.
  - Los nombres son los mismos de `pack.mcmeta` de Java 1.6.4, hasta las rarezas (ky_KG en hindi, mi_NZ "Bahasa Melayu").
  - Quitado el refresco de packs cada 20 ticks: era de 1.5.2 y en Xbox suponía leer el disco una vez por segundo.
- Legacy (`LegacyLanguageOptions`): antes iba por páginas con Anterior/Siguiente. Ahora es una lista que se desplaza:
  - abre con el idioma actual en el centro;
  - arriba/abajo pasan del borde y la lista se mueve;
  - izquierda/derecha saltan una pantalla;
  - la rueda funciona en PC;
  - tiene barra de desplazamiento;
  - la fila que ocupaban Anterior/Siguiente es ahora para idiomas (8 filas y Aceptar).
- Se dejan:
  - los 7 idiomas de Java que no tienen `.lang` en nuestros datos (en_AU, ga_IE, hi_IN, id_ID, kw_GB, ms_MY, no_NO);
  - el nombre del hebreo, que sale vacío "(IL)" porque la fuente no tiene letras hebreas. Ya pasaba antes.

## 3. Opciones
- `EnumOptions`, `GuiOptions`, `GuiVideoSettings` y `GuiControls` de 1.6.4 son iguales a los de 1.5.2, salvo:
  - "Texture Packs" pasa a "Resource Packs": **hecho**. El botón de Ajustes de vídeo y los títulos y textos de la pantalla de packs usan `options.resourcepack` y `resourcePack.*`, traducidos en 55 idiomas (los demás salen en inglés).
  - OptiFine 1.6.4 quitó ese botón de Ajustes de vídeo. Aquí se queda, porque con el mando es el camino corto a los packs.
  - `lastServer`, que guarda todo lo que hay tras el primer ":": nuestro `GameSettingsPersistence` ya lo hacía. **Nada que hacer**.
- No aplican en Xbox: pantalla completa, vsync, pantalla táctil, `overrideWidth/Height` y la carpeta de packs (la consola los descarga).

## 4. Creativo (probado en xemu)
- Bloques de construcción, al final: arcilla teñida (16 colores), bala de paja, arcilla endurecida y bloque de carbón. Mismo orden que en Java.
- Decoración: las 16 alfombras.
- Miscelánea: armaduras de caballo de hierro, oro y diamante, y los huevos.
  - Los huevos de caballo, burro, mula, caballo zombi y caballo esqueleto son de `c793fd53`; no los he tocado.
- Herramientas: rienda y etiqueta, antes de los libros encantados.
- No hizo falta cambiar código. Las pestañas ya estaban en `CreativeTabs.cpp`, de las fases 1 a 4.

## 5. Espacio duro (U+00A0)
- `FontRenderer::getCharIndex` trata U+00A0, U+202F y U+2007 como ' '.
- Probado en xemu: "[Rcon: Tiempo ajustado a 1000]" sale con sus espacios.
- Anotado en `PLATAFORMAS-QUE-HACER.md`: pasa igual en 1.5.2, 1.2.5 y PS2, con el mismo código en las tres.
  - En el pak 1.5.2 hay espacios duros en es_ES, fr_FR y ro_RO (76 claves).
  - En el pak 1.2.5, en fr_FR y ko_KR.
  - No he tocado esos árboles.

## Compilación
- `xbox-release-exp` y `xbox-release`: exit 0, con el candado. Solo los avisos LNK4229 de siempre.
- Las XBE de 1.6.4 quedaron copiadas en el ClassicXboxLoader (lo hace el preset). No subidas por FTP.
- Build de prueba con autopiloto: exp, en `build/xbox-test208`.

## Pruebas en xemu (mi propia instancia, ya cerrada)
- Menú Legacy, Idioma: abre en "Español (España)" centrado y con barra. Abajo desplaza fila a fila y derecha salta una página. Fotos en `buzon-xbox/209-fotos/`.
- Servidor 1.6.4 de prueba (puerto 25574, mío, ya parado):
  - `time set` por rcon: el texto sale con espacios;
  - montar el burro: "Pulsa LS para bajarte" sobre la barra;
  - creativo: las 4 pestañas de arriba con todo lo nuevo.
- Medidas: freeKB entre 29324 y 29580. fps 62-63 en el mundo; 52-55 con el inventario creativo abierto, que gasta en dibujar objetos. HUD 0,1-1,1 ms.
- Log: sin `[E]`, `nan`, `X87` ni watchdog.
- Sin probar:
  - la barra del dragón o del Wither, por no tener un jefe a mano. Hay que mirar que baje al pegarle en un jugador, en un 1.6.4 y en un 1.5.2;
  - la pantalla de idioma Java (no Legacy), en la que solo se quitó el refresco.

## Queda
- Corazones con atributo de vida máxima (varias filas, armadura encima) junto con la absorción, en la fase 5.
- Portar el arreglo del espacio duro a 1.5.2, 1.2.5 y PS2 (ver `PLATAFORMAS-QUE-HACER.md`).
- Si se quieren los 65 idiomas de Java: añadir los 7 `.lang` que faltan y rehacer el pak.
