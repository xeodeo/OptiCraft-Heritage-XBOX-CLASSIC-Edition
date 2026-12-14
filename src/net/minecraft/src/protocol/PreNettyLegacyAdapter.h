#pragma once

#include "protocol/ProtocolAdapter.h"

#include <atomic>
#include <deque>
#include <istream>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

class EncryptionAdapter_189;

namespace protocol
{

struct ByteWriter;

// Clean-room Pre-Netty Legacy adapter covering:
//   - Pre-Anvil: Beta 1.7.3 (14), Beta 1.8.1 (17), 1.0.0 (22), 1.1 (23)
//   - Anvil Pre-Crypto: 1.2.3 (28)
//   - Anvil + CFB8 Pre-Netty: 1.3.2 (39), 1.4.7 (51), 1.5.2 (61), 1.6.4 (78)
class PreNettyLegacyAdapter final : public IProtocolAdapter
{
public:
	PreNettyLegacyAdapter(int targetProto, const std::string &host, int port);
	~PreNettyLegacyAdapter() override;

	int targetProtocolId() const override { return targetProto_; }
	ProtocolCapabilities capabilities() const override;

	void writeTranslated(Packet *packet, std::ostream &os) override;
	std::unique_ptr<Packet> readTranslated(std::istream &is, std::ostream &os) override;
	bool pollEncryptionActivated() override;
	EncryptionAdapter_189 *encryption() override { return encryption_.get(); }

private:
	enum class Stage
	{
		Idle,
		Handshake,
		KeyExchange,
		Play
	};

	bool readWireString16(std::istream &is, std::string &out, std::size_t maxChars = 65535);
	bool readWireUtf8U16(std::istream &is, std::string &out);
	bool readWireSlot(std::istream &is, ByteWriter &nativeSlotOut);
	bool skipWireMetadata(std::istream &is, std::vector<uint8_t> *copyNative = nullptr);
	bool convertPreAnvilChunk(int32_t x, int16_t y, int32_t z, uint8_t sx, uint8_t sy, uint8_t sz,
	                          const uint8_t *raw, std::size_t len);
	bool convertAnvilChunk(int32_t cx, int32_t cz, bool groundUp, uint16_t primary,
	                       uint16_t addMask, const uint8_t *raw, std::size_t len, bool skylight);

	void pushNative(uint8_t id, const std::vector<uint8_t> &payload);
	void pushKick(const std::string &msg);

	int targetProto_ = 14;
	std::string host_;
	int port_ = 25565;
	std::atomic<int> stage_{static_cast<int>(Stage::Idle)};
	std::atomic<int> dimension_{0};
	std::string username_;

	std::unique_ptr<EncryptionAdapter_189> encryption_;
	bool encryptionActivated_ = false;
	std::deque<std::unique_ptr<Packet>> pending_;
};

} // namespace protocol
