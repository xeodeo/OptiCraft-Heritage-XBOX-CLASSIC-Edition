#include "protocol/BedrockAdapter.h"

#include "Packet.h"
#include "Packet2ClientProtocol.h"
#include "java/System.h"
#include "protocol/JavaNettyPipeline.h"
#include "protocol/ProtocolRegistry.h"
#include "protocol/SnappyCodec.h"
#include "protocol/WireCodec.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <sstream>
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

// Mojang Bedrock wire packet IDs (verified from MinecraftPacketIds enum).
constexpr uint32_t kPktLogin = 1;
constexpr uint32_t kPktPlayStatus = 2;
constexpr uint32_t kPktServerToClientHandshake = 3;
constexpr uint32_t kPktClientToServerHandshake = 4;
constexpr uint32_t kPktDisconnect = 5;
constexpr uint32_t kPktResourcePacksInfo = 6;
constexpr uint32_t kPktResourcePackStack = 7;
constexpr uint32_t kPktResourcePackClientResp = 8;
constexpr uint32_t kPktText = 9;
constexpr uint32_t kPktSetTime = 10;
constexpr uint32_t kPktStartGame = 11;
constexpr uint32_t kPktAddPlayer = 12;
constexpr uint32_t kPktAddActor = 13;
constexpr uint32_t kPktRemoveActor = 14;
constexpr uint32_t kPktMovePlayer = 19;
constexpr uint32_t kPktUpdateBlock = 21;
constexpr uint32_t kPktSetHealth = 42;
constexpr uint32_t kPktSetSpawnPos = 43;
constexpr uint32_t kPktRespawn = 45;
constexpr uint32_t kPktLevelChunk = 58;
constexpr uint32_t kPktChangeDimension = 61;
constexpr uint32_t kPktPlayerList = 63;
constexpr uint32_t kPktRequestChunkRadius = 69;
constexpr uint32_t kPktSetLocalPlayerInit = 113;
constexpr uint32_t kPktNetworkSettings = 143;
constexpr uint32_t kPktPlayerAuthInput = 144;
constexpr uint32_t kPktSubChunk = 174;
constexpr uint32_t kPktSubChunkRequest = 175;
constexpr uint32_t kPktRequestNetworkSettings = 193;

void writeBedrockString(ByteWriter &w, const std::string &s)
{
	w.varint(static_cast<int32_t>(s.size()));
	w.bytes(reinterpret_cast<const uint8_t *>(s.data()), s.size());
}

std::string readBedrockString(ByteCursor &c, std::size_t maxLen = 262144)
{
	const int32_t n = c.varint();
	if (!c.ok || n < 0 || static_cast<std::size_t>(n) > maxLen || !c.need(static_cast<std::size_t>(n)))
	{
		c.ok = false;
		return {};
	}
	std::string out(reinterpret_cast<const char *>(c.p), static_cast<std::size_t>(n));
	c.p += n;
	c.left -= static_cast<std::size_t>(n);
	return out;
}

std::string makePseudoUuidV4(uint64_t seedA, uint64_t seedB)
{
	uint8_t b[16];
	for (int i = 0; i < 8; ++i)
	{
		b[i] = static_cast<uint8_t>((seedA >> (i * 8)) & 0xFFu);
		b[8 + i] = static_cast<uint8_t>((seedB >> (i * 8)) & 0xFFu);
	}
	b[6] = static_cast<uint8_t>((b[6] & 0x0Fu) | 0x40u);
	b[8] = static_cast<uint8_t>((b[8] & 0x3Fu) | 0x80u);
	static const char *hex = "0123456789abcdef";
	std::string out;
	out.reserve(36);
	for (int i = 0; i < 16; ++i)
	{
		if (i == 4 || i == 6 || i == 8 || i == 10) out.push_back('-');
		out.push_back(hex[(b[i] >> 4) & 0xF]);
		out.push_back(hex[b[i] & 0xF]);
	}
	return out;
}

// Skips a Bedrock LE/VarInt NBT block compound and returns its "name" field if present.
bool readBedrockPersistentBlockName(ByteCursor &c, std::string &nameOut)
{
	nameOut.clear();
	const uint8_t root = c.u8();
	if (!c.ok || root != 10)
		return false;
	const std::string rootName = readBedrockString(c, 1024);
	(void)rootName;

	struct SkipHelper
	{
		static bool skipTag(ByteCursor &bc, uint8_t tag, int depth)
		{
			if (!bc.ok || depth > 32) { bc.ok = false; return false; }
			switch (tag)
			{
			case 0: return true;
			case 1: (void)bc.u8(); return bc.ok;
			case 2: (void)bc.le16(); return bc.ok;
			case 3: (void)bc.zigzag32(); return bc.ok;
			case 4: (void)bc.zigzag64(); return bc.ok;
			case 5: (void)bc.leF32(); return bc.ok;
			case 6: (void)bc.u64(); return bc.ok;
			case 7:
			{
				const int32_t n = bc.zigzag32();
				if (n < 0 || !bc.need(static_cast<std::size_t>(n))) { bc.ok = false; return false; }
				bc.p += n; bc.left -= static_cast<std::size_t>(n); return true;
			}
			case 8: (void)readBedrockString(bc, 32768); return bc.ok;
			case 9:
			{
				const uint8_t et = bc.u8();
				const int32_t cnt = bc.zigzag32();
				if (!bc.ok || cnt < 0 || cnt > 65535) { bc.ok = false; return false; }
				for (int32_t i = 0; i < cnt; ++i)
					if (!skipTag(bc, et, depth + 1)) return false;
				return true;
			}
			case 10:
			{
				for (;;)
				{
					const uint8_t ct = bc.u8();
					if (!bc.ok) return false;
					if (ct == 0) return true;
					(void)readBedrockString(bc, 1024);
					if (!skipTag(bc, ct, depth + 1)) return false;
				}
			}
			case 11:
			{
				const int32_t cnt = bc.zigzag32();
				if (cnt < 0) return false;
				for (int32_t i = 0; i < cnt && bc.ok; ++i) (void)bc.zigzag32();
				return bc.ok;
			}
			case 12:
			{
				const int32_t cnt = bc.zigzag32();
				if (cnt < 0) return false;
				for (int32_t i = 0; i < cnt && bc.ok; ++i) (void)bc.zigzag64();
				return bc.ok;
			}
			default: bc.ok = false; return false;
			}
		}
	};

	for (;;)
	{
		const uint8_t ct = c.u8();
		if (!c.ok) return false;
		if (ct == 0) return true;
		const std::string key = readBedrockString(c, 1024);
		if (ct == 8 && key == "name")
			nameOut = readBedrockString(c, 1024);
		else if (!SkipHelper::skipTag(c, ct, 1))
			return false;
	}
}

int mapBedrockDimToNative(int32_t bdim)
{
	if (bdim == 1) return -1; // Nether
	if (bdim == 2) return 1;  // End
	return 0;                 // Overworld
}

} // namespace

BedrockAdapter::BedrockAdapter(int targetProto, const std::string &host, int port,
                               const std::string &explicitPakPath)
    : targetProto_(targetProto)
    , host_(host.empty() ? "127.0.0.1" : host)
    , port_(port > 0 ? port : 19132)
    , explicitPakPath_(explicitPakPath)
{
	if (targetProto_ > kBedrockAutoProtocol)
		wireBedrockProto_ = targetProto_ - kBedrockAutoProtocol;
}

BedrockAdapter::~BedrockAdapter() { closeConnection(); }

ProtocolCapabilities BedrockAdapter::capabilities() const
{
	return capabilitiesForProtocol(targetProto_);
}

bool BedrockAdapter::openConnection(const std::string &host, int port)
{
	host_ = host.empty() ? host_ : host;
	port_ = port > 0 ? port : 19132;
	rak_ = std::make_unique<RakNetClient>();

	if (targetProto_ == kBedrockAutoProtocol)
	{
		BedrockPongInfo pong{};
		long long pingMs = 0;
		if (RakNetClient::pingServer(host_, port_, pong, pingMs, 1200) &&
		    pong.protocolVersion >= 400 && pong.protocolVersion <= 5000)
		{
			wireBedrockProto_ = pong.protocolVersion;
			if (!pong.versionName.empty())
				wireVersionName_ = pong.versionName;
		}
	}

	if (!rak_->connect(host_, port_, 6000))
		return false;

	(void)table_.loadBedrock(explicitPakPath_);
	compressionEnabled_ = false;
	compressionAlg_ = 0xFFFFu;
	loginSent_ = false;
	playReady_ = false;

	sendRequestNetworkSettings();
	return true;
}

void BedrockAdapter::closeConnection()
{
	if (rak_ != nullptr)
	{
		rak_->close();
		rak_.reset();
	}
	table_.clear();
}

void BedrockAdapter::tick()
{
	if (rak_ != nullptr)
		rak_->tick();
}

void BedrockAdapter::pushNative(uint8_t id, const std::vector<uint8_t> &payload)
{
	// Every emitter below writes Java 1.5.2 (protocol 61) wire layouts directly.
	decodeWire61Packet(id, payload.data(), payload.size(), pendingNative_);
}

void BedrockAdapter::pushKick(const std::string &msg)
{
	ByteWriter w;
	w.str16BE(truncateUtf8Safe(msg.empty() ? "Disconnected" : msg, 180));
	pushNative(255, w.buf);
}

bool BedrockAdapter::sendBedrockPacket(uint32_t packetId, const uint8_t *payload, std::size_t len)
{
	if (rak_ == nullptr || !rak_->isConnected())
		return false;

	ByteWriter pkt;
	pkt.reserve(len + 10);
	pkt.varint(static_cast<int32_t>(packetId & 0x3FFu));
	pkt.bytes(payload, len);

	ByteWriter batch;
	batch.varint(static_cast<int32_t>(pkt.buf.size()));
	batch.bytes(pkt.buf);

	std::vector<uint8_t> out;
	if (compressionEnabled_)
	{
		uint8_t alg = 0xFFu;
		std::vector<uint8_t> compressed;
		if (compressionAlg_ == 0u && batch.buf.size() >= compressionThreshold_ &&
		    rawDeflateCompress(batch.buf.data(), batch.buf.size(), compressed))
		{
			alg = 0x00u;
			out.reserve(1u + compressed.size());
			out.push_back(alg);
			out.insert(out.end(), compressed.begin(), compressed.end());
		}
		else
		{
			out.reserve(1u + batch.buf.size());
			out.push_back(0xFFu);
			out.insert(out.end(), batch.buf.begin(), batch.buf.end());
		}
	}
	else
	{
		out = std::move(batch.buf);
	}

	if (crypto_.isEncryptionEnabled())
	{
		std::vector<uint8_t> enc;
		if (!crypto_.encryptPacket(out.data(), out.size(), enc))
			return false;
		out = std::move(enc);
	}

	return rak_->sendGameBatch(out.data(), out.size());
}

void BedrockAdapter::sendRequestNetworkSettings()
{
	ByteWriter w;
	w.i32(wireBedrockProto_); // Big-endian i32
	(void)sendBedrockPacket(kPktRequestNetworkSettings, w.buf.data(), w.buf.size());
}

void BedrockAdapter::sendOfflineLogin()
{
	if (loginSent_)
		return;
	loginSent_ = true;

	if (!crypto_.initKeyPair())
	{
		pushKick("Bedrock EC384 crypto unavailable on this build");
		return;
	}

	const uint64_t now = static_cast<uint64_t>(System::currentTimeMillis() / 1000);
	const uint64_t exp = now + 86400ull;
	const std::string selfId = makePseudoUuidV4(now ^ 0x4F43u, OcProtoTable::fnv1a32(username_));
	const std::string clientRand = std::to_string(now ^ 0x12345678ull);

	const std::string hdrJson =
	    "{\"alg\":\"ES384\",\"x5u\":\"" + crypto_.publicKeySpkiBase64() + "\"}";
	const std::string idPayJson =
	    "{\"certificateAuthority\":true,\"exp\":" + std::to_string(exp) +
	    ",\"extraData\":{\"XUID\":\"\",\"displayName\":\"" + username_ +
	    "\",\"identity\":\"" + selfId + "\"},\"identityPublicKey\":\"" +
	    crypto_.publicKeySpkiBase64() + "\",\"nbf\":" + std::to_string(now - 60) + "}";

	const std::string skinPayJson =
	    "{\"AnimatedImageData\":[],\"CapeData\":\"\",\"CapeId\":\"\",\"CapeImageHeight\":0,"
	    "\"CapeImageWidth\":0,\"CapeOnClassicSkin\":false,\"ClientRandomId\":" + clientRand +
	    ",\"CompatibleWithClientSideChunkGen\":false,\"CurrentInputMode\":1,\"DefaultInputMode\":1,"
	    "\"DeviceId\":\"" + selfId + "\",\"DeviceModel\":\"OptiCraft Heritage\",\"DeviceOS\":7,"
	    "\"GameVersion\":\"" + wireVersionName_ + "\",\"GuiScale\":0,\"LanguageCode\":\"en_US\","
	    "\"PersonaPieces\":[],\"PieceTintColors\":[],\"PlatformOfflineId\":\"\","
	    "\"PlatformOnlineId\":\"\",\"PlayFabId\":\"\",\"PremiumSkin\":false,\"SelfSignedId\":\"" +
	    selfId + "\",\"ServerAddress\":\"" + host_ + ":" + std::to_string(port_) +
	    "\",\"SkinColor\":\"#0\",\"SkinData\":\"\",\"SkinGeometryData\":\"\","
	    "\"SkinGeometryDataEngineVersion\":\"1.0.0\",\"SkinId\":\"Standard_Custom\","
	    "\"SkinImageHeight\":0,\"SkinImageWidth\":0,\"SkinResourcePatch\":\"\","
	    "\"ThirdPartyName\":\"" + username_ + "\",\"TrustedSkin\":true}";

	std::string idJwt, skinJwt;
	if (!crypto_.signJwtEs384(hdrJson, idPayJson, idJwt) ||
	    !crypto_.signJwtEs384(hdrJson, skinPayJson, skinJwt))
	{
		pushKick("Failed to sign Bedrock offline ES384 JWT");
		return;
	}

	std::string authPayload;
	if (wireBedrockProto_ >= 818) // 1.21.90+ AuthenticationType wrapper
	{
		std::string escapedChain = "{\\\"chain\\\":[\\\"" + idJwt + "\\\"]}";
		authPayload = "{\"AuthenticationType\":2,\"Certificate\":\"" + escapedChain +
		              "\",\"Token\":\"\"}";
	}
	else
	{
		authPayload = "{\"chain\":[\"" + idJwt + "\"]}";
	}

	ByteWriter inner;
	inner.le32(static_cast<uint32_t>(authPayload.size()));
	inner.bytes(reinterpret_cast<const uint8_t *>(authPayload.data()), authPayload.size());
	inner.le32(static_cast<uint32_t>(skinJwt.size()));
	inner.bytes(reinterpret_cast<const uint8_t *>(skinJwt.data()), skinJwt.size());

	ByteWriter pkt;
	pkt.i32(wireBedrockProto_); // Big-endian i32
	pkt.varint(static_cast<int32_t>(inner.buf.size()));
	pkt.bytes(inner.buf);
	(void)sendBedrockPacket(kPktLogin, pkt.buf.data(), pkt.buf.size());
}

void BedrockAdapter::writeTranslated(Packet *packet, std::ostream &)
{
	if (packet == nullptr || rak_ == nullptr)
		return;
	if (packet->getPacketId() == 2) // Java 1.5.2 Packet2ClientProtocol supplies the username
	{
		const std::string u = static_cast<Packet2ClientProtocol *>(packet)->username;
		const std::size_t semi = u.find(';');
		const std::string clean = (semi != std::string::npos) ? u.substr(0, semi) : u;
		if (!clean.empty())
			username_ = truncateUtf8Safe(clean, 16);
		return;
	}
	if (!playReady_)
		return;
	// Only packets whose protocol-61 layout matches 29 are translated below (chat, moves,
	// use entity, held item, swing), so the 61 encoder feeds them unchanged.
	uint8_t nativeId = 0;
	std::vector<uint8_t> rawPayload;
	if (!encodePacket61ToWire61(packet, nativeId, rawPayload))
		return;
	ByteCursor c(rawPayload.data(), rawPayload.size());

	switch (nativeId)
	{
	case 3: // Chat -> TextPacket (type 1)
	{
		const std::string msg = truncateUtf8Safe(c.str16BE(119), 256);
		ByteWriter w;
		w.u8(1); // TEXT_CHAT
		w.u8(0); // needsTranslation
		writeBedrockString(w, username_);
		writeBedrockString(w, msg);
		w.varint(0); // params count
		writeBedrockString(w, "");
		writeBedrockString(w, "");
		(void)sendBedrockPacket(kPktText, w.buf.data(), w.buf.size());
		break;
	}
	case 10: case 11: case 12: case 13: // Player move -> PlayerAuthInput
	{
		if (nativeId == 11 || nativeId == 13)
		{
			lastX_ = c.f64();
			lastY_ = c.f64() + 1.62; // Bedrock expects eye Y
			(void)c.f64();
			lastZ_ = c.f64();
		}
		if (nativeId == 12 || nativeId == 13)
		{
			lastYaw_ = c.f32();
			lastPitch_ = c.f32();
		}
		if (!c.ok) break;
		ByteWriter w;
		w.leF32(lastPitch_);
		w.leF32(lastYaw_);
		w.leF32(static_cast<float>(lastX_));
		w.leF32(static_cast<float>(lastY_));
		w.leF32(static_cast<float>(lastZ_));
		w.leF32(0.0f); w.leF32(0.0f);
		w.leF32(lastYaw_);
		w.varlong(0); // inputData
		w.varint(1); // inputMode MOUSE
		w.varint(0); // playMode NORMAL
		w.varint(0); // interactionModel TOUCH
		w.leF32(lastPitch_); w.leF32(lastYaw_);
		w.varlong(inputTick_++);
		w.leF32(0.0f); w.leF32(0.0f); w.leF32(0.0f);
		(void)sendBedrockPacket(kPktPlayerAuthInput, w.buf.data(), w.buf.size());
		break;
	}
	case 7: // UseEntity -> Interact (4=interact / 0)
	{
		(void)c.i32();
		const int32_t target = c.i32();
		const uint8_t act = c.u8();
		ByteWriter w;
		w.u8(act == 1 ? 6 : 4);
		w.varlong(static_cast<uint64_t>(target));
		if (act != 1) { w.leF32(0.0f); w.leF32(0.0f); w.leF32(0.0f); }
		(void)sendBedrockPacket(33, w.buf.data(), w.buf.size());
		break;
	}
	case 16: // HoldItem -> PlayerHotbar / MobEquipment
	{
		const int16_t slot = c.i16();
		ByteWriter w;
		w.varlong(runtimeEntityId_);
		w.varint(0); // empty item runtime id = 0
		w.u8(static_cast<uint8_t>(slot & 0xFF));
		w.u8(static_cast<uint8_t>(slot & 0xFF));
		w.u8(0); // Inventory container
		(void)sendBedrockPacket(31, w.buf.data(), w.buf.size());
		break;
	}
	case 18: // ArmAnimation -> Animate
	{
		ByteWriter w;
		w.zigzag32(1); // SWING_ARM
		w.varlong(runtimeEntityId_);
		(void)sendBedrockPacket(44, w.buf.data(), w.buf.size());
		break;
	}
	default:
		break;
	}
}

std::unique_ptr<Packet> BedrockAdapter::readTranslated(std::istream &, std::ostream &)
{
	while (pendingNative_.empty())
	{
		if (rak_ == nullptr || !rak_->isConnected())
			return nullptr;
		std::vector<uint8_t> frame;
		if (!rak_->receiveMessage(frame, 100))
			return nullptr;
		if (frame.empty())
			continue;
		if (frame[0] == 0x15)
		{
			pushKick("Connection closed by Bedrock server");
			break;
		}
		if (frame[0] != 0xFE || frame.size() < 2u)
			continue;

		std::vector<uint8_t> decrypted;
		const uint8_t *batchPtr = frame.data() + 1u;
		std::size_t batchLen = frame.size() - 1u;
		if (crypto_.isEncryptionEnabled())
		{
			if (!crypto_.decryptPacket(batchPtr, batchLen, decrypted))
			{
				pushKick("Bedrock packet decryption/integrity check failed");
				break;
			}
			batchPtr = decrypted.data();
			batchLen = decrypted.size();
		}

		std::vector<uint8_t> decompressed;
		const uint8_t *innerPtr = batchPtr;
		std::size_t innerLen = batchLen;
		if (compressionEnabled_)
		{
			if (batchLen == 0) continue;
			const uint8_t alg = batchPtr[0];
			const uint8_t *compData = batchPtr + 1u;
			const std::size_t compLen = batchLen - 1u;
			if (alg == 0x00u)
			{
				if (!rawDeflateDecompress(compData, compLen, decompressed) &&
				    !zlibDecompressRaw(compData, compLen, 0, decompressed))
					continue;
				innerPtr = decompressed.data();
				innerLen = decompressed.size();
			}
			else if (alg == 0x01u)
			{
				if (!snappyDecompressRaw(compData, compLen, decompressed))
					continue;
				innerPtr = decompressed.data();
				innerLen = decompressed.size();
			}
			else if (alg == 0xFFu)
			{
				innerPtr = compData;
				innerLen = compLen;
			}
			else
			{
				continue;
			}
		}

		ByteCursor bc(innerPtr, innerLen);
		while (bc.ok && bc.left > 0)
		{
			const int32_t pktLen = bc.varint();
			if (!bc.ok || pktLen <= 0 || !bc.need(static_cast<std::size_t>(pktLen)))
				break;
			ByteCursor pc(bc.p, static_cast<std::size_t>(pktLen));
			bc.p += pktLen;
			bc.left -= static_cast<std::size_t>(pktLen);

			const int32_t hdr = pc.varint();
			if (!pc.ok) continue;
			const uint32_t packetId = static_cast<uint32_t>(hdr) & 0x3FFu;
			handleGamePacket(packetId, pc.p, pc.left);
		}
	}

	std::unique_ptr<Packet> out = std::move(pendingNative_.front());
	pendingNative_.pop_front();
	return out;
}

bool BedrockAdapter::decodeBedrockSubSection(ByteCursor &c, DecodedSectionBlocks &out,
                                             bool &allAirOut)
{
	allAirOut = true;
	const uint8_t ver = c.u8();
	if (!c.ok) return false;
	if (ver != 8u && ver != 9u)
		return false;

	const uint8_t storageCount = c.u8();
	if (ver == 9u) (void)c.u8(); // subChunkYIndex
	if (!c.ok || storageCount == 0 || storageCount > 8u)
		return false;

	std::fill(std::begin(out.lowIds), std::end(out.lowIds), 0);
	std::fill(std::begin(out.metaNibbles), std::end(out.metaNibbles), 0);
	std::fill(std::begin(out.addNibbles), std::end(out.addNibbles), 0);
	out.hasHighIds = false;

	for (uint8_t layer = 0; layer < storageCount && c.ok; ++layer)
	{
		const uint8_t flags = c.u8();
		if (!c.ok) return false;
		const uint8_t bpb = flags >> 1;
		const bool isRuntime = (flags & 1u) != 0;
		if (bpb == 0x7Fu)
			continue; // Shared copy layer

		std::vector<uint32_t> words;
		if (bpb > 0)
		{
			if (bpb > 16) return false;
			const int perInt = 32 / static_cast<int>(bpb);
			const int wordCount = (4096 + perInt - 1) / perInt;
			if (!c.need(static_cast<std::size_t>(wordCount) * 4u))
				return false;
			if (layer == 0)
			{
				words.resize(static_cast<std::size_t>(wordCount));
				for (int wi = 0; wi < wordCount; ++wi)
					words[static_cast<std::size_t>(wi)] = c.le32();
			}
			else
			{
				c.skip(static_cast<std::size_t>(wordCount) * 4u);
			}
		}

		std::vector<uint16_t> palette;
		if (bpb == 0)
		{
			uint16_t packed = 0;
			if (isRuntime)
			{
				const int32_t rid = c.zigzag32();
				packed = table_.mapBlockState(static_cast<uint32_t>(rid));
			}
			else
			{
				std::string bname;
				if (!readBedrockPersistentBlockName(c, bname)) return false;
				packed = table_.mapBlockName(bname);
			}
			if (layer == 0)
			{
				const uint16_t nid = packed >> 4;
				const uint8_t meta = static_cast<uint8_t>(packed & 0xF);
				if (nid != 0)
				{
					allAirOut = false;
					std::fill(std::begin(out.lowIds), std::end(out.lowIds),
					          static_cast<uint8_t>(nid & 0xFF));
					const uint8_t mp = static_cast<uint8_t>((meta << 4) | meta);
					std::fill(std::begin(out.metaNibbles), std::end(out.metaNibbles), mp);
					if (nid > 255)
					{
						out.hasHighIds = true;
						const uint8_t hi = static_cast<uint8_t>((nid >> 8) & 0xF);
						std::fill(std::begin(out.addNibbles), std::end(out.addNibbles),
						          static_cast<uint8_t>((hi << 4) | hi));
					}
				}
			}
		}
		else
		{
			const int32_t palLen = c.zigzag32();
			if (!c.ok || palLen < 0 || palLen > 4096) return false;
			palette.resize(static_cast<std::size_t>(palLen), 0);
			for (int32_t pi = 0; pi < palLen && c.ok; ++pi)
			{
				if (isRuntime)
				{
					const int32_t rid = c.zigzag32();
					if (layer == 0)
						palette[static_cast<std::size_t>(pi)] =
						    table_.mapBlockState(static_cast<uint32_t>(rid));
				}
				else
				{
					std::string bname;
					if (!readBedrockPersistentBlockName(c, bname)) return false;
					if (layer == 0)
						palette[static_cast<std::size_t>(pi)] = table_.mapBlockName(bname);
				}
			}

			if (layer == 0 && !words.empty())
			{
				const int perInt = 32 / static_cast<int>(bpb);
				const uint32_t mask = (1u << bpb) - 1u;
				for (int i = 0; i < 4096; ++i)
				{
					const int wi = i / perInt;
					const int shift = (i % perInt) * static_cast<int>(bpb);
					const uint32_t pidx = (words[static_cast<std::size_t>(wi)] >> shift) & mask;
					const uint16_t packed = (pidx < palette.size()) ? palette[pidx] : 0;
					if (packed == 0)
						continue;
					allAirOut = false;
					// Convert Bedrock XZY (`(x<<8)|(z<<4)|y`) -> Native YZX (`(y<<8)|(z<<4)|x`)
					const int x = (i >> 8) & 0xF;
					const int z = (i >> 4) & 0xF;
					const int y = i & 0xF;
					const int dstIdx = (y << 8) | (z << 4) | x;
					const uint16_t nid = packed >> 4;
					const uint8_t meta = static_cast<uint8_t>(packed & 0xF);
					out.lowIds[dstIdx] = static_cast<uint8_t>(nid & 0xFF);
					if (dstIdx & 1) out.metaNibbles[dstIdx >> 1] |= static_cast<uint8_t>(meta << 4);
					else out.metaNibbles[dstIdx >> 1] = meta;
					if (nid > 255)
					{
						out.hasHighIds = true;
						const uint8_t hi = static_cast<uint8_t>((nid >> 8) & 0xF);
						if (dstIdx & 1) out.addNibbles[dstIdx >> 1] |= static_cast<uint8_t>(hi << 4);
						else out.addNibbles[dstIdx >> 1] = hi;
					}
				}
			}
		}
	}
	return c.ok;
}

void BedrockAdapter::emitPendingSectionColumn(int32_t cx, int32_t cz, int32_t worldSec,
                                              const DecodedSectionBlocks &sec)
{
	if (worldSec < 0 || worldSec >= 16)
		return;
	const uint16_t primaryMask = static_cast<uint16_t>(1u << worldSec);
	const uint16_t addMask = sec.hasHighIds ? primaryMask : 0u;

	std::vector<uint8_t> raw;
	raw.reserve(10240u + (addMask ? 2048u : 0u));
	raw.insert(raw.end(), sec.lowIds, sec.lowIds + 4096);
	raw.insert(raw.end(), sec.metaNibbles, sec.metaNibbles + 2048);
	raw.insert(raw.end(), 2048u, 0);
	raw.insert(raw.end(), 2048u, dimension_ == 0 ? 0xFFu : 0x00u);
	if (addMask)
		raw.insert(raw.end(), sec.addNibbles, sec.addNibbles + 2048);
	enqueueChunkColumn61(pendingNative_, cx, cz, true, primaryMask, addMask, raw, nullptr);
}

void BedrockAdapter::handleGamePacket(uint32_t id, const uint8_t *payload, std::size_t len)
{
	ByteCursor c(payload, len);

	switch (id)
	{
	case kPktNetworkSettings:
	{
		compressionThreshold_ = c.le16();
		compressionAlg_ = c.le16();
		if (c.ok)
		{
			compressionEnabled_ = true;
			sendOfflineLogin();
		}
		break;
	}
	case kPktServerToClientHandshake:
	{
		const std::string jwt = readBedrockString(c);
		if (!jwt.empty() && crypto_.initSessionFromHandshakeJwt(jwt))
		{
			(void)sendBedrockPacket(kPktClientToServerHandshake, nullptr, 0);
		}
		else
		{
			pushKick("Bedrock handshake ECDH key agreement failed");
		}
		break;
	}
	case kPktPlayStatus:
	{
		const int32_t status = c.i32(); // Big-endian i32
		if (status == 0) // LOGIN_SUCCESS
		{
			// Wait for ResourcePacksInfo / StartGame
		}
		else if (status == 3) // PLAYER_SPAWN
		{
			ByteWriter initW;
			initW.varlong(runtimeEntityId_);
			(void)sendBedrockPacket(kPktSetLocalPlayerInit, initW.buf.data(), initW.buf.size());
		}
		else if (status >= 1 && status <= 2)
		{
			pushKick("Bedrock server rejected client protocol version");
		}
		break;
	}
	case kPktDisconnect:
	{
		(void)c.zigzag32(); // reason
		const bool hide = c.u8() != 0;
		const std::string msg = hide ? "Disconnected" : readBedrockString(c);
		pushKick(msg);
		break;
	}
	case kPktResourcePacksInfo:
	{
		ByteWriter resp;
		resp.u8(3); // HAVE_ALL_PACKS
		resp.le16(0); // packIds count
		(void)sendBedrockPacket(kPktResourcePackClientResp, resp.buf.data(), resp.buf.size());
		break;
	}
	case kPktResourcePackStack:
	{
		ByteWriter resp;
		resp.u8(4); // COMPLETED
		resp.le16(0);
		(void)sendBedrockPacket(kPktResourcePackClientResp, resp.buf.data(), resp.buf.size());
		break;
	}
	case kPktStartGame:
	{
		(void)c.zigzag64(); // entityUniqueId
		runtimeEntityId_ = static_cast<uint64_t>(c.varlong());
		const int32_t gm = c.zigzag32();
		const float x = c.leF32();
		const float y = c.leF32();
		const float z = c.leF32();
		const float pitch = c.leF32();
		const float yaw = c.leF32();
		(void)c.le64(); // seed
		(void)c.le16(); // spawnBiomeType
		(void)readBedrockString(c); // customBiomeName
		bedrockDim_ = c.zigzag32();
		if (!c.ok) break;
		dimension_ = mapBedrockDimToNative(bedrockDim_);
		lastX_ = x;
		lastY_ = y;
		lastZ_ = z;
		lastYaw_ = yaw;
		lastPitch_ = pitch;
		playReady_ = true;

		// Java 1.5.2 (proto 61): empty Packet252SharedKey advances NetClientHandler to
		// Packet205(0), then Packet1Login without username and with byte mode/dimension.
		ByteWriter hw; hw.i16(0); hw.i16(0);
		pushNative(252, hw.buf);

		ByteWriter lw;
		lw.i32(static_cast<int32_t>(runtimeEntityId_ & 0x7FFFFFFFull));
		lw.str16BE("default");
		lw.u8(gm == 1 ? 1 : 0);
		lw.i8(static_cast<int8_t>(dimension_));
		lw.u8(1); lw.u8(128); lw.u8(20);
		pushNative(1, lw.buf);

		const double fy = std::max(0.5, std::min(254.0, static_cast<double>(y) - 1.62));
		ByteWriter pw;
		pw.f64(x); pw.f64(fy); pw.f64(fy + 1.62); pw.f64(z);
		pw.f32(yaw); pw.f32(pitch); pw.u8(0);
		pushNative(13, pw.buf);

		// Request chunk radius (6 chunks safe on all consoles)
		ByteWriter cr;
		cr.zigzag32(6);
		cr.u8(6);
		(void)sendBedrockPacket(kPktRequestChunkRadius, cr.buf.data(), cr.buf.size());
		break;
	}
	case kPktText:
	{
		const uint8_t type = c.u8();
		(void)c.u8(); // needsTranslation
		std::string src, msg;
		if (type == 1 || type == 7 || type == 8) // CHAT / WHISPER / ANNOUNCEMENT
			src = readBedrockString(c);
		msg = readBedrockString(c);
		std::string formatted = src.empty() ? msg : ("<" + src + "> " + msg);
		if (!formatted.empty())
		{
			ByteWriter w;
			w.str16BE(truncateUtf8Safe(formatted, 119));
			pushNative(3, w.buf);
		}
		break;
	}
	case kPktSetTime:
	{
		const int32_t t = c.zigzag32();
		// Java 1.5.2 (proto 61, Packet4UpdateTime): world age + time of day.
		ByteWriter w;
		w.i64(static_cast<int64_t>(t));
		w.i64(static_cast<int64_t>(t));
		if (c.ok) pushNative(4, w.buf);
		break;
	}
	case kPktSetSpawnPos:
	{
		(void)c.zigzag32(); // spawnType
		const int32_t x = c.zigzag32();
		const int32_t y = c.varint();
		const int32_t z = c.zigzag32();
		if (!c.ok) break;
		ByteWriter w;
		w.i32(x);
		w.i32(std::max<int32_t>(0, std::min<int32_t>(255, y)));
		w.i32(z);
		pushNative(6, w.buf);
		break;
	}
	case kPktSetHealth:
	{
		const int32_t hp = c.zigzag32();
		if (!c.ok) break;
		ByteWriter w;
		w.i16(static_cast<int16_t>(std::max<int32_t>(0, std::min<int32_t>(20, hp))));
		w.i16(20);
		w.f32(5.0f);
		pushNative(8, w.buf);
		break;
	}
	case kPktUpdateBlock:
	{
		const int32_t bx = c.zigzag32();
		const int32_t by = c.varint();
		const int32_t bz = c.zigzag32();
		const uint32_t rid = static_cast<uint32_t>(c.varint());
		if (!c.ok || by < 0 || by > 255) break;
		const uint16_t mapped = table_.mapBlockState(rid);
		const uint16_t bid = mapped >> 4;
		const uint8_t meta = static_cast<uint8_t>(mapped & 0xF);
		// Java 1.5.2 (proto 61, Packet53BlockChange): u16 block id covers ids >= 256.
		ByteWriter w;
		w.i32(bx); w.u8(static_cast<uint8_t>(by)); w.i32(bz);
		w.u16(static_cast<uint16_t>(bid & 0xFFF)); w.u8(meta);
		pushNative(53, w.buf);
		break;
	}
	case kPktMovePlayer:
	{
		const uint64_t eid = static_cast<uint64_t>(c.varlong());
		const float x = c.leF32(), y = c.leF32(), z = c.leF32();
		const float pitch = c.leF32(), yaw = c.leF32(), hyaw = c.leF32();
		(void)hyaw;
		if (!c.ok) break;
		if (eid == runtimeEntityId_)
		{
			const double fy = std::max(0.5, std::min(254.0, static_cast<double>(y) - 1.62));
			lastX_ = x; lastY_ = y; lastZ_ = z;
			lastYaw_ = yaw; lastPitch_ = pitch;
			ByteWriter pw;
			pw.f64(x); pw.f64(fy); pw.f64(fy + 1.62); pw.f64(z);
			pw.f32(yaw); pw.f32(pitch); pw.u8(0);
			pushNative(13, pw.buf);
		}
		break;
	}
	case kPktChangeDimension:
	{
		bedrockDim_ = c.zigzag32();
		dimension_ = mapBedrockDimToNative(bedrockDim_);
		ByteWriter w;
		w.i32(dimension_); w.u8(1); w.u8(0); w.i16(256); w.str16BE("default");
		pushNative(9, w.buf);
		break;
	}
	case kPktLevelChunk:
	{
		const int32_t cx = c.zigzag32();
		const int32_t cz = c.zigzag32();
		if (wireBedrockProto_ >= 649) (void)c.zigzag32(); // dimension >= 1.20.60
		const uint32_t subCount = static_cast<uint32_t>(c.varint());
		if (!c.ok) break;
		if (subCount == 0xFFFFFFFFu || subCount == 0xFFFFFFFEu)
		{
			// SubChunk-request mode: request vertical sections [0..15] cleanly!
			ByteWriter sr;
			sr.zigzag32(bedrockDim_);
			sr.zigzag32(cx); sr.zigzag32(0); sr.zigzag32(cz);
			sr.le32(16);
			for (int8_t s = 0; s < 16; ++s)
			{
				sr.i8(0); sr.i8(s); sr.i8(0);
			}
			(void)sendBedrockPacket(kPktSubChunkRequest, sr.buf.data(), sr.buf.size());
			break;
		}
		const bool cacheEnabled = c.u8() != 0;
		(void)cacheEnabled;
		const int32_t blobLen = c.varint();
		if (!c.ok || blobLen <= 0 || !c.need(static_cast<std::size_t>(blobLen)))
			break;
		ByteCursor dc(c.p, static_cast<std::size_t>(blobLen));
		const int32_t minSec = (bedrockDim_ == 0) ? -4 : 0;
		for (uint32_t s = 0; s < subCount && s < 32u && dc.ok; ++s)
		{
			DecodedSectionBlocks decoded;
			bool allAir = true;
			if (!decodeBedrockSubSection(dc, decoded, allAir))
				break;
			const int32_t worldSec = minSec + static_cast<int32_t>(s);
			if (!allAir && worldSec >= 0 && worldSec < 16)
				emitPendingSectionColumn(cx, cz, worldSec, decoded);
		}
		break;
	}
	case kPktSubChunk:
	{
		const bool cacheEnabled = c.u8() != 0;
		(void)c.zigzag32(); // dim
		const int32_t bx = c.zigzag32();
		const int32_t by = c.zigzag32();
		const int32_t bz = c.zigzag32();
		const uint32_t count = c.le32();
		if (!c.ok || count > 256u) break;
		for (uint32_t i = 0; i < count && c.ok; ++i)
		{
			const int8_t dx = c.i8(), dy = c.i8(), dz = c.i8();
			const uint8_t res = c.u8();
			const std::string subPayload = readBedrockString(c, 524288);
			const uint8_t hm = c.u8();
			if (hm == 1u) c.skip(256u); // heightmap data
			if (cacheEnabled) (void)c.le64();
			const int32_t worldSec = by + dy;
			if (res == 1u && !subPayload.empty() && worldSec >= 0 && worldSec < 16)
			{
				ByteCursor sc(reinterpret_cast<const uint8_t *>(subPayload.data()),
				              subPayload.size());
				DecodedSectionBlocks decoded;
				bool allAir = true;
				if (decodeBedrockSubSection(sc, decoded, allAir) && !allAir)
					emitPendingSectionColumn(bx + dx, bz + dz, worldSec, decoded);
			}
		}
		break;
	}
	default:
		break;
	}
}

} // namespace protocol
