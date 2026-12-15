# Traspaso 03-12-2026 (mañana) — PS2 pareja con Xbox

## Hecho y commiteado
- **port152-ps2** (wt-152-ps2): 4c197686 pestañas crafteo 2x2, b5143522 recuadro verde encima, faf5c57d intro xeodeo +
  logo PS2 propio (`/legacy/title-ps2.png` en data/, git lo ignora), efc5e1ae letra nítida en listas
  (`legacyDrawListRowText`), 9640b628 + e119e7bf opciones en el mundo sin logo y centradas, sin relieve claro (PS2),
  7836fd2a pasto gris (inventario/enderman + rehacer chunks al cambiar de pack), e119e7bf agua invisible
  (atlas corta alfa a 26 = 10 % de Java, antes 128), 45028f6a quita el log temporal, 95d65d5b fondo de menú
  clásico/noche/día-noche (Opciones > Vídeo > Siguiente en PS2).
- **Xbox 1.5.2** (wt-build-152, port152-int): 15e0ab7a, 508a6fae, 489246d6, c013852a.
- **Xbox 1.2.5** (wt-opti30, opti30-erluza): 312d30c9, 715c53c9, 8fa90ce4.
  En los dos Xbox, `GuiTexturePackDownload.cpp` lleva la letra nítida SIN commit (tenía trabajo a medias).

## Pendiente
1. **Crash PS2 real al entrar al Paper 1.12.2** (192.168.0.18:25566): entra y a los 21 s se cae. debug.log de USB se
   corta. Escuchador UDP 9999 encendido (`OptiCraftHeritageEdition\xbox-spike\escuchar_log.py` → netlog.txt).
   Repetir con el ELF de las 10:41 y leer la última línea.
2. **Fondo de noche en Xbox**: el parche de 95d65d5b no aplica (cambios sin commit en GameSettings*, StringTranslate,
   LegacyVideoOptions). Meterlo a mano + `panorama_night.png` en `wt-152-codex\build\xbox-release\port152-data\assets\legacy`
   y `OptiCraftHeritageEdition\data\assets\legacy`.
3. **Subir las 4 Xbox** (compilar-y-subir.ps1 -Which "152,125" -Presets "xbox-release-exp,xbox-release"): la consola
   no respondía por FTP. Recompilar antes (faltan pasto + fondo).

4. **Cuelgue al volver de la pausa (un jugador, PS2 real)**: la memory card (libmc) iba fuera de Ps2IopLock y
   chocaba con la música al guardar. Arreglo cd8ccf99, ELF 11:00 en la USB, por probar.
5. **Online 1.12.2**: con a17fe37c sigue fallando (llega a "join game" y se para). Aparcado hasta que esté más estable.

## USB PS2 (E:\APPS\OptiCraft152)
ELF 10:41, title-ps2.png, panorama_night.png, packs: JoliCraft 1.5.2, Jolicraft 1.2.x, *_PS2 (Faithful 1.5.2,
John Smith Legacy, Dokucraft Light reconvertidos a 16x en `texturas\convertidos\ps2-16x`). Los 32x se ven mal en PS2.

## HTML
`ESTADO-OPTICRAFT.html` con buscador + área por pestaña; las tareas `ps2-*` van solo a la pestaña PS2.

## Tarde 03-12
- PS2 ae34da81 chocobo con su sonido (buscaba kweh.ogg, en PS2 solo hay .adp).
- 23e1bafb / Xbox eccd52fd / 1.2.5 33e6136e: Crear mundo ya no reabre el teclado al volver de Opciones de juego.
- PS2 99426d2f: hielo opaco, niebla Nether como Xbox, lluvia (V rebasada). Sin probar.
- ELF con todo en wt-152-ps2/bin/ps2/OptiCraft.elf: FALTA copiarlo a la USB (no estaba conectada).
- Aportes a erluza: plan en 153-APORTES-ERLUZA-03-12.md.
