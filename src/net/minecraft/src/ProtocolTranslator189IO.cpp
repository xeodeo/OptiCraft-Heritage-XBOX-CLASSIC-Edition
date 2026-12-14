// ProtocolTranslator189IO.cpp -- see the header for the contract.
//
// Online-mode login flow (clean-room, behavior from wiki.vg / Minecraft Wiki):
//
//   C -> S: Encryption Request  (serverId, publicKey DER, verifyToken)
//   C:      generate 16-byte shared secret, RSA PKCS#1 v1.5 encrypt it
//   C -> S: Encryption Response (two 128-byte blocks, sent in the clear)
//   C <-> S: AES-128-CFB8 enabled (key = IV = shared secret), continuous stream
//
// This file wires the EncryptionAdapter_189 into the frame reader/writer.
// No ViaVersion code is copied.
//
#include "ProtocolTranslator189IO.h"
#include "platform/PlatformConfig.h"

#include <chrono>
#include <istream>
#include <ostream>
#include <sstream>
#include <stdexcept>

#include <zlib.h>

#include "Block.h"
#include "EncryptionAdapter_189.h"
#include "Item.h"
#include "MicrosoftAccount.h"
#include "Packet.h"
#include "protocol/PreFlatteningMappings.h"
#include "java/JavaNetwork.h"
#include "platform/Log.h"

// Install the native item-registry probes the translator core consults.
// The core itself stays free of registry links so its unit tests can be
// built without the game object files.
namespace
{
bool nativeBlockExistsImpl(int id)
{
	return id > 0 && id < Block::BLOCK_REGISTRY_SIZE && Block::blocksList[id] != nullptr;
}

bool nativeItemExistsImpl(int16_t id189)
{
	const int id = id189;
	return id >= 0 && id < Item::ITEM_LIST_SIZE && Item::itemsList[id] != nullptr;
}

bool nativeItemWantsNbtImpl(int16_t id125)
{
	const int id = id125;
	if (id < 0 || id >= Item::ITEM_LIST_SIZE)
		return false;
	Item *item = Item::itemsList[id];
	return item != nullptr && (item->isDamagable() || item->func_46056_k());
}

// GZIP (the container CompressedStreamTools::readNBTTagCompound inflates
// with), not the raw zlib the chunk payload uses: deflateInit2 with a
// 16-bit window enables the gzip header/trailer.
bool gzipCompressImpl(const uint8_t *in, std::size_t len, std::vector<uint8_t> &out)
{
	out.clear();
	if (len > 0xFFFFFFFFu)
		return false;

	uLongf bound = compressBound(static_cast<uLong>(len));
	out.resize(static_cast<std::size_t>(bound) + 32); // gzip header + trailer slack

	z_stream zs{};
	if (deflateInit2(&zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 16 + MAX_WBITS, 8,
	                 Z_DEFAULT_STRATEGY) != Z_OK)
	{
		out.clear();
		return false;
	}
	zs.next_in = reinterpret_cast<Bytef *>(const_cast<uint8_t *>(in));
	zs.avail_in = static_cast<uInt>(len);
	zs.next_out = out.data();
	zs.avail_out = static_cast<uInt>(out.size());

	const int rc = deflate(&zs, Z_FINISH);
	if (rc != Z_STREAM_END)
	{
		deflateEnd(&zs);
		out.clear();
		return false;
	}
	const uLong produced = zs.total_out;
	deflateEnd(&zs);
	out.resize(static_cast<std::size_t>(produced));
	return true;
}

bool gzipDecompressImpl(const uint8_t *in, std::size_t len, std::vector<uint8_t> &out)
{
	out.clear();
	// Item tags are a few hundred bytes, so start small and grow the way
	// CompressedStreamTools::gzipDecompress does rather than reserving a
	// frame-sized buffer: a WindowItems slot runs this once per NBT item
	// and the console builds pay for every allocation.
	constexpr std::size_t kStart = 64 * 1024;
	constexpr std::size_t kMax = 1024 * 1024; // same ceiling as CompressedStreamTools
	if (len == 0 || len > kMax)
		return false;

	std::size_t capacity = kStart;
	out.resize(capacity);

	z_stream zs{};
	if (inflateInit2(&zs, 16 + MAX_WBITS) != Z_OK)
	{
		out.clear();
		return false;
	}
	zs.next_in = reinterpret_cast<Bytef *>(const_cast<uint8_t *>(in));
	zs.avail_in = static_cast<uInt>(len);

	for (;;)
	{
		zs.next_out = reinterpret_cast<Bytef *>(out.data() + zs.total_out);
		zs.avail_out = static_cast<uInt>(capacity - static_cast<std::size_t>(zs.total_out));
		const int rc = inflate(&zs, Z_FINISH);
		if (rc == Z_STREAM_END)
			break;
		const bool outFull = (rc == Z_OK || rc == Z_BUF_ERROR) && zs.avail_out == 0;
		if (!outFull || capacity >= kMax)
		{
			inflateEnd(&zs);
			out.clear();
			return false;
		}
		capacity = capacity * 2;
		if (capacity > kMax)
			capacity = kMax;
		out.resize(capacity);
	}

	const uLong produced = zs.total_out;
	inflateEnd(&zs);
	out.resize(static_cast<std::size_t>(produced));
	return true;
}

struct TranslatorHookInstaller
{
	TranslatorHookInstaller()
	{
		protocol::g_nativeBlockExists = &nativeBlockExistsImpl;
		translator189::g_nativeItemExists = &nativeItemExistsImpl;
		translator189::g_nativeItemWantsNbt = &nativeItemWantsNbtImpl;
		translator189::g_gzipCompress = &gzipCompressImpl;
		translator189::g_gzipDecompress = &gzipDecompressImpl;
	}
} g_translatorHookInstaller;
} // namespace

namespace
{

struct Eof : std::exception
{
};

constexpr std::size_t kMaxFrameBytes = 2 * 1024 * 1024; // 1.8 chunk bound
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_XBOX || defined(CTR_PLATFORM)
constexpr std::size_t kMaxDecompressedBytes = 4 * 1024 * 1024;
#else
constexpr std::size_t kMaxDecompressedBytes = 8 * 1024 * 1024;
#endif

int streamGet(std::istream &is)
{
	const int v = is.get();
	if (v == std::char_traits<char>::eof())
		throw Eof();
	return v;
}

uint32_t readVarintStream(std::istream &is)
{
	uint32_t value = 0;
	for (int i = 0; i < 5; i++)
	{
		const int b = streamGet(is);
		value |= static_cast<uint32_t>(b & 0x7F) << (7 * i);
		if (!(b & 0x80))
			return value;
	}
	throw std::runtime_error("1.8.9 frame varint too long");
}

void readExactStream(std::istream &is, uint8_t *dst, std::size_t n)
{
	std::size_t got = 0;
	while (got < n)
	{
		is.read(reinterpret_cast<char *>(dst + got), static_cast<std::streamsize>(n - got));
		const std::streamsize just = is.gcount();
		if (just <= 0)
			throw Eof();
		got += static_cast<std::size_t>(just);
	}
}

bool zlibCompress(const std::vector<uint8_t> &in, std::vector<uint8_t> &out)
{
	uLongf bound = compressBound(static_cast<uLong>(in.size()));
	out.resize(static_cast<std::size_t>(bound));
	const int rc = compress2(out.data(), &bound, in.data(),
	                         static_cast<uLong>(in.size()), Z_DEFAULT_COMPRESSION);
	if (rc != Z_OK)
	{
		out.clear();
		return false;
	}
	out.resize(static_cast<std::size_t>(bound));
	return true;
}

bool zlibDecompress(const uint8_t *in, std::size_t inLen, uint32_t expectLen,
                    std::vector<uint8_t> &out)
{
	if (expectLen == 0 || expectLen > kMaxDecompressedBytes)
		return false;
	out.resize(expectLen);
	uLongf actual = expectLen;
	const int rc = uncompress(out.data(), &actual, in, static_cast<uLong>(inLen));
	if (rc != Z_OK || actual != expectLen)
	{
		out.clear();
		return false;
	}
	return true;
}

void emitFrame(std::ostream &os, int threshold, uint32_t id,
               const std::vector<uint8_t> &payload)
{
	translator189::Writer body;
	body.varint(id);
	body.raw(payload);
	translator189::Writer frame;
	if (threshold >= 0)
	{
		if (body.b.size() >= static_cast<std::size_t>(threshold))
		{
			std::vector<uint8_t> comp;
			if (!zlibCompress(body.b, comp))
				throw std::runtime_error("1.8.9 compress failed");
			translator189::Writer inner;
			inner.varint(static_cast<uint32_t>(body.b.size()));
			inner.raw(comp);
			frame.varint(static_cast<uint32_t>(inner.b.size()));
			frame.raw(inner.b);
		}
		else
		{
			translator189::Writer inner;
			inner.varint(0);
			inner.raw(body.b);
			frame.varint(static_cast<uint32_t>(inner.b.size()));
			frame.raw(inner.b);
		}
	}
	else
	{
		frame.varint(static_cast<uint32_t>(body.b.size()));
		frame.raw(body.b);
	}
	os.write(reinterpret_cast<const char *>(frame.b.data()),
	         static_cast<std::streamsize>(frame.b.size()));
	if (!os)
		throw std::runtime_error("Failed to write 1.8.9 frame");
}

std::unique_ptr<Packet> decodeNative(const uint8_t *wire, std::size_t len)
{
	std::string bytes(reinterpret_cast<const char *>(wire), len);
	std::istringstream iss(bytes);
	auto packet = Packet::readPacket(iss, false);
	if (!packet)
		throw std::runtime_error("Translator produced an undecodable packet");
	return packet;
}

} // namespace

Translator189Connection::Translator189Connection(const std::string &host, int port)
    : host_(host), port_(port)
{
}

std::unique_ptr<Packet> Translator189Connection::readOneTranslated(std::istream &is,
                                                                   std::ostream &os)
{
	if (!pending_.empty())
	{
		auto packet = std::move(pending_.front());
		pending_.pop_front();
		return packet;
	}
	for (;;)
	{
		uint32_t total = 0;
		try
		{
			total = readVarintStream(is);
		}
		catch (const Eof &)
		{
			return nullptr;
		}
		if (total == 0 || total > kMaxFrameBytes)
			throw std::runtime_error("Bad 1.8.9 frame length");
		std::vector<uint8_t> frame(total);
		try
		{
			readExactStream(is, frame.data(), total);
		}
		catch (const Eof &)
		{
			throw std::runtime_error("Truncated 1.8.9 frame");
		}
		const int threshold =
		    session_.compressionThreshold.load(std::memory_order_acquire);
		translator189::Cursor c(frame.data(), frame.size());
		// Decompressed payload storage: must outlive every use of `c`
		// (translateClientbound runs with `c` pointing into it), so it is
		// hoisted out of the branch instead of living in the else block.
		std::vector<uint8_t> plain;
		if (threshold >= 0)
		{
			const uint32_t dataLen = c.varint();
			if (!c.ok)
				throw std::runtime_error("Bad 1.8.9 compression header");
			if (dataLen == 0)
			{
				// Uncompressed: remainder is the packet as-is.
			}
			else
			{
				if (!zlibDecompress(c.p, c.left, dataLen, plain))
					throw std::runtime_error("Bad 1.8.9 compressed block");
				c = translator189::Cursor(plain.data(), plain.size());
			}
		}
		const uint32_t id = c.varint();
		if (!c.ok)
			throw std::runtime_error("Bad 1.8.9 packet id");

		// --- Online-mode login: intercept Encryption Request ---
		if (session_.stage.load(std::memory_order_acquire) ==
		        static_cast<int>(translator189::Session189::Stage::Login) &&
		    id == translator189::ServerLogin::kEncryptionRequest)
		{
			// Parse and process the Encryption Request: generate shared
			// secret, RSA-encrypt it and the verify token, prepare the
			// Encryption Response, and compute the session hash.
			encryption_ = std::make_unique<EncryptionAdapter_189>();
			if (!encryption_->setupEncryption(c.p, c.left))
				throw std::runtime_error("Failed to process encryption request");

			// Online mode: the 1.8.9 server runs hasJoined the moment the
			// Encryption Response arrives, so the Mojang session join has
			// to complete BEFORE the response leaves. With no signed-in
			// account there is nothing to join and the server rejects us
			// after the fact.
			if (!MicrosoftAccounts::hasAccount())
				throw std::runtime_error(
				    "Online-mode server requires a signed-in Microsoft account");

			std::string joinError;
			if (!MicrosoftAccounts::ensureFreshToken(joinError) ||
			    !MicrosoftAccounts::joinServer(encryption_->sessionHash(), joinError))
				throw std::runtime_error(
				    "Online-mode session join failed: " + joinError);

			// Encryption Response is sent in the clear (last plaintext frame) and
			// MUST be flushed to the wire BEFORE CryptoOStreamBuf wraps the stream.
			emitFrame(os, -1, 0x01, encryption_->encryptionResponse());
			os.flush();
			if (!os)
				throw std::runtime_error("Failed to write encryption response");

			encryptionActivated_ = true;
			// The next frame (Login Success) will be AES-128-CFB8 encrypted.
			// Return now so NetworkManager::enableEncryption() can wrap the
			// socket streams before the next read; otherwise we'd read an
			// encrypted frame as plaintext and desalign the stream.
			break;
		}

		translator189::ClientboundOut bout;
		translator189::translateClientbound(session_, id, c.p, c.left, bout);
		for (const std::vector<uint8_t> &rframe : bout.replyFrames)
		{
			translator189::Cursor rc(rframe.data(), rframe.size());
			const uint32_t rtotal = rc.varint();
			const uint32_t rid = rc.varint();
			if (rc.ok && rc.left <= rtotal)
			{
				std::vector<uint8_t> rbody(rc.p, rc.p + rc.left);
				const int replyThresh =
				    session_.compressionThreshold.load(std::memory_order_acquire);
				emitFrame(os, replyThresh, rid, rbody);
			}
		}
		if (!bout.replyFrames.empty())
			os.flush();
		if (!appendDecoded(bout))
			continue;
		return takePending();
	}
	return nullptr; // Encryption Request processed; next read uses crypto stream
}

std::unique_ptr<Packet> Translator189Connection::takePending()
{
	auto packet = std::move(pending_.front());
	pending_.pop_front();
	return packet;
}

bool Translator189Connection::appendDecoded(translator189::ClientboundOut &bout)
{
	for (const translator189::NativePacket &np : bout.packets)
	{
		std::vector<uint8_t> wire;
		wire.reserve(np.payload.size() + 1);
		wire.push_back(np.id);
		wire.insert(wire.end(), np.payload.begin(), np.payload.end());
		pending_.push_back(decodeNative(wire.data(), wire.size()));
	}
	for (const translator189::ConvertedChunk &chunk : bout.chunks)
	{
		// Prechunk first, but only for ground-up columns: the native
		// pre-chunk handler is what materializes the column
		// (WorldClient::doPreChunk -> ChunkProviderClient::prepareChunk) and
		// protocol 29 servers announce every full column that way.
		//
		// A delta column (groundUp=false: 1.8 sends section/light updates
		// this way) must arrive WITHOUT one: prepareChunk discards the
		// existing Chunk first, and the delta only carries the sections in
		// its mask, so the rest of the terrain would vanish. The native
		// Packet51 handler merges deltas into the loaded column on its own.
		if (chunk.groundUp)
		{
			translator189::Writer pre;
			pre.i32(chunk.x);
			pre.i32(chunk.z);
			pre.u8(1);
			std::vector<uint8_t> preWire;
			preWire.push_back(translator189::kNPreChunk);
			preWire.insert(preWire.end(), pre.b.begin(), pre.b.end());
			pending_.push_back(decodeNative(preWire.data(), preWire.size()));
		}
		// ...then the map chunk with the zlib payload the native
		// Packet51 decoder inflates itself (keeping every platform's
		// deferred/import profile intact).
		std::vector<uint8_t> raw = chunk.raw;
		raw.insert(raw.end(), chunk.biome.begin(), chunk.biome.end());
		std::vector<uint8_t> comp;
		if (!zlibCompress(raw, comp))
			throw std::runtime_error("1.8.9->1.2.5 chunk compress failed");
		translator189::Writer map;
		map.i32(chunk.x);
		map.i32(chunk.z);
		map.u8(chunk.groundUp ? 1 : 0);
		map.i16(static_cast<int16_t>(chunk.primary));
		map.i16(static_cast<int16_t>(chunk.add));
		map.i32(static_cast<int32_t>(comp.size()));
		map.i32(0); // field_48178_h: unused by the port, still on the wire
		map.raw(comp);
		std::vector<uint8_t> mapWire;
		mapWire.push_back(translator189::kNMapChunk);
		mapWire.insert(mapWire.end(), map.b.begin(), map.b.end());
		pending_.push_back(decodeNative(mapWire.data(), mapWire.size()));
	}
	return !pending_.empty();
}

bool Translator189Connection::writeTranslated(Packet *packet, std::ostream &os)
{
	if (packet == nullptr)
		return false;
	std::ostringstream oss;
	Packet::writePacket(packet, oss);
	const std::string &bytes = oss.str();
	if (bytes.empty())
		return false;
	const uint8_t nativeId = static_cast<uint8_t>(bytes[0]);
	const uint8_t *payload = reinterpret_cast<const uint8_t *>(bytes.data()) + 1;
	const std::size_t len = bytes.size() - 1;

	const int stage = session_.stage.load(std::memory_order_acquire);
	if (stage == static_cast<int>(translator189::Session189::Stage::Idle) &&
	    nativeId == translator189::kNHandshake)
	{
		// Open the 1.8.9 login: handshake + Login Start carry the
		// username the native handshake packet holds.
		translator189::Cursor c(payload, len);
		const std::string username = c.str125(64);
		if (!c.ok || c.left != 0 || username.empty())
			throw std::runtime_error("Bad native handshake packet");
		session_.username = username;
		const std::vector<uint8_t> hs =
		    translator189::encodeHandshake189(host_, static_cast<uint16_t>(port_), 2);
		os.write(reinterpret_cast<const char *>(hs.data()),
		         static_cast<std::streamsize>(hs.size()));
		const std::vector<uint8_t> ls =
		    translator189::encodeLoginStart189(username);
		os.write(reinterpret_cast<const char *>(ls.data()),
		         static_cast<std::streamsize>(ls.size()));
		os.flush();
		if (!os)
			throw std::runtime_error("Failed to write 1.8.9 login open");
		session_.stage.store(
		    static_cast<int>(translator189::Session189::Stage::Login),
		    std::memory_order_release);
		return true;
	}

	std::vector<std::vector<uint8_t>> frames;
	// Note: translateServerbound owns the Idle/Login swallow rules; the
	// handshake branch above only exists because it needs host/port.
	if (!translator189::translateServerbound(session_, nativeId, payload, len, frames))
	{
		MC_LOG_DEBUG("net189", "C2S native=0x%02x len=%zu stage=%d -> dropped",
		             nativeId, len, static_cast<int>(session_.stage.load(std::memory_order_acquire)));
		return false;
	}
	MC_LOG_DEBUG("net189", "C2S native=0x%02x len=%zu stage=%d frames=%zu",
	             nativeId, len, static_cast<int>(session_.stage.load(std::memory_order_acquire)),
	             frames.size());
	const int threshold =
	    session_.compressionThreshold.load(std::memory_order_acquire);
	for (const std::vector<uint8_t> &frame : frames)
	{
		// The translator hands back COMPLETE 1.8.9 frames, length prefix
		// included (header contract, and what the core tests assert). Strip
		// that prefix here to recover the packet id + payload so this layer
		// frames the bytes for the wire exactly once -- taking the prefix
		// for the id (the old shape) sent [len] as the packet id with one
		// extra body byte and desynchronized every serverbound stream.
		translator189::Cursor c(frame.data(), frame.size());
		const uint32_t total = c.varint();
		if (!c.ok || c.left != total)
			throw std::runtime_error("Bad 1.8.9 serverbound frame length");
		const uint32_t id = c.varint();
		if (!c.ok)
			throw std::runtime_error("Bad 1.8.9 serverbound packet id");
		std::vector<uint8_t> body(c.p, c.p + c.left);
		MC_LOG_DEBUG("net189", "C2S emit 189 id=0x%02x body=%zu threshold=%d",
		             id, body.size(), threshold);
		emitFrame(os, threshold, id, body);
	}
	return !frames.empty();
}

bool Translator189Connection::pollStatus(const std::string &host, int port,
                                         std::string &motdOut, int &onlineOut,
                                         int &maxOut, long long &lagMsOut,
                                         std::vector<std::string> *playerNamesOut)
{
	motdOut.clear();
	onlineOut = 0;
	maxOut = 0;
	lagMsOut = 0;
	if (playerNamesOut != nullptr)
		playerNamesOut->clear();
	std::unique_ptr<JavaNetwork::Socket> socket = JavaNetwork::createSocket();
	if (socket == nullptr || !socket->connect(host, port))
		return false;
	socket->setReadTimeout(5000);

	auto writeAll = [&](const std::vector<uint8_t> &v) {
		return socket->write(reinterpret_cast<const char *>(v.data()),
		                     static_cast<int>(v.size()));
	};
	auto readExact = [&](uint8_t *dst, std::size_t n) {
		std::size_t got = 0;
		while (got < n)
		{
			const int just = socket->read(reinterpret_cast<char *>(dst + got),
			                              static_cast<int>(n - got));
			if (just <= 0)
				return false;
			got += static_cast<std::size_t>(just);
		}
		return true;
	};
	auto readVarint = [&](uint32_t &v) {
		v = 0;
		for (int i = 0; i < 5; i++)
		{
			uint8_t b = 0;
			if (!readExact(&b, 1))
				return false;
			v |= static_cast<uint32_t>(b & 0x7F) << (7 * i);
			if (!(b & 0x80))
				return true;
		}
		return false;
	};

	const auto start = std::chrono::steady_clock::now();
	if (!writeAll(translator189::encodeHandshake189(host, static_cast<uint16_t>(port), 1)))
		return false;
	{
		translator189::Writer body;
		body.varint(0x00);
		translator189::Writer frame;
		frame.varint(static_cast<uint32_t>(body.b.size()));
		frame.raw(body.b);
		if (!writeAll(frame.b))
			return false;
	}
	uint32_t total = 0;
	if (!readVarint(total) || total == 0 || total > kMaxFrameBytes)
		return false;
	std::vector<uint8_t> frame(total);
	if (!readExact(frame.data(), total))
		return false;
	translator189::Cursor c(frame.data(), frame.size());
	if (c.varint() != 0x00 || !c.ok)
		return false;
	const std::string statusJson = c.str189();
	if (!c.ok)
		return false;
	if (!translator189::statusTo125(statusJson, motdOut, onlineOut, maxOut, playerNamesOut))
		return false;

	const long long nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
	                            std::chrono::system_clock::now().time_since_epoch())
	                            .count();
	translator189::Writer pingBody;
	pingBody.varint(0x01);
	pingBody.i64(nowMs);
	translator189::Writer pingFrame;
	pingFrame.varint(static_cast<uint32_t>(pingBody.b.size()));
	pingFrame.raw(pingBody.b);
	if (!writeAll(pingFrame.b))
		return false;
	if (!readVarint(total) || total == 0 || total > 64)
		return false;
	std::vector<uint8_t> pong(total);
	if (!readExact(pong.data(), total))
		return false;
	lagMsOut = std::chrono::duration_cast<std::chrono::milliseconds>(
	               std::chrono::steady_clock::now() - start)
	               .count();
	socket->close();
	return true;
}
