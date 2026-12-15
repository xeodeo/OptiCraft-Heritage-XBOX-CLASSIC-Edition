#pragma once

#include "Packet.h"
#include <vector>

class NetHandler;

// net.minecraft.src.Packet51MapChunk (Minecraft 1.2.5)
class Packet51MapChunk : public Packet
{
public:
    Packet51MapChunk();

    void readPacketData(std::istream &is) override;
    void writePacketData(std::ostream &os) override;
    void processPacket(NetHandler &nethandler) override;
    int_t getPacketSize() override;

    bool ensureDecompressed();
    std::vector<byte_t> takeCompressedData();
    // Deflates chunkData into the compressed buffer when only the decoded form exists
    // (setDecoded). The PS2 deferred chunk cache only stores compressed columns.
    bool ensureCompressed();
    // Protocol translators hand over an already decoded column (native
    // plane-major layout); no zlib round trip, the buffer is moved in.
    // addMask carries optional 12-bit MSB nibble planes (bits 8..11 for block IDs >= 256).
    void setDecoded(int_t x, int_t z, bool initialize, int_t primaryMask, std::vector<byte_t> &&data, int_t addMask = 0);

    int_t xCh = 0;
    int_t zCh = 0;
    int_t yChMin = 0;
    int_t yChMax = 0;
    bool includeInitialize = false;
    std::vector<byte_t> chunkData;

private:
    std::size_t expectedInflatedSize() const;

    int_t tempLength = 0;
    int_t field_48178_h = 0;
    std::vector<byte_t> compressedChunk;
};
