# 257 - Lanzador que descarga de la release `ultima` (28-12)

Rama `wifi-instalar`, `1efcb453`, en el remoto xbox. Lanzador final: `Desktop\release nueva\publicas-sin-log\lanzador\default.xbe`
(MD5 `de5e517dc798d94e62cd86f89e650a78`), compilado limpio, `XBOX_LAUNCHER_TEST=OFF`, aceptado por `montar_ultima.py` junto con las públicas
de 1.7.10 y 1.6.4 (`254-pruebas/lanzador/montar_ultima.txt`).
Guía para subir la release: `wt-wifi/scripts/xbox/PUBLICAR_RELEASE.md`.

## Registros (`buzon-xbox/254-pruebas/lanzador/<prueba>/log.txt`, con capturas)
xemu, 64 MB, servidor local, archivos de relleno. `SRV` = servidor, `END` = final de una instalación, `file` = archivos en disco.
Código de `1efcb453`. En `390f88af/` está la pasada anterior, sin el cambio del clúster; `velocidad` es una prueba suelta anterior.

| Caso | Registro | Segundos | Resultado |
|---|---|---|---|
| Desde vacío y 2 cortes | todo | 22-39 | sigue en 2097152 y 4194304 |
| Versión 1.8.9 desconocida | todo | captura 03 | aviso y se instala |
| Parar con B | todo | 85, 104 | sigue en 1709230 |
| Quitar la corriente (cerrar xemu de golpe) | todo | 107, 122 | sigue en 3582260 |
| Archivo dañado 2 veces | todo | 155 | se rechaza, el `.pak` viejo sigue |
| Sin espacio antes de empezar | todo | 187 | no baja nada |
| Disco lleno a medias | todo | 208, 217 | el viejo sigue, continúa en 3205830 |
| 403, 503, cortes y sin Range | todo | 241-263 | termina bien |
| Ya al día | todo | 265 | no baja nada |
| Reinicio a mitad del cambio | todo | 287-303 | vuelve la versión anterior; no baja otra vez |
| GitHub real, HTTPS, 7 MB | todo | 319-333 | SHA-256 correcto |
| Lanzador que se cambia a sí mismo, D: en disco duro | disco | 62-98 | el nuevo arranca |
| `.pak` de 158 MB | grande | hasta 323 | 560 KB/s, RAM libre mínima 55796 KB |
| Clúster 16 y 64 KB | cluster | 17, 19, 45 | 15520 y 15744 KB, igual que lo calculado en el PC |
| Build pública | publico | captura | arranca y lee la lista |

## Clúster
`XGetDiskClusterSize` da el tamaño real; si no contesta, se cuenta con 64 KB. El de 64 KB se probó forzando el valor, no con
una partición F: grande de verdad.

## Sin probar
- Consola real: velocidad, F: grande y apagado de verdad.
- Una versión descargada y jugada.
- La release `ultima`, que no existe todavía.

La Xbox no comprueba el certificado de GitHub: el SHA-256 detecta daños, no a quien controle la red y cambie también la lista.

Repetir: `sh 254-pruebas/turno.sh "lanzador" sh 254-pruebas/lanzador/cx.sh todo <carpeta temporal> 700`.
