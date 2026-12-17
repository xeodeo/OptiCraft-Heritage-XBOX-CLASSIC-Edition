# 217 — Soltar objetos en 1.20.1 (creativo) y crash al soltar desde el creativo

Subagente 217, 17-12. Probado en mi xemu contra mi copia de servidor 1.20.1 (:25590, proto 763) y
servidor 1.6.4 nativo (:25592, proto 78). Todo borrado al acabar; autoconnect.txt vuelve a `10.0.2.2 25574 78`.

## Causas

1. **Crash (lectura de memoria liberada).** `GuiContainerCreative::handleMouseClick` llamaba a
   `dropPlayerItem(held)` ANTES de `sendPacketDropItem(held)`. En multijugador
   `EntityClientPlayerMP::joinEntityItemWithWorld` borra el EntityItem en el acto, y con él el ItemStack
   (DataWatcher es dueño), así que `Packet107CreativeSetSlot` copiaba memoria liberada
   (`ItemStack::copy+0x49`, el mismo stack del log). Java no fallaba por el GC.
2. **Lo soltado se quedaba en el inventario (1.20.1).** Desde 1.17 el servidor da por hecho que el
   cliente ya quitó el objeto (`setRemoteSlot`) y no manda SetSlot. Nosotros esperábamos su respuesta.
3. **Soltar desde el creativo no llegaba al servidor.** El traductor filtraba la ranura -1 (= «tirar»)
   en 1.13+ y en 1.7–1.12.
4. **Lo soltado llegaba como otro objeto.** El paso cliente→servidor de un ItemStack mandaba ids ≥256
   como piedra (manzanas → 3 piedras). Ahora usa la tabla .ocproto al revés (`OcProtoTable::findWireItem`).
5. **SetSlot de ventana 0 con el creativo abierto** se escribía en la lista del creativo (también ventana 0):
   desaparecía la piedra de arriba a la izquierda y se liberaban stacks que la GUI aún usaba. Ahora va a
   `ContainerPlayer`. En 1.6.4/1.5.2 además se marca la ranura como sabida (`Container::markSlotSynced`):
   sin eso, sacar del inventario-pestaña unos diamantes dados por el servidor y tirarlos los DUPLICABA.
6. **Tras reconectar, B tiraba de una ranura vacía en el servidor.** El traductor se tragaba el
   «Set Held Item» del servidor (guarda la ranura elegida): ahora se pasa como Packet16.
7. **Pestaña Inventario del creativo, clic fuera:** solo tiraba en local (el objeto se perdía). Ahora
   manda el paquete como Java.
8. **(Extra) 1.6.4: espada en creativo.** Java 1.6.4 no deja romper bloques en creativo con espada
   (cliente y servidor); nosotros sí, y el servidor 1.6.4 los volvía a poner. Solo en 1.6.4.

## Commits (sin push, sin subir)

- **1.6.4 wt-164 (port164):** 162efba7 espada creativo (separado) · bc2b0b0b creativo uso-tras-liberar
  · 4a94c16d SetSlot ventana 0 · 2d4db34c soltar en local · 152a4686 traductores.
- **1.5.2 wt-xbox-igualada (xbox-igualada-0612):** b747a138 · 671608ee · da174702 · 6e861b67 (mismos 4, sin espada).
- **1.2.5 wt-opti30 (opti30-erluza):** a9dd3753 creativo · a01bdf93 SetSlot ventana 0 + Packet16 entrante
  (en 1.2.5 era solo de salida) · 466a5e47 soltar en local · a14b4b92 traductores. Aquí no hace falta
  markSlotSynced (no hay pestaña Inventario ni CreativeCrafting).
- Las 3 compilan release y release-exp sin errores.

## Pruebas (xemu, todas OK)

- 1.20.1 creativo: B con 5 diamantes → cliente 3 / servidor 3 / 2 en el suelo; recogerlos vuelve a 5 en ambos.
- Matar oveja/cerdo: el cordero se recoge y cliente = servidor; tirarlos con B: servidor 0, 2 en el suelo.
- Pestañas del creativo: coger manzanas y soltar fuera → manzana en el suelo (antes piedra), sin crash.
- Objetos dados por el servidor con el creativo abierto: la lista del creativo intacta.
- Pestaña Inventario: tirar 7 diamantes del servidor → servidor 0, 7 en el suelo (antes duplicaba).
- Reconectar con la ranura 3: cliente y servidor en la 3; B tira de verdad.
- Supervivencia, inventario Java: soltar fuera → en el servidor.
- Espada en creativo: 1.20.1 y 1.6.4 nativo no rompe (sin parpadeo); con otro objeto rompe.
- 1.6.4 nativo: B baja 5→4 (sin doble resta) y vuelve a 5 al recogerlo.
- 1.5.2 y 1.2.5: solo compiladas, no probadas en xemu (mismo código).

## Pendiente

- Probar en la consola real (el crash solo se vio allí).
- Arenisca cincelada sale mal en la tabla del pak (bloque blanco): dato de la tabla, no tocado.
- Herramientas dañadas en el creativo no mandan el daño (sin NBT) a 1.13+.
- PreFlatteningAdapter (1.7–1.12) sigue ignorando el «Set Held Item» del servidor.

**Resumen:** el crash era usar un ItemStack ya borrado (se tiraba antes de mandar el paquete); lo de
«se queda en el inventario» era que 1.17+ no confirma y además el traductor filtraba/convertía mal lo
soltado. Arreglado en 1.6.4 (5 commits, uno es la espada), 1.5.2 (4) y 1.2.5 (4); probado en xemu contra
1.20.1 y 1.6.4. Falta probarlo en la Xbox real.
