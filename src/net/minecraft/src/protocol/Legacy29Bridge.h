#pragma once

// Temporary stateless bridge translating between legacy protocol-29 wire frames
// (still emitted/consumed by the 6 existing protocol adapters during Phase A)
// and native Java 1.5.2 (protocol 61) Packet objects.
// Removed in Phase B once each adapter emits protocol 61 directly.

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

class Packet;

namespace protocol
{

// Translates one protocol-29 S->C frame into one (or more) native protocol-61
// Packet objects and appends them to `out`.
void decodeNative29ToPackets61(uint8_t id29, const uint8_t *payload29, std::size_t len29,
                               std::deque<std::unique_ptr<Packet>> &out);

// Decodes one already-protocol-61 S->C wire frame directly into a native Packet
// (used by adapters emitting 1.5.2-native packets like ItemFrame Packet23 type 71,
// Minecart subtypes 3..5, and protocol-61 Packet40EntityMetadata).
void decodeWire61ToPackets(uint8_t id61, const uint8_t *payload61, std::size_t len61,
                           std::deque<std::unique_ptr<Packet>> &out);

// Translates one native protocol-61 C->S Packet into a protocol-29 wire frame
// (id29 + payload29) for legacy adapters. Returns false for 61-only packets
// that protocol-29 adapters should ignore (e.g. Packet204ClientInfo).
// Items the server version (targetProto) does not have go out as an empty slot.
bool encodePacket61ToWire29(Packet *packet, uint8_t &outId29, std::vector<uint8_t> &outPayload29,
                            int targetProto);

// Convenience overload writing `[id29][payload29]` into a single byte vector.
bool encodePacket61ToWire29Bytes(Packet *packet, std::vector<uint8_t> &outWire29, int targetProto);

} // namespace protocol
