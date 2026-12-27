#pragma once
#include <vector>
#include <cstdint>
#include <string>
// Paquete de mentira: guarda la trama nativa que el adaptador entrega.
class Packet { public: int id=0; std::vector<uint8_t> data; virtual ~Packet()=default; int getPacketId() const {return id;} };
