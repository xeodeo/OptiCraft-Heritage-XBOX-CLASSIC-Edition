# 173 — Mano secundaria (offhand) 1.16.5 en la 1.5.2 Xbox (07-12-2026)

Pedido del usuario: "añade la mano secundaria ya que estamos con sus funciones".
Solo 1.5.2 (wt-xbox-igualada, xbox-igualada-0612), detrás de NewFeatures; luego PS2 (wt-152-ps2) por paridad.

## Ballesta (aclaración)
YA está (c6752a44): ItemCrossbow, en la pestaña Combate del creativo, receta
palo-hierro-palo / cuerda-gancho-cuerda / palo. Encantamientos carga rápida, multidisparo, perforación.
Falta: cargar cohetes (no hay fuegos artificiales en 1.5.2).

## Qué hace falta (referencia: Mojang 1.16.5 PlayerInventory.offhand, LivingEntity.getItemInHand(Hand))
1. Inventario: un slot más (offhand[1]) en InventoryPlayer; guardado NBT "Slot" 150 como Java 1.16.5
   (mundos viejos sin él = vacío). Ojo tamaño de getSizeInventory y contenedores que lo recorren.
2. Contenedor del jugador (ContainerPlayer): slot visible en la pantalla de inventario,
   interfaz Java y Legacy (legacyUI). Creativo NO se toca.
3. Botón: cambiar mano (F en Java) -> en mando, p. ej. cruceta abajo o clic stick (decidir según mapa de botones libre).
4. Uso: si la principal no hace nada con clic derecho, prueba la secundaria (antorcha/bloque/comida/arco/escudo después).
5. Render: primera persona (brazo izquierdo con el objeto) y tercera persona (ModelBiped brazo izquierdo).
   HUD: hueco a la izquierda de la barra rápida.
6. Multijugador: el servidor 1.5.2 no lo conoce -> en MP se oculta/deshabilita (solo local).
7. Totem/escudo NO existen aún: solo la estructura, que luego los acepte.

## Orden
Fase 1: slot + NBT + contenedor + HUD + intercambio (jugable sin render de mano).
Fase 2: usar con la secundaria (colocar bloque/antorcha, comer, arco).
Fase 3: render primera/tercera persona.
Medir fps tras cada fase (referencia 60 fps 1.5.2).
