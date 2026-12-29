> **CANCELADO por el usuario (28-12 11:36).** El lanzador descarga cada versión completa, con su .pak, solo desde las releases de GitHub, que sube el usuario. Lo de abajo queda como archivo.

# 254 — El lanzador arma los .pak en la Xbox desde los servidores oficiales (28-12)

**Idea del usuario:** el lanzador avisa de versiones nuevas (mañana la 1.8.9), las baja y quedan completas, con `assets.pak` y
`newfeatures.pak`. En GitHub va solo lo nuestro: XBE, lanzador y una "receta" por .pak. Nada se publica sin su OK.

## Medido hoy (254-datos/receta1.py y receta1.txt; .pak del lanzador)
- 1.7.10: 135 de 152 MB salen de archivos oficiales: copia exacta 41,8 MB, sonido oficial decodificado 88,9 MB (SHA-1 igual al de
  pcm_sfx), idiomas 4,5 MB (94649 valores, 0 nuestros), hojas armadas con casillas oficiales. 1.6.4 y 1.5.2, parecido. 1.2.5: 41 de 54 MB.
- terrain, blocks164, items, newfeatures y newfeatures2: 100 % casillas oficiales.
- ChocoCraft: 139 de 139 texturas iguales a las de ChocoCraft-4.1.5.jar (Modrinth). El mod se baja de su sitio, no de nuestra release.
- **newfeatures.pak es el MISMO archivo en 1.5.2, 1.6.4 y 1.7.10** (MD5 707cf677). Lo que cada versión ya trae se quita en el CÓDIGO
  (NewFeatures.cpp java164ForKey), no en el .pak: las casillas van por índice y no se pueden mover. La 1.2.5 no lo usa. La 1.8.9 usará el
  mismo y ampliará esa tabla.
- newfeatures: camas y parte de los iconos se tiñen o componen con make_newfeatures_pak.py; hay que pasar esas operaciones a la receta.
- Sin origen oficial (16,8 MB por versión): mundo tutorial 11,4, arte de consola en assets/legacy 3,4, skins y packs de skins 0,6, sonidos de
  menú, falorito.ogg, algún PNG de gui. 15 sonidos de bruja y espinas (0,85 MB) sin localizar: buscar en los índices de Mojang.
- Mojang: HTTPS con TLS 1.2 obligatorio (el lanzador ya tiene mbedTLS), los sonidos solo por https, los jar aceptan Range
  (206): se puede leer el índice del zip y bajar solo lo que hace falta, sin los 40 MB del 26.3.

## Receta (texto o binario pequeño, una por .pak, sin contenido de Mojang)
Fuentes: jar (url, tamaño, SHA-1), objeto de sonido (SHA-1), jar de ChocoCraft, archivo nuestro de la release.
Operaciones: COPIA, SONIDO (stb_vorbis + shrink = pcm_sfx), HOJA (casillas origen -> destino, teñido y composición), IDIOMA (clave desde
qué archivo), NUESTRO. Se comprueba el SHA-1 de cada fuente y el de cada entrada final (PNG: el de sus píxeles).

## Pasos
1. PC: generador de recetas y armador de referencia. Prueba: rehacer los 5 .pak y comparar entrada por entrada.
2. Xbox: armador dentro del lanzador (rama wifi-instalar): poca RAM, escribe directo al disco, reanuda si se corta.
3. Probar en xemu desde vacío y luego en la consola del usuario.
4. Builds públicas (xbox-public y -exp) de las 4, sin log ni IP. 5. OK del usuario y release.

## 28-12: el lanzador descarga de la release `ultima` (rama wifi-instalar, 1efcb453; registros e informe: 257)

Hecho en `wt-wifi`. Lanzador público compilado en `wt-wifi/bin/xbox-launcher/iso/default.xbe`; no está copiado al lanzador
del usuario ni a la consola. La release `ultima` no existe todavía: la sube el usuario con `wt-wifi/scripts/xbox/PUBLICAR_RELEASE.md`.

| Punto | Commit | Qué hace |
|---|---|---|
| 1 | b018fc63 | Cualquier carpeta de `manifest.txt` sale en la lista (hasta 13) y avisa de las nuevas. Los archivos del lanzador van con cualquier versión |
| 2 | 5a46d632 | Reanuda con Range, también tras apagar. Cada reintento pide el enlace otra vez a GitHub |
| 3 | 98562ba8 | Espacio libre, velocidad, B para parar, cambio todo o nada (`cambio.txt`) |
| 4 | 356baa43, fcd5adc0 | `montar_ultima.py` (rechaza builds de prueba, sube solo lo nuevo con `--anterior`) y guía |
| 5 | 390f88af | Build de prueba `XBOX_LAUNCHER_TEST` y arreglo de los búferes de XNet |

Archivos en la consola, junto a `default.xbe`: `instalado.txt` (lo instalado), `descarga.txt` (a quién pertenece cada `.part`),
`cambio.txt` (solo existe durante el cambio; si está al arrancar, se deshace).

### Probado en xemu, 64 MB, servidor local (`buzon-xbox/254-pruebas/lanzador/prueba_lanzador.py`)
- `todo`: desde vacío, 2 cortes, versión 1.8.9 desconocida, parar con B, quitar la corriente, archivo dañado, sin espacio,
  disco lleno a media descarga, enlace caducado, 503, servidor sin Range, corte de corriente a mitad del cambio, y un zip de
  7 MB de la release v1.3 desde GitHub por HTTPS.
- `disco`: arrancado desde el disco duro (D: escribible) instala, se sustituye a sí mismo y arranca el nuevo.
- `grande`: `.pak` de 158 MB en 5 min 4 s, 560 KB/s (tope de la red de xemu), RAM libre mínima 55,8 MB, constante.
- `publico`: la build pública arranca y lee la lista.

### Sin probar
- La consola real, y la velocidad allí.
- Una versión real descargada y jugada: en las pruebas los archivos de juego eran relleno.
- La release `ultima` de verdad, con sus archivos.

### Límites
- La Xbox no comprueba el certificado de GitHub. El SHA-256 detecta daños, no a quien controle la red y cambie también la lista.
- Los lanzadores ya instalados no traen esto: hay que copiar el nuevo a mano una vez.
