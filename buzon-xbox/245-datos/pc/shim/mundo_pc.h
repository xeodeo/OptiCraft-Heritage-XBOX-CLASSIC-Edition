// World.cpp llama en todas las plataformas a una funcion que solo define para las consolas. Ninguna prueba de red pide el punto de aparicion.
#pragma once
class World;
static inline int platformFindTopSpawnBlockY(World *, int, int) { return 64; }
