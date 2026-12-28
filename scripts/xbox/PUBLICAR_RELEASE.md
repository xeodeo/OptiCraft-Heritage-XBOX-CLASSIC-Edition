# Publicar una versión para el lanzador

El lanzador de la Xbox (`default.xbe`) baja todo de **una sola release de GitHub, con la etiqueta `ultima`**.
Lee `manifest.txt`, compara con lo que hay en la consola y descarga solo lo que falta. Las versiones no están
escritas en el lanzador: si mañana hay una carpeta `1.8.9`, sale en la lista y avisa.

## 1. Preparar la carpeta

Una carpeta `OptiCraft` igual que la de la consola:

```
OptiCraft\
  default.xbe            el lanzador
  data\                  sus imágenes
  1.7.10\                una carpeta por versión
    OptiCraft.xbe  OptiCraft_720p.xbe  OptiCraft_exp.xbe  OptiCraft_exp_720p.xbe
    assets.pak  newfeatures.pak  version.txt  default.tbn  data\  skins\  texturepacks\
```

Los `.xbe` tienen que ser los públicos (presets `xbox-public` y `xbox-public-exp`), sin log.

## 2. Montar los archivos

```
python -I scripts\xbox\montar_ultima.py "C:\ruta\OptiCraft" "C:\ruta\salida" --build "28-12-2026"
```

- Si un `.xbe` lleva la IP del PC, es de prueba, o falta algo, lo dice y **no escribe nada**.
- Si va bien, deja en `salida\subir\` lo que hay que subir. Los nombres ya son los buenos: no los cambies.

## 3. Subirlo

**La primera vez**

1. En GitHub: *Releases* → *Draft a new release*.
2. En *Choose a tag* escribe `ultima` y créala. Título, el que quieras.
3. Arrastra **todos** los archivos de `salida\subir\`, `manifest.txt` incluido. Espera a que acaben.
4. *Publish release*. No la marques como borrador: el lanzador no vería nada.

**Las siguientes veces**

1. Baja el `manifest.txt` que hay ahora en la release y móntalo así, para subir solo lo nuevo:
   `... --build "02-01-2027" --anterior "C:\ruta\manifest.txt"`
2. Edita la release `ultima` y arrastra los archivos de `subir\`, **menos** `manifest.txt`. Espera a que acaben.
3. Lo último: borra el `manifest.txt` viejo, sube el nuevo y guarda.
4. Si quieres, borra después los archivos que salen en `salida\borrar.txt`. Ya no se usan.

El orden importa: mientras `manifest.txt` sea el viejo, las consolas siguen viendo la versión anterior completa.

## Añadir una versión nueva (por ejemplo 1.8.9)

Pon su carpeta `1.8.9` junto a las demás y repite los pasos 2 y 3. Deja también las otras versiones en la carpeta:
la lista describe **toda** la release, y una versión que no esté deja de ofrecerse (la que ya esté instalada no se borra).

## Qué hace la consola

- Comprueba el espacio libre antes de empezar. Hace falta sitio para lo nuevo **además** de lo instalado.
- Cada archivo va a `<nombre>.part` y se comprueba con SHA-256. Solo cuando están todos se cambian por los viejos.
- Si se corta la red, reintenta. Con B se para. Al volver a pulsar Update, incluso tras apagar, sigue donde iba.
- No toca partidas, ni packs o skins que haya puesto el usuario.
- La lista y los archivos viajan por HTTPS, pero la Xbox no comprueba el certificado de GitHub. El SHA-256 detecta
  descargas dañadas, no a alguien que controle la red y cambie también la lista.
