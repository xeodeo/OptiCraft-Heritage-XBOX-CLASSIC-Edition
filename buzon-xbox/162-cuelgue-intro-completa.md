# 162 — PS2: cuelgue al arrancar si se deja correr la intro entera (04-12)

Usuario 04-12: «si dejo seguir la animación de inicio hasta el fin, crashea».

## Log (xbox-spike/netlog.txt)
- Arranques con la intro completa (logo1+logo2+logo3 enteros): 442781 OK, 443053 MUERE, 443561 OK, 446839 MUERE.
  Salto en logo3 tardío (445950) también MUERE. Saltos en logo1/logo2 (pronto): todos llegan al menú.
- Siempre muere igual: el log se corta en el escaneo de `data/resources/newsound/...` (ThreadDownloadResources::loadResource,
  `[SCAN] list`), en distintas carpetas (ambient/cave, damage, mob). Sin excepción en el log: corte seco.
- La música (hilo prio 32, Ps2MusicStream, calm1.pcm) arranca en «logo begin logo1» y sigue leyendo de la USB durante el escaneo.
- Ya existía antes del ELF d9c8b04a (443053 es de por la mañana): NO lo trae el menú 101.

## Lo que ya está descartado
- Ps2IopLock (semáforo, recursivo) envuelve fio* (newlib usa fio; fileXio.irx se carga pero no hay fileXioInit en el EE) y audsrv*.
- feedBytes duerme (DelayThread) cuando el anillo está lleno: no hay bucle activo evidente.

## Hipótesis / siguiente paso
- Carrera intermitente IOP (USB bdm) entre lecturas de la música y dopen/dread del escaneo, que depende del momento
  (con salto pronto el escaneo coincide con el llenado inicial del anillo; tras ~8 s, con el ritmo estable).
- Experimento barato: no leer música mientras dura el escaneo de recursos (bandera en Ps2MusicStream que el hilo mira
  antes de cada read; el anillo de audsrv tapa ~1 s) o arrancar la música del intro después del escaneo. Medir 5 arranques
  con intro completa.

## 04-12 tarde
- Con el ELF d9c8b04a se colgó también saltando la intro pronto (mismo sitio, newsound/mob/chocobo). Arreglo probado: cc65f496 (la música no lee la USB durante el escaneo; ps2MusicIoQuiet). En la USB, por probar.
