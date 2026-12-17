# 212 INFORME: caballos con los traductores (1.6.4)

Rama `port164` (wt-164). Sin push, sin FTP.

## Commits
- `ac352852` 1.12.2 (Translator340), con la base común:
  - `Packet::hasHorseWire` y `clientDrivesVehicle`.
  - Paquetes 19/27/39/100 con los campos de caballo.
  - El caballo montado se simula en el cliente (en Xbox, cada tick).
  - Correa: el nudo con floor como Java.
- `8a9e1e5f` 1.13 a 26.3 (ModernJavaAdapter):
  - Entidades y metadatos.
  - Armadura y silla por equipamiento.
  - Correa (set_entity_link; holder 0 = desatar) y nudo (77).
  - Ventana del caballo (open_horse_window y "EntityHorse" en 1.13).
  - Atributos.
  - Salto e inventario por entity_action.
  - steer_vehicle o player_input, y move_vehicle.
  - Ids por versión sacados de minecraft-data y de los reports 26.x.
- Objetos de 1.6.4 en 1.13+, tabla nueva `ModernItems164` (`scripts/proto/gen_items164.py`):
  - Se mapean silla, armaduras, correa, etiqueta, heno, alfombras, arcilla endurecida y teñida, bloque de carbón y huevos de caballo, burro, mula, zombi y esqueleto.
  - Funciona en los dos sentidos.
  - Los .ocproto del pak se hicieron para la 1.5.2 y bajaban la correa a hilo, la etiqueta a papel y las armaduras a lingotes o diamante.
  - El pak no se toca.

## Probado (xemu, servidores propios en 25590 y 25592)
- 1.12.2 (Paper):
  - Se ven caballo (armadura de diamante, silla y manchas), burro con cofres, mula, llama como mula, caballo zombi y esqueleto.
  - Montar, correr unos 10 bloques/s (el servidor sigue la posición) y salto cargado: bien.
  - Y abre el inventario: "Caballo" con silla y armadura; "Burro" con 15 huecos y los objetos del servidor (5 diamantes, 3 manzanas).
  - Correa: con el jugador y atada a la valla, con nudo visible y la cuerda dibujada como correa.
  - 55 a 87 fps; entre 29,8 y 41 MB libres.
- 1.20.1 (vanilla):
  - Se ven los 6 tipos y el potro.
  - Armadura de diamante y silla visibles.
  - Montar, mover y salto: bien (el servidor sigue la posición).
  - Inventario del caballo (silla y armadura) y del burro (cofre con objetos).
  - Correa: con el jugador, desatar y atar a la valla (nudo) funcionan.
  - Correa, etiqueta, 3 armaduras, silla, heno, alfombra y arcilla azul salen con su icono de 1.6.4. Antes la correa salía como hilo, que es lo que vio el usuario.
  - 46 a 60 fps (selva, mundo normal); entre 17,7 y 32,9 MB libres.
- En el log de las sesiones no hay líneas nan, [X87] ni [E] (solo el corte al parar el servidor).

## Pendiente
- **1.8.9 (Translator189) y PreFlatteningAdapter (1.7 y 1.9 a 1.12.1):** sin caballos todavía; siguen como antes. Los objetos 417 a 421, 159 y 170 a 173 ya pasan tal cual en esas versiones (PreFlatteningMappings).
- **Huevos con EntityTag (1.11 y 1.12):** sin mapear.
- **Teclas en creativo:** la vuelta de objetos ya existía, pero es aproximada.
- **Corte de conexión sin repetir:** en 1.20.1 hubo un "Timed out" con la pantalla congelada justo después de usar la correa dos veces seguidas. En la sesión siguiente no se repitió, tras arreglar el desatar (holder 0 a -1). Hay que vigilarlo en la consola real.
- **Claves de chat sin traducir** (por ejemplo `commands.teleport.success...` o `entity.minecraft.horse`): no se ha hecho. Buscar en el .lang desde el hilo de red no es seguro (StringTranslate se recarga en el hilo principal). Además, las claves 1.13+ casi no existen en el .lang de 1.6.4. La forma segura sería pasar el JSON al hilo principal en handleChat.
- **Sin compilar las versiones release:** no se compilaron con `bx164.ps1`. El árbol wt-164 tenía cambios a medias de otro agente (FoodStats.cpp no compila: GameRules sin definir). La prueba se compiló en un worktree aparte (preset exp, ya borrado).
- **Restos:**
  - `autoconnect.txt` ha vuelto a 25574 78.
  - Quedan las copias de servidor `servidor-212-1.12.2` y `servidor-212-1.20.1`. Están paradas y se pueden borrar.
