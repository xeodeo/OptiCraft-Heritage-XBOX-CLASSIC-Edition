#pragma once

// The play state of Java 1.7.10: 65 packets from the server (PlayIn17.cpp) and 24 from the
// client (PlayOut17.cpp), one function each way.

#include <cstddef>
#include <cstdint>
#include <memory>

class Packet;

namespace protocol
{
struct ByteWriter;

namespace java17
{

// Null when the packet carries nothing this client keeps. Throws on malformed packets.
std::unique_ptr<Packet> readPlay(uint32_t id, const uint8_t *data, std::size_t len);

// False when Java 1.7.10 has no packet for it, and nothing must be sent.
bool writePlay(Packet &packet, uint32_t &id, ByteWriter &body);

} // namespace java17
} // namespace protocol
