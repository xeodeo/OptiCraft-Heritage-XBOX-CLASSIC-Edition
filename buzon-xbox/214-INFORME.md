# 214 INFORME: caballos con los traductores que faltaban (1.6.4)

Rama `port164` (wt-164), sobre ad64cb1c. Sin push, sin FTP.

## Commits
- `0a8e6493` 1.8.9 (Translator189, proto 47), `horseWire()=1`: el servidor mueve la montura.
  - Caballo (mob 100) con los metadatos de 1.6.4 (nombre 2/3 → 10/11, edad byte → int).
  - Atributos del caballo (0x20 → Packet44).
  - Correa: attach con el byte de correa y nudo de valla (objeto 77).
  - Ventana EntityHorse → Packet100 tipo 11.
  - Acciones 6/7 (salto cargado con fuerza, inventario) y Packet27 → Steer Vehicle.
- `a3e6b971` 1.7 y 1.9–1.12.1 (PreFlatteningAdapter):
  - Metadatos de caballo para 1.7, 1.9, 1.10 y 1.11+ (ids separados; la llama sale como mula).
  - Entity status, attach/set passengers con correa, nudo, atributos y ventana del caballo.
  - 1.9+ lo conduce el cliente (`horseWire 2`):
    - se siguen las posiciones de entidades (rel move, teleport, head look);
    - Vehicle Move de ida y vuelta;
    - Steer Vehicle.
  - Arreglos que ya estaban mal antes:
    - acción 5 se convertía en agacharse;
    - ids de paquete de 1.9.4–1.12.1 (teleport, collect, properties, vehicle move, steer), sacados de minecraft-data;
    - en 1.11+ burro, mula, caballos zombi/esqueleto y variantes de zombi/esqueleto (ids < 69) pasaban crudos y no se veían;
    - 1.7 Use Entity mandaba también el eid del jugador: el servidor te echaba al primer clic sobre cualquier entidad ("4 bytes extra whilst reading packet 2").

Compila xbox-release y xbox-release-exp (exit 0).

## Probado en xemu propio con servidores propios
| Versión | Puerto | Resultado |
|---|---|---|
| 1.8.9 | 25592 | 6 tipos visibles (armadura, cofres, potro), montar, cabalgar, salto cargado, inventario caballo y burro con objetos, bajarse, correa a jugador y a valla con nudo. 68–81 fps, ~29 MB libres. |
| 1.11.2 | 25594 | 6 tipos + llama-como-mula visibles. Montar, cabalgar, salto, inventario, burro con cofre, correa a jugador y a valla, caballo atado sigue al jugador. 62–72 fps. |
| 1.10.2 | 25596 | 6 tipos visibles, montar, cabalgar, salto, inventario con armadura. |
| 1.7.10 | 25598 | Tipos visibles y moviéndose, montar, cabalgar (~39 bloques), salto, inventario con armadura de oro, correa. |

En el log no hay nan, X87 ni [E] (solo el cierre de red al apagar).

## Pendiente / observado
- Chat sin traducir: `commands.summon.success` sale tal cual. Ya venía del 212.
- En 1.10/1.11 el cielo sale negro aunque sea mediodía (`time set 6000`). En 1.7 y 1.8 sale azul. No lo he investigado; parece del ciclo de tiempo de ese adaptador, no de los caballos.
- Sin probar: 1.9.x, 1.12 y 1.12.1. Comparten el código de 1.10/1.11, pero sus ids de paquete se tocaron (sacados de minecraft-data).
- Huevos con EntityTag: no probado.
- Carpetas `servidor-214-1.8.9`, `-1.11.2`, `-1.10.2` y `-1.7.10` se quedan (apagadas), igual que `servidor-212-*`; se pueden borrar.
- autoconnect.txt devuelto a `10.0.2.2 25574 78`. BUILD.lock borrado. No se tocó el servidor del usuario (:25574).
