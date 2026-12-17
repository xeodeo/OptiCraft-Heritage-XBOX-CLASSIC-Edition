# 216 — La 1.6.4 en servidores 1.2.5 y 1.5.2 (subagente Claude, 17-12)

Rama `port164` (wt-164), HEAD `c138fce2`. Build autotest (`build/xbox-test208`), xemu propio y servidores
propios (copias en `servidor-216-*`, puertos 25590 y 25592). Sin push, sin FTP, **sin commits** (no hizo falta
cambiar código).

## Resultado: entra y se juega en los dos

### Servidor 1.2.5 (protocolo 29)
- Ruta: `PreNettyLegacyAdapter` + `Legacy29Bridge` (log: `connect ready: proto=29 mode=erluza-adapter wire=61`).
- Mundo del servidor 1.2.5 del usuario (copia), modo supervivencia.
- Bien:
  - entrar, terreno y jungla;
  - andar;
  - romper tierra (sale el objeto);
  - poner tierra y piedra (el contador baja);
  - chat del servidor (`say` y avisos de rcon);
  - objetos de `/give`;
  - inventario;
  - cofre: se pone, se abre, sigue ahí tras reconectar;
  - mobs: huevos de cerdo y zombi; los zombis me mataron;
  - pantalla de muerte y reaparecer (`handleRespawn`, vida llena).
- Capturas: `216-capturas/125-*.png`.

### Servidor 1.5.2 (protocolo 61 nativo)
- Log: `connect ready: proto=61 mode=native`, con cifrado.
- Mundo nuevo normal, modo creativo.
- Bien:
  - entrar, terreno, mar y playa;
  - ovejas y calamares;
  - andar;
  - chat de rcon y `/give`;
  - inventario creativo;
  - poner y romper tierra;
  - cofre: se pone y se abre. Metí un objeto, cerré y volví a abrir, y seguía dentro (lo guarda el servidor).
- Capturas: `216-capturas/152-*.png`.

### Log
- Ni nan ni X87 en ninguno de los dos.
- Un `[E][xbox.watchdog] main stuck 2000ms phase=frameBegin` en la sesión de 1.5.2. Seguramente son las pausas
  del gdbstub (livepad para la CPU), pero no lo puedo asegurar: ver la nota siguiente.
- FPS de mi xemu: ~65-75.
- **Ojo**: durante la prueba otra máquina mandaba su log al mismo `netlog.txt`, con otras posiciones
  (-55/373, -78/189) y `alive 51300`. Seguramente la consola real del usuario.
  - Las líneas no dicen de dónde vienen.
  - Algunas cosas del log (frame=33 ms, ese watchdog) pueden ser de la otra máquina.

## Lo que parecía fallo y no lo era (todo del banco de pruebas)
- **"El cofre no se pone" en 1.2.5**: no llegaban las pulsaciones.
  - Con `livepad hold/tap` a veces la escritura no se aplica (lo del `$c` del gdbstub).
  - Herramienta fiable: un `set` + `cont.py` por cada cambio (`scratchpad/216/a.sh`).
- **"Clic doble" en el inventario** (coge y suelta en el mismo hueco): la pulsación duraba ~1 s por el tiempo de
  arrancar los scripts, y la GUI repite la pulsación.
  - Con `scratchpad/216/tap.py` (pulsa y suelta en una sola sesión gdb, 60 ms) hace un solo clic.
  - Pasa igual en 1.2.5 y en 1.5.2, así que no es del protocolo.
- Las transacciones de ventana (`TX WindowClick` / `RX Transaction accepted=1`) van bien en las dos versiones.

## Sin probar
- Escribir chat **desde** la Xbox (hace falta el teclado en pantalla). Recibir chat sí funciona.
- Mover objetos al cofre en 1.2.5. Las transacciones se aceptan, pero el clic doble deshizo los movimientos y no
  lo repetí con `tap.py`.
- Crafteo y horno en 1.2.5/1.5.2.

## Incidencias
- Mientras estaba parado por el límite de uso, el PC se quedó sin memoria: se cerró mi xemu y también los
  servidores del usuario (1.6.4 y `server.jar`). Al acabar, esos servidores están otra vez en marcha; no los toqué.
- Después seguí con un solo servidor cada vez a `-Xmx512M`.

## Limpieza
- `wt-164/bin/xbox-autotest/iso/autoconnect.txt` devuelto a `10.0.2.2 25574 78`.
  - La ISO autotest que hay compilada lleva todavía `25592 61` dentro; se arregla en la próxima compilación.
- Mis servidores parados y `servidor-216-*` borrados. Mi xemu cerrado. `BUILD.lock` quitado.
