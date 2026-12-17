# 213 — Auditoría 1.6.4, tanda 2 y menores (subagente Claude, 17-12)

Árbol `wt-164`, rama `port164`. Sin push ni FTP. Las dos builds (normal y exp) compilan con exit 0 y las XBE quedaron
en el ClassicXboxLoader (lo hace el preset).

## Commits
- `35143806` **Los mobs eligen objetivo con `followRange`** (punto 12):
  - Zombi 40 + bonus aleatorio (de media unos 70), el resto 16-32.
  - Se usa para buscar el objetivo y para decidir hasta dónde lo siguen.
  - Al jugador lo buscan en la caja de 1.6.4 (alcance, 4 de alto, alcance), no en la esfera de 1.5.2.
  - Las mascotas solo perdonan a las mascotas del mismo dueño.
  - "Me han pegado" (`HurtByTarget`) como en 1.6.4: un cambio de objetivo por golpe nuevo y no van a por jugadores en
    creativo. Al pedir ayuda usan `followRange` y 10 bloques de alto, y no llaman a los del mismo equipo que el atacante.
- `992c065e` **Lobo domado** (punto 13): no ataca creepers, ghasts, lobos del mismo dueño, caballos domados ni
  jugadores a los que el dueño no puede pegar (equipos y regla PvP). Reacciona una vez por cada golpe nuevo del dueño.
- `404ce0db` **Tooltip "+N de daño de ataque"** (punto 9): una línea en blanco y luego los modificadores en azul o rojo.
  Ejemplo: "+7 Daño de ataque" en la espada de diamante. Sale en las dos interfaces, porque leen la misma lista. No hacen
  falta claves nuevas: `attribute.modifier.*` y `attribute.name.*` ya están en los 152 idiomas.
- `a4c860b9` **`/kill`** (punto 19): mata con `Float.MAX` y contesta con `commands.kill.success`, traducido. Ya no sale el
  texto fijo en inglés.
- `b58b425f` **Menores:**
  - Punto 2: el mechero se gasta al encender TNT.
  - Punto 3: el marco del portal del End da 15 al comparador si tiene ojo.
  - Punto 5: la cama deja reaparecer con alfombra, nieve fina o hierba alta alrededor.
  - Punto 4 (solo una parte): el botón central sobre la cabeza del pistón da el pistón, o el pegajoso.
  - Punto 10: el cubo rompe y suelta la planta donde echa el líquido, y el "fizz" del Nether suena en el bloque.
  - Punto 11: el huevo de generación funciona apuntando al agua (calamares).
  - Punto 15: con `mobGriefing=false` el lepisma vuelve a dejar piedra, adoquín o ladrillo, en vez de romper el bloque.
  - Punto 14: se ven los corazones (estado 18) que manda un servidor 1.6.4 al dar de comer a un animal.

## Medida en xemu (punto 12)
Build de prueba con un arnés temporal, que ya está quitado y no se commiteó. Mundo plano, de noche, en Normal. El
jugador está quieto, con Resistencia V. Se sacan 40 zombis a 22-34 bloques. Solo cuenta la CPU: xemu no simula la GPU.

| | Regla vieja (16 bloques) | Regla 1.6.4 (followRange) |
|---|---|---|
| Zombis persiguiendo | 18 de 40 | 40 de 40 |
| fps | 55-75 (mayoría ~70) | **32-39** (picos de 43-57) |
| Tiempo de entidades por frame | 3,5-4,5 ms | 13-15 ms |
| Coste de buscar objetivo | 0,13-0,3 ms por tick | casi 0 (ya tienen objetivo) |

- **La búsqueda no es lo que cuesta.** Gracias a recorrer solo `playerEntities` sale barata. Lo que cuesta es que
  ahora persiguen muchos más zombis a la vez: caminos largos (alcance 70-106, con picos de 18-23 ms por camino, que ya
  existían por `PathNavigate`) y el montón de zombis empujándose alrededor del jugador.
- Es lo que hace Java 1.6.4: de noche vienen zombis desde 40-100 bloques. El caso medido es extremo (40 juntos). Con
  spawns normales serán menos, pero **en la consola real de noche puede bajar de 60 fps** cuando haya muchos.
- Lo dejo fiel a Java. Si en la consola se nota, la salida es una guarda solo para Xbox que limite el alcance (por
  ejemplo, a 32) o el número de zombis que buscan camino a la vez. **Lo tiene que decidir el usuario.**

## Lo que NO hice y por qué
- **Punto 4, la otra mitad** (en creativo, romper la cabeza del pistón se lleva la base): el motor del port **nunca
  llama** a `Block::onBlockHarvested`. Las versiones de cama, puerta y calavera también están muertas. Conectarlo
  activaría a la vez código que nunca se ha probado. Mejor en una tanda aparte.
- **Punto 21** (marco y cuadro en creativo): ya estaba hecho en `EntityHanging::attackEntityFrom`, que no suelta nada
  en creativo. Solo falta quitar la marca del mapa del marco, que en el port no existe.
- **Punto 20** (estadísticas de daño ×10 con decimal): hay que cambiar el tipo de estadística y su pantalla, y cambia
  los números de partidas ya guardadas. No es "seguro".
- **Puntos 1 (lava) y 6 (redstone)**: el informe pide medirlos antes en la consola (Nether y circuitos).
- **Punto 23** (barca y vagoneta): es la tanda 3, como se pidió.
- **`/kill` y estadísticas:** con `Float.MAX`, "Daño recibido" suma 2^31 y la cifra se desborda. Java 1.6.4 hace lo mismo.
- **Corazones en un solo jugador o LAN propia:** el servidor del port no manda el estado 18 al cliente. Solo se ha
  añadido el lado del cliente, para servidores 1.6.4 vanilla. Así no salen corazones dobles en un solo jugador.

## Qué tiene que probar el usuario (consola, 1.6.4)
1. **Zombis de noche:** que te vean y vengan desde lejos (más de 16 bloques) y, sobre todo, **los fps con muchos
   zombis**. Comparar con la referencia de 60. Si baja mucho, decir cuánto y se pone la guarda.
2. **Lobo domado:** pegar a un creeper y que el lobo no vaya. Pegar a un zombi y que sí vaya. Pegar a tu propio caballo
   domado o a otro lobo tuyo y que no lo ataque.
3. **Tooltip:** pasar el cursor sobre espadas y herramientas en las dos interfaces. Debe salir, por ejemplo, "+7 Daño de
   ataque" en azul debajo de una línea en blanco. Mirar que no se descuadre el recuadro del tooltip Legacy.
4. **`/kill`** en un mundo con trucos: debe salir "¡Ay! Eso ha debido de doler", en español.
5. **Menores:**
   - El mechero se gasta con TNT.
   - Comparador junto a un marco del End con ojo.
   - Cama rodeada de alfombras: debe dejarte reaparecer.
   - Botón central (o el "elegir bloque" del mando) sobre la cabeza de un pistón extendido.
   - Agua sobre hierba alta: sale la semilla.
   - Huevo de calamar apuntando al agua.
   - `/gamerule mobGriefing false` y pegar a un lepisma.
   - En un servidor 1.6.4, dar trigo a una vaca: deben salir corazones.

## Estado al acabar
- Arnés de prueba quitado; `bin/xbox-autotest/iso` dejado como estaba (`autoconnect.txt` repuesto).
  La ISO de `xbox-autotest` es todavía la del arnés. Es solo de pruebas y no se despliega.
- xemu (solo mi instancia) cerrado. `BUILD.lock` quitado. No he tocado los servidores del usuario.
