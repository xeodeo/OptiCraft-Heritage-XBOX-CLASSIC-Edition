#include "protocol/JavaNettyPipeline.h"

#include "Block.h"
#include "Item.h"
#include "Packet.h"
#include "Packet51MapChunk.h"
#include "platform/PlatformConfig.h"
#include "protocol/Legacy29Bridge.h"
#include "protocol/PreFlatteningMappings.h"
#include "protocol/WireCodec.h"

#include <cstring>
#include <sstream>
#include <stdexcept>
#include <zlib.h>
#include "platform/NetCodeSection.h"
#if PLATFORM_XBOX
// Code from here on goes to the OCPROTO section, freed outside multiplayer
// (platform/NetCodeSection.h, buzon 244). After the includes on purpose: inline
// functions of shared headers must stay in .text.
#pragma code_seg("OCPROTO")
#endif

namespace protocol
{
namespace
{

// Console RAM guard: erluza's desktop caps (8/16 MiB) can exhaust 64 MB Xbox or 32 MB PS2 heap.
#if PLATFORM_PS2
constexpr std::size_t kMaxNettyFrameBytes = 1u * 1024u * 1024u;
constexpr std::size_t kMaxUncompressedBytes = 2u * 1024u * 1024u;
#elif PLATFORM_XBOX || PLATFORM_WII || defined(CTR_PLATFORM)
constexpr std::size_t kMaxNettyFrameBytes = 2u * 1024u * 1024u;
constexpr std::size_t kMaxUncompressedBytes = 4u * 1024u * 1024u;
#else
constexpr std::size_t kMaxNettyFrameBytes = 8u * 1024u * 1024u;
constexpr std::size_t kMaxUncompressedBytes = 16u * 1024u * 1024u;
#endif

bool encodePacketToStream(std::ostream &os, const std::vector<uint8_t> &frameBytes)
{
	os.write(reinterpret_cast<const char *>(frameBytes.data()),
	         static_cast<std::streamsize>(frameBytes.size()));
	return os.good();
}

} // namespace

bool readNettyFrame(std::istream &is, int compressionThreshold,
                    uint32_t &packetIdOut, std::vector<uint8_t> &payloadOut)
{
	for (;;)
	{
		// Clean EOF at packet boundary: return false so NetworkManager ends cleanly.
		if (is.peek() == std::char_traits<char>::eof())
			return false;

		int32_t frameLenSigned = 0;
		if (!readStreamVarInt(is, frameLenSigned))
			throw std::runtime_error("Truncated Netty frame length VarInt");
		if (frameLenSigned <= 0 || static_cast<std::size_t>(frameLenSigned) > kMaxNettyFrameBytes)
			throw std::runtime_error("Bad Netty frame length: " + std::to_string(frameLenSigned));

		std::vector<uint8_t> raw(static_cast<std::size_t>(frameLenSigned));
		if (!readExact(is, raw.data(), raw.size()))
			throw std::runtime_error("Truncated Netty frame payload (" + std::to_string(frameLenSigned) + " bytes)");

		ByteCursor c(raw.data(), raw.size());
		std::vector<uint8_t> unpacked;
		const uint8_t *bodyPtr = raw.data();
		std::size_t bodyLen = raw.size();

		if (compressionThreshold >= 0)
		{
			const int32_t uncompLen = c.varint();
			if (!c.ok || uncompLen < 0 ||
			    static_cast<std::size_t>(uncompLen) > kMaxUncompressedBytes)
				throw std::runtime_error("Bad Netty compression header");
			if (uncompLen > 0)
			{
				if (!zlibDecompressRaw(c.p, c.left, static_cast<std::size_t>(uncompLen), unpacked))
					throw std::runtime_error("Bad Netty compressed payload");
				bodyPtr = unpacked.data();
				bodyLen = unpacked.size();
			}
			else
			{
				bodyPtr = c.p;
				bodyLen = c.left;
			}
		}

		// Ignore empty keep-safe frames (e.g. DataLength=0 with 0 body bytes) rather than
		// dropping the connection on a no-op proxy/bundle flush.
		if (bodyLen == 0)
			continue;

		ByteCursor bodyCursor(bodyPtr, bodyLen);
		const int32_t idSigned = bodyCursor.varint();
		if (!bodyCursor.ok || idSigned < 0)
		{
			static const char kHex[] = "0123456789abcdef";
			std::string hex;
			const std::size_t show = std::min<std::size_t>(bodyLen, 8u);
			for (std::size_t i = 0; i < show; ++i)
			{
				if (i > 0) hex.push_back(' ');
				hex.push_back(kHex[(bodyPtr[i] >> 4) & 0xFu]);
				hex.push_back(kHex[bodyPtr[i] & 0xFu]);
			}
			throw std::runtime_error(
			    "Bad Netty packet id=" + std::to_string(idSigned) +
			    " len=" + std::to_string(bodyLen) +
			    " t=" + std::to_string(compressionThreshold) +
			    " [" + hex + "]");
		}
		packetIdOut = static_cast<uint32_t>(idSigned);
		payloadOut.assign(bodyCursor.p, bodyCursor.p + bodyCursor.left);
		return true;
	}
}

bool writeNettyFrame(std::ostream &os, int compressionThreshold,
                     uint32_t packetId, const uint8_t *payload, std::size_t len,
                     bool flushNow)
{
	ByteWriter inner;
	inner.reserve(len + 8);
	inner.varint(static_cast<int32_t>(packetId));
	inner.bytes(payload, len);

	ByteWriter frame;
	if (compressionThreshold >= 0)
	{
		if (static_cast<int>(inner.buf.size()) >= compressionThreshold)
		{
			std::vector<uint8_t> comp;
			if (!zlibCompressRaw(inner.buf.data(), inner.buf.size(), comp))
				return false;
			ByteWriter body;
			body.varint(static_cast<int32_t>(inner.buf.size()));
			body.bytes(comp);
			frame.varint(static_cast<int32_t>(body.buf.size()));
			frame.bytes(body.buf);
		}
		else
		{
			ByteWriter body;
			body.varint(0);
			body.bytes(inner.buf);
			frame.varint(static_cast<int32_t>(body.buf.size()));
			frame.bytes(body.buf);
		}
	}
	else
	{
		frame.varint(static_cast<int32_t>(inner.buf.size()));
		frame.bytes(inner.buf);
	}

	if (!encodePacketToStream(os, frame.buf))
		return false;
	if (flushNow)
		os.flush();
	return os.good();
}

bool zlibCompressRaw(const uint8_t *in, std::size_t len, std::vector<uint8_t> &out)
{
	uLongf dstLen = compressBound(static_cast<uLong>(len));
	out.resize(static_cast<std::size_t>(dstLen));
	if (compress2(out.data(), &dstLen, in, static_cast<uLong>(len), Z_DEFAULT_COMPRESSION) != Z_OK)
	{
		out.clear();
		return false;
	}
	out.resize(static_cast<std::size_t>(dstLen));
	return true;
}

bool zlibDecompressRaw(const uint8_t *in, std::size_t len, std::size_t expectedSize,
                       std::vector<uint8_t> &out)
{
	if (expectedSize > 0)
	{
		out.resize(expectedSize);
		uLongf dstLen = static_cast<uLongf>(expectedSize);
		if (uncompress(out.data(), &dstLen, in, static_cast<uLong>(len)) != Z_OK)
		{
			out.clear();
			return false;
		}
		out.resize(static_cast<std::size_t>(dstLen));
		return true;
	}

	// Streaming inflate when uncompressed length is not known upfront (e.g. 1.7 / PreAnvil)
	z_stream zs{};
	if (inflateInit(&zs) != Z_OK)
		return false;
	zs.next_in = const_cast<Bytef *>(reinterpret_cast<const Bytef *>(in));
	zs.avail_in = static_cast<uInt>(len);
	out.clear();
	uint8_t chunk[8192];
	int ret = Z_OK;
	while (ret == Z_OK)
	{
		zs.next_out = chunk;
		zs.avail_out = sizeof(chunk);
		ret = inflate(&zs, Z_NO_FLUSH);
		const std::size_t produced = sizeof(chunk) - zs.avail_out;
		if (produced > 0)
		{
			if (out.size() + produced > kMaxUncompressedBytes)
			{
				inflateEnd(&zs);
				out.clear();
				return false;
			}
			out.insert(out.end(), chunk, chunk + produced);
		}
	}
	inflateEnd(&zs);
	if (ret != Z_STREAM_END)
	{
		out.clear();
		return false;
	}
	return true;
}

bool rawDeflateCompress(const uint8_t *in, std::size_t len, std::vector<uint8_t> &out)
{
	z_stream zs{};
	if (deflateInit2(&zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) != Z_OK)
		return false;
	zs.next_in = const_cast<Bytef *>(reinterpret_cast<const Bytef *>(in));
	zs.avail_in = static_cast<uInt>(len);
	out.resize(len + 64u);
	zs.next_out = out.data();
	zs.avail_out = static_cast<uInt>(out.size());
	const int ret = deflate(&zs, Z_FINISH);
	const std::size_t written = out.size() - zs.avail_out;
	deflateEnd(&zs);
	if (ret != Z_STREAM_END)
	{
		out.clear();
		return false;
	}
	out.resize(written);
	return true;
}

bool rawDeflateDecompress(const uint8_t *in, std::size_t len, std::vector<uint8_t> &out)
{
	z_stream zs{};
	if (inflateInit2(&zs, -15) != Z_OK)
		return false;
	zs.next_in = const_cast<Bytef *>(reinterpret_cast<const Bytef *>(in));
	zs.avail_in = static_cast<uInt>(len);
	out.clear();
	uint8_t chunk[8192];
	int ret = Z_OK;
	while (ret == Z_OK)
	{
		zs.next_out = chunk;
		zs.avail_out = sizeof(chunk);
		ret = inflate(&zs, Z_NO_FLUSH);
		const std::size_t got = sizeof(chunk) - zs.avail_out;
		if (got > 0)
		{
			if (out.size() + got > kMaxUncompressedBytes)
			{
				inflateEnd(&zs);
				out.clear();
				return false;
			}
			out.insert(out.end(), chunk, chunk + got);
		}
	}
	inflateEnd(&zs);
	if (ret != Z_STREAM_END)
	{
		out.clear();
		return false;
	}
	return true;
}

bool gzipCompressRaw(const uint8_t *in, std::size_t len, std::vector<uint8_t> &out)
{
	z_stream zs{};
	if (deflateInit2(&zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 15 + 16, 8, Z_DEFAULT_STRATEGY) != Z_OK)
		return false;
	zs.next_in = const_cast<Bytef *>(reinterpret_cast<const Bytef *>(in));
	zs.avail_in = static_cast<uInt>(len);
	out.resize(len + 64);
	zs.next_out = out.data();
	zs.avail_out = static_cast<uInt>(out.size());
	const int ret = deflate(&zs, Z_FINISH);
	const std::size_t written = out.size() - zs.avail_out;
	deflateEnd(&zs);
	if (ret != Z_STREAM_END)
	{
		out.clear();
		return false;
	}
	out.resize(written);
	return true;
}

bool gzipDecompressRaw(const uint8_t *in, std::size_t len, std::vector<uint8_t> &out)
{
	z_stream zs{};
	if (inflateInit2(&zs, 15 + 16) != Z_OK)
		return false;
	zs.next_in = const_cast<Bytef *>(reinterpret_cast<const Bytef *>(in));
	zs.avail_in = static_cast<uInt>(len);
	out.clear();
	uint8_t chunk[4096];
	int ret = Z_OK;
	while (ret == Z_OK)
	{
		zs.next_out = chunk;
		zs.avail_out = sizeof(chunk);
		ret = inflate(&zs, Z_NO_FLUSH);
		const std::size_t got = sizeof(chunk) - zs.avail_out;
		if (got > 0)
		{
			if (out.size() + got > 1048576u)
			{
				inflateEnd(&zs);
				out.clear();
				return false;
			}
			out.insert(out.end(), chunk, chunk + got);
		}
	}
	inflateEnd(&zs);
	if (ret != Z_STREAM_END)
	{
		out.clear();
		return false;
	}
	return true;
}

std::unique_ptr<Packet> decodeNativePacket(uint8_t nativeId,
                                           const uint8_t *payload, std::size_t len)
{
	std::deque<std::unique_ptr<Packet>> decoded;
	decodeNative29ToPackets61(nativeId, payload, len, decoded);
	if (decoded.empty() || decoded.front() == nullptr)
		throw std::runtime_error("Native bridge rejected synthesized packet id=" +
		                         std::to_string(nativeId));
	return std::move(decoded.front());
}

void decodeWire61Packet(uint8_t id61, const uint8_t *payload61, std::size_t len61,
                        std::deque<std::unique_ptr<Packet>> &out)
{
	std::string wire;
	wire.reserve(len61 + 1);
	wire.push_back(static_cast<char>(id61));
	if (payload61 != nullptr && len61 > 0)
		wire.append(reinterpret_cast<const char *>(payload61), len61);
	std::istringstream iss(wire, std::ios::binary);
	auto pkt = Packet::readPacket(iss, false);
	if (pkt == nullptr)
		throw std::runtime_error("Native 61 decoder rejected packet id=" +
		                         std::to_string(id61));
	out.push_back(std::move(pkt));
}

bool encodePacket61ToWire61(Packet *packet, uint8_t &outId61,
                            std::vector<uint8_t> &outPayload61)
{
	outPayload61.clear();
	if (packet == nullptr)
		return false;
	const int_t pid = packet->getPacketId();
	if (pid < 0 || pid > 255)
		return false;
	std::ostringstream oss(std::ios::binary);
	packet->writePacketData(oss);
	const std::string raw = oss.str();
	outId61 = static_cast<uint8_t>(pid);
	outPayload61.assign(reinterpret_cast<const uint8_t *>(raw.data()),
	                    reinterpret_cast<const uint8_t *>(raw.data()) + raw.size());
	return true;
}

bool encodePacket61ToWire61Bytes(Packet *packet, std::vector<uint8_t> &outWire61)
{
	uint8_t id61 = 0;
	std::vector<uint8_t> payload;
	if (!encodePacket61ToWire61(packet, id61, payload))
	{
		outWire61.clear();
		return false;
	}
	outWire61.clear();
	outWire61.reserve(payload.size() + 1);
	outWire61.push_back(id61);
	outWire61.insert(outWire61.end(), payload.begin(), payload.end());
	return true;
}

void enqueueChunkColumn61(std::deque<std::unique_ptr<Packet>> &pending,
                          int32_t cx, int32_t cz, bool groundUp,
                          uint16_t primaryMask, uint16_t addMask,
                          const std::vector<uint8_t> &rawBlocksLightAdd,
                          const uint8_t *biomes256)
{
	// Java 1.5.2 (proto 61): Packet51MapChunk with includeInitialize && primaryMask == 0
	// signals a column unload! Synthesize one empty air section (primaryMask=0x0001) so
	// all-air columns from modern/void worlds still materialize cleanly on the client.
	std::vector<byte_t> decoded;
	if (groundUp && primaryMask == 0)
	{
		primaryMask = 0x0001;
		addMask = 0;
		decoded.assign(4096u + 2048u + 2048u + 2048u + 256u, 0);
		std::fill(decoded.begin() + 8192, decoded.begin() + 10240, static_cast<byte_t>(0xFF));
		if (biomes256 != nullptr)
			std::memcpy(decoded.data() + 10240, biomes256, 256u);
		else
			std::fill(decoded.begin() + 10240, decoded.end(), static_cast<byte_t>(1));
	}
	else
	{
		const std::size_t baseSize = rawBlocksLightAdd.size();
		decoded.resize(baseSize + (groundUp ? 256u : 0u));
		if (baseSize > 0)
			std::memcpy(decoded.data(), rawBlocksLightAdd.data(), baseSize);
		if (groundUp)
		{
			if (biomes256 != nullptr)
				std::memcpy(decoded.data() + baseSize, biomes256, 256u);
			else
				std::fill(decoded.begin() + static_cast<std::ptrdiff_t>(baseSize),
				          decoded.end(), static_cast<byte_t>(1));
		}
	}

	auto pkt = std::make_unique<Packet51MapChunk>();
	pkt->setDecoded(cx, cz, groundUp, primaryMask, std::move(decoded), addMask);
	pending.push_back(std::move(pkt));
}

void enqueueChunkUnload61(std::deque<std::unique_ptr<Packet>> &pending,
                          int32_t cx, int32_t cz)
{
	auto pkt = std::make_unique<Packet51MapChunk>();
	pkt->xCh = cx;
	pkt->zCh = cz;
	pkt->includeInitialize = true;
	pkt->yChMin = 0;
	pkt->yChMax = 0;
	pending.push_back(std::move(pkt));
}

void enqueueNativeChunkColumn(std::deque<std::unique_ptr<Packet>> &pending,
                              int32_t cx, int32_t cz, bool groundUp,
                              uint16_t primaryMask, uint16_t addMask,
                              const std::vector<uint8_t> &rawBlocksLightAdd,
                              const uint8_t *biomes256)
{
	if (groundUp)
	{
		ByteWriter pre;
		pre.i32(cx);
		pre.i32(cz);
		pre.u8(1);
		decodeNative29ToPackets61(50, pre.buf.data(), pre.buf.size(), pending);
	}

	std::vector<uint8_t> rawWithBiomes = rawBlocksLightAdd;
	if (groundUp)
	{
		if (biomes256 != nullptr)
			rawWithBiomes.insert(rawWithBiomes.end(), biomes256, biomes256 + 256);
		else
			rawWithBiomes.insert(rawWithBiomes.end(), 256, 1); // Plains fallback
	}

	std::vector<uint8_t> comp;
	if (!zlibCompressRaw(rawWithBiomes.data(), rawWithBiomes.size(), comp))
		return;

	ByteWriter map;
	map.i32(cx);
	map.i32(cz);
	map.u8(groundUp ? 1 : 0);
	map.u16(primaryMask);
	map.u16(addMask);
	map.i32(static_cast<int32_t>(comp.size()));
	map.i32(0); // unused native int
	map.bytes(comp);
	decodeNative29ToPackets61(51, map.buf.data(), map.buf.size(), pending);
}

bool nativeBlockExistsSafe(int blockId)
{
	return blockId > 0 && blockId < Block::BLOCK_REGISTRY_SIZE && Block::blocksList[blockId] != nullptr;
}

bool nativeItemExistsSafe(int16_t nativeId)
{
	if (nativeId < 0 || nativeId >= Item::ITEM_LIST_SIZE)
		return false;
	return Item::itemsList[nativeId] != nullptr;
}

bool nativeItemWantsNbtSafe(int16_t nativeId)
{
	if (nativeId < 0 || nativeId >= Item::ITEM_LIST_SIZE)
		return false;
	Item *item = Item::itemsList[nativeId];
	return item != nullptr && (item->isDamagable() || item->func_46056_k());
}

namespace
{
// Wire the live client Block::blocksList probe once at startup for PreNettyLegacyAdapter,
// PreFlatteningAdapter and ProtocolTranslator189 (unit tests leave g_nativeBlockExists null).
struct PreFlatteningBlockHookInstaller
{
	PreFlatteningBlockHookInstaller()
	{
		g_nativeBlockExists = &nativeBlockExistsSafe;
	}
} g_preFlatteningBlockHookInstaller;
} // namespace

} // namespace protocol
