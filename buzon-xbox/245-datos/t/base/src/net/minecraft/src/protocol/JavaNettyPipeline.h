#pragma once

// Clean-room Netty TCP framing, zlib compression/gzip helpers, and native
// Packet50/51/Packet::readPacket synthesis shared across Netty Java adapters.

#include <cstdint>
#include <deque>
#include <istream>
#include <memory>
#include <ostream>
#include <vector>

class Packet;

namespace protocol
{

// Reads one Netty frame (`VarInt len + optional threshold compression`) into
// packetIdOut + payloadOut. Returns false cleanly at start-of-frame EOF, and
// throws std::runtime_error on mid-frame truncation or compression corruption.
bool readNettyFrame(std::istream &is, int compressionThreshold,
                    uint32_t &packetIdOut, std::vector<uint8_t> &payloadOut);

// Encodes and writes one Netty frame (prefixing VarInt length and applying zlib
// when compressionThreshold >= 0 and uncompressed length >= threshold).
bool writeNettyFrame(std::ostream &os, int compressionThreshold,
                     uint32_t packetId, const uint8_t *payload, std::size_t len,
                     bool flushNow = false);

bool zlibCompressRaw(const uint8_t *in, std::size_t len, std::vector<uint8_t> &out);
bool zlibDecompressRaw(const uint8_t *in, std::size_t len, std::size_t expectedSize,
                       std::vector<uint8_t> &out);
bool rawDeflateCompress(const uint8_t *in, std::size_t len, std::vector<uint8_t> &out);
bool rawDeflateDecompress(const uint8_t *in, std::size_t len, std::vector<uint8_t> &out);
bool gzipCompressRaw(const uint8_t *in, std::size_t len, std::vector<uint8_t> &out);
bool gzipDecompressRaw(const uint8_t *in, std::size_t len, std::vector<uint8_t> &out);

// Decode a synthesized protocol-29 wire packet (nativeId + payload) into a Packet.
std::unique_ptr<Packet> decodeNativePacket(uint8_t nativeId,
                                           const uint8_t *payload, std::size_t len);

// Decode a native Java 1.5.2 (protocol 61) S->C wire frame directly into a Packet.
void decodeWire61Packet(uint8_t id61, const uint8_t *payload61, std::size_t len61,
                        std::deque<std::unique_ptr<Packet>> &out);

// Serialize a native Java 1.5.2 (protocol 61) C->S Packet into (id61, payload61).
bool encodePacket61ToWire61(Packet *packet, uint8_t &outId61,
                            std::vector<uint8_t> &outPayload61);

// Convenience overload writing `[id61][payload61]` into a single byte vector.
bool encodePacket61ToWire61Bytes(Packet *packet, std::vector<uint8_t> &outWire61);

// Push a decoded protocol-61 Packet51MapChunk directly via setDecoded() (zero zlib round-trip).
// Synthesizes one empty air section when groundUp && primaryMask == 0 so protocol 61 does not
// interpret an all-air column as an unload.
void enqueueChunkColumn61(std::deque<std::unique_ptr<Packet>> &pending,
                          int32_t cx, int32_t cz, bool groundUp,
                          uint16_t primaryMask, uint16_t addMask,
                          const std::vector<uint8_t> &rawBlocksLightAdd,
                          const uint8_t *biomes256);

// Push a protocol-61 chunk column unload (Packet51MapChunk with includeInitialize=true, primaryMask=0).
void enqueueChunkUnload61(std::deque<std::unique_ptr<Packet>> &pending,
                          int32_t cx, int32_t cz);

// Legacy protocol-29 helper (removed once remaining adapters migrate to enqueueChunkColumn61).
void enqueueNativeChunkColumn(std::deque<std::unique_ptr<Packet>> &pending,
                              int32_t cx, int32_t cz, bool groundUp,
                              uint16_t primaryMask, uint16_t addMask,
                              const std::vector<uint8_t> &rawBlocksLightAdd,
                              const uint8_t *biomes256);

// Native Item registry hooks used by PreFlattening / Modern / Bedrock adapters
// (safe to leave null in unit tests).
bool nativeBlockExistsSafe(int blockId);
bool nativeItemExistsSafe(int16_t nativeId);
bool nativeItemWantsNbtSafe(int16_t nativeId);

} // namespace protocol
