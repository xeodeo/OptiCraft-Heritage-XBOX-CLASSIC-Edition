# 212 — 1.6.4: traductores (1.8 → 1.21) con caballos, burros, mulas, correas (subagente de Claude)

## Para qué
En la 1.6.4 los servidores 1.6.4 ya van en protocolo nativo 78 (encargo 208, `buzon-xbox/208-ANALISIS.md` y
`208-INFORME.md`: léelos enteros). Pero los traductores (1.8.9 / 1.12.2 / PreFlattening / ModernJava 1.13+) siguen
produciendo bytes 1.5.2 (protocolo 61): no existen Packet27 PlayerInput, Packet44 atributos, Packet100 tipo 11
(inventario del caballo) ni Packet39 con correa. Resultado visto en el código:
- `PreFlatteningAdapter.cpp` `mapMobType`: 1.11+ separa caballo/burro/mula/caballo zombi/caballo esqueleto en ids
  propios (28, 29, 31, 32...) y caen en `default: return 54` = ZOMBI. El usuario quiere: burro de 1.12 = burro normal.
- Ni color/variante, ni silla, ni armadura, ni cofre, ni montar con salto, ni abrir inventario con Y, ni correas.
- `ModernEntityTables.cpp` (1.13+): no hay entradas de caballos.

## Qué hacer (fase C del 208)
1. Que, SOLO en la build 1.6.4 (wt-164), los traductores entreguen al juego el dialecto 78 cuando haga falta
   (decidir: o el traductor emite 78 entero, o 61 + los paquetes 78 que faltan). Las versiones 1.5.2/1.2.5 no se tocan.
2. Entidades: 1.8 (EntityHorse con tipo en metadatos), 1.9-1.10, 1.11-1.12 (ids separados), 1.13+ → todos a
   EntityHorse (id 100) con su tipo (0 caballo, 1 burro, 2 mula, 3 zombi, 4 esqueleto), variante, silla, armadura,
   cofre, domado/dueño, crías. Traducir los metadatos de cada versión a los índices del DataWatcher 1.6.4.
3. Montar: Steer Vehicle / Player Input, salto cargado (Entity Action start/stop horse jump con fuerza), abrir
   inventario del caballo (Entity Action open inventory → Open Window "EntityHorse" con id de entidad), Set
   Passengers (1.9+) ↔ Packet39 attach. Correas: Attach Entity (1.9+ leash) ↔ Packet39 estado 1, nudo en valla.
4. Llamas (1.11+) siguen como oveja (no hay llama en 1.6.4); no las cambies salvo que sea trivial verlas como mula.
5. Claves de chat sin traducir vía traductor (p. ej. `commands.op.success`): pasar la búsqueda en .lang también a
   los adaptadores si es seguro desde el hilo de red (208-INFORME lo explica).

## Pruebas (xemu propio, con BUILD.lock)
Servidores de prueba PROPIOS en puertos libres (no 25565-25574: 25565-25571 y 25574 son del usuario y están en uso o
reservados; usa p. ej. 25590+). Hay copias de servidores en `Minecraft en xboox clasico\servidor-1.12.2`,
`servidor-*`: copia a una carpeta nueva, no arranques las del usuario. Probar al menos 1.12.2 y una 1.13+ (1.20.1
o la que haya): ver caballo, burro, mula, caballo zombi/esqueleto con su aspecto, montar, saltar, inventario con Y,
cofre del burro, correa a valla. Medir KB libres y fps; log sin nan/[X87]/[E].
OJO: `wt-164/bin/xbox-autotest/iso/autoconnect.txt` apunta a 25580; cámbialo a tu puerto.

## Reglas
Comentarios WHY. `git add <fichero>` uno a uno, nunca -a, nunca `xbox-spike/netlog.txt`. Commits en inglés con
`Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Compilar `scratchpad\bx164.ps1`
(`C:\Users\xeodeo\AppData\Local\Temp\claude\s\931063037882\scratchpad`) con el candado `buzon-xbox/BUILD.lock`.
No cerrar el emulador del usuario. No push, no FTP. Nunca /fp:fast.

## Entrega
`buzon-xbox/212-INFORME.md` en español: commits, qué versión de servidor probaste y qué se vio, qué queda.
