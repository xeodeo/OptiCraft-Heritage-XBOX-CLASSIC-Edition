# Sacar el SDK oficial de PS2 sin instalarlo

Dos scripts para abrir los instaladores del SDK de Sony **sin ejecutarlos**, igual que hacemos con el
XDK de Xbox (`7z x`). Los instaladores de ese SDK son **Wise Installation System** de 2005 y 7-Zip no
los abre (solo ve un stub de 14 KB y un bloque opaco).

El SDK **no** se sube al repo: es material propietario de Sony. Aquí solo van las herramientas.

## De dónde sale

- SDK "PlayStation 2 July 2005 SDK (version 3.0.3)":
  https://archive.org/download/PlayStation2July2005SDKversion3.0.3
- El ISO trae en `Installers\`: `RTLibs&ToolchainSetup.exe`, `SoftwareToolsSetup.exe`,
  `ExtraLibsSetup.exe` y `Docs&TrainingSetup.exe`.

## Uso

Python 3, sin dependencias. Por cada instalador:

```sh
# 1) Volcar los ficheros (salen numerados: 00000.bin, 00001.exe...) + _index.txt
python -I unwise.py "Installers/RTLibs&ToolchainSetup.exe" raw-toolchain

# 2) Encontrar el guion de Wise: el miembro con más rutas %MAINDIR%
#    (en el de toolchain es 00002.bin)
grep -a -c "%MAINDIR%" raw-toolchain/0000*.bin

# 3) Copiar cada fichero a su ruta real
python -I wise_names.py raw-toolchain 00002.bin sce
```

Con los cuatro instaladores en la misma carpeta de salida queda el árbol completo (~1,6 GB).
Unos 12 ficheros por instalador se quedan sin nombre: son piezas del propio instalador Wise.

## Cómo funciona

- `unwise.py`: el payload de Wise es una cadena de bloques *raw deflate*, cada uno seguido del
  CRC32 de los datos descomprimidos. Se descomprime bloque a bloque y solo se acepta si el CRC cuadra,
  así que no hay falsos positivos. Si la cadena se rompe, busca el siguiente bloque válido.
- `wise_names.py`: el guion de instalación guarda, para cada fichero, su CRC32 poco antes de la ruta
  de destino (`%MAINDIR%\ee\gcc\bin\ee-gcc`...). Busca el CRC de cada fichero volcado en el guion y
  toma la ruta que sigue.

## Qué trae y para qué nos sirve

- Compilador: GCC 3.2 (`3.2-ee-030926`), binarios **Linux x86** (estación de desarrollo de Sony).
  No compila el C++17 de OptiCraft ni usa gsKit/audsrv/lwIP, así que **no** sustituye a `psdevwindows`.
- Referencia útil para optimizar con las VU:
  - `Docs&Training/HardwareManuals/VU_Users_Manual.pdf`, `GS_Users_Manual.pdf`.
  - Charlas DevCon sobre VU1/VIF en `Docs&Training/Conference Presentations/`.
  - Microcódigo de ejemplo en `ee/sample/vu1`, `ee/sample/basic3d/vu1`, `ee/sample/graphics/`.
