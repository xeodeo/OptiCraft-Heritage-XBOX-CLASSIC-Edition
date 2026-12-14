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

// Push Packet50PreChunk (when groundUp) + zlib-compressed Packet51MapChunk.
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
