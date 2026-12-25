# 230 — Idea para después: jugar online con amigos (25-12-2026)

Pedido del usuario: "un LAN falso con amigos: detectar amigos en línea, añadirlos, invitarlos a jugar". Anotado para
cuando se haga lo online. Nada empezado.

## Camino 1: System Link + XLink Kai (lo más rápido)
- **System Link** = multijugador por red local de la Xbox clásica. Una Xbox abre su mundo y las demás lo ven en una
  lista "Partidas en la red local" (descubrimiento por broadcast UDP con WinSockX), sin IPs ni servidor en el PC.
- **XLink Kai** (gratis, en un PC o router de cada jugador) tunela el System Link por internet: los amigos parecen
  estar en la misma LAN. Ya trae lista de amigos, quién está en línea, salas y chat.
- Lo que nos toca: que una Xbox haga de **servidor de Minecraft** (servidor integrado, como el "Abrir en LAN" de
  Java) y el descubrimiento LAN. Referencia del descubrimiento: System Link de OpenJKDF2ogx (licencia permisiva),
  ver buzon 229.
- Riesgo principal: que la Xbox que hospeda aguante servidor + cliente sin perder fps (733 MHz, 64 MB). Medir antes.

## Camino 2: sistema de amigos propio dentro del juego
- Servidor pequeño nuestro (VPS barato, 24 h): registro por nombre, lista de amigos, estado en línea/jugando,
  invitaciones que salen como aviso en pantalla, y relé (puente) cuando el NAT no deja conectar directo.
- Menús nuevos en el juego (Java y Legacy UI): amigos, añadir, invitar, aceptar.
- Más trabajo y coste mensual del servidor.
- Insignia (Xbox Live revivido) NO sirve: solo juegos oficiales registrados.

## Orden propuesto
1. Servidor integrado en la Xbox + descubrimiento LAN (System Link). Sirve en casa y por Kai con amigos.
2. Si gusta: amigos/invitaciones propios.
Antes de empezar: estudio de coste (memoria y fps del servidor integrado en la consola).
