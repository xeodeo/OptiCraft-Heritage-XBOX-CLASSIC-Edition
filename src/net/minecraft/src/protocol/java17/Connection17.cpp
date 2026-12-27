#include "protocol/java17/Connection17.h"

#include "EncryptionAdapter_189.h"
#include "MicrosoftAccount.h"
#include "Packet.h"
#include "Packet2ClientProtocol.h"
#include "Packet252SharedKey.h"
#include "Packet255KickDisconnect.h"
#include "protocol/JavaNettyPipeline.h"
#include "protocol/ProtocolRegistry.h"
#include "protocol/java17/Data17.h"
#include "protocol/java17/Play17.h"

#include <stdexcept>
#include "platform/NetCodeSection.h"
#if PLATFORM_XBOX
// Code from here on goes to the OCPROTO section, freed outside multiplayer
// (platform/NetCodeSection.h, buzon 244). After the includes on purpose: inline
// functions of shared headers must stay in .text.
#pragma code_seg("OCPROTO")
#endif

namespace protocol
{
namespace java17
{
namespace
{

constexpr int kNoCompression = -1; // 1.8 brought it

std::unique_ptr<Packet> kick(const std::string &reasonJson)
{
	auto packet = std::make_unique<Packet255KickDisconnect>();
	const std::string text = chatJsonToLegacy(reasonJson);
	packet->reason = truncateUtf8Safe(text.empty() ? "Disconnected" : text, 180);
	return packet;
}

} // namespace

Connection17::Connection17(const std::string &host, int port)
    : host_(host)
    , port_(port)
{
}

Connection17::~Connection17() = default;

int Connection17::targetProtocolId() const
{
	return kProtocol1710;
}

ProtocolCapabilities Connection17::capabilities() const
{
	return capabilitiesForProtocol(kProtocol1710);
}

bool Connection17::pollEncryptionActivated()
{
	const bool activated = encryptionActivated_;
	encryptionActivated_ = false;
	return activated;
}

void Connection17::startLogin(const std::string &username, std::ostream &os)
{
	// GuiConnecting: C00Handshake and C00PacketLoginStart back to back, without waiting.
	ByteWriter handshake;
	handshake.varint(kProtocol1710);
	writeString(handshake, host_);
	handshake.u16(static_cast<uint16_t>(port_));
	handshake.varint(2); // next state: login
	(void)writeNettyFrame(os, kNoCompression, 0x00, handshake.buf.data(), handshake.buf.size(), false);

	ByteWriter start;
	writeString(start, username.empty() ? "Player" : truncateUtf8Safe(username, 16));
	// The server can answer as soon as this leaves, and the reader needs to know the state.
	state_.store(State::Login, std::memory_order_release);
	(void)writeNettyFrame(os, kNoCompression, 0x00, start.buf.data(), start.buf.size(), true);
}

void Connection17::writeTranslated(Packet *packet, std::ostream &os)
{
	if (packet == nullptr)
		return;
	const State state = state_.load(std::memory_order_acquire);
	if (state == State::Handshake)
	{
		if (packet->getPacketId() == 2)
			startLogin(static_cast<Packet2ClientProtocol *>(packet)->username, os);
		return;
	}
	if (state != State::Play)
		return;
	uint32_t id = 0;
	ByteWriter body;
	if (writePlay(*packet, id, body))
		(void)writeNettyFrame(os, kNoCompression, id, body.buf.data(), body.buf.size(), false);
}

std::unique_ptr<Packet> Connection17::readTranslated(std::istream &is, std::ostream &os)
{
	uint32_t id = 0;
	std::vector<uint8_t> body;
	while (readNettyFrame(is, kNoCompression, id, body))
	{
		std::unique_ptr<Packet> packet;
		if (state_.load(std::memory_order_acquire) == State::Play)
		{
			if (id == 0x40)
			{
				ByteCursor c(body.data(), body.size());
				return kick(readString(c, 32767));
			}
			// Nothing to answer at JoinGame: NetClientHandler::handleLogin already queues the
			// settings and then the brand, in the order of Java 1.7.10's handleJoinGame.
			packet = readPlay(id, body.data(), body.size());
		}
		else
		{
			packet = readLogin(id, body, os);
			if (encryptionActivated_)
				return nullptr; // the caller wraps both streams before the next read
		}
		if (packet != nullptr)
			return packet;
	}
	return nullptr;
}

std::unique_ptr<Packet> Connection17::readLogin(uint32_t id, const std::vector<uint8_t> &body, std::ostream &os)
{
	ByteCursor c(body.data(), body.size());
	switch (id)
	{
	case 0x00: // S00PacketDisconnect
		return kick(readString(c, 32767));
	case 0x01: // S01PacketEncryptionRequest: byte arrays with a short length
	{
		encryption_ = std::make_unique<EncryptionAdapter_189>();
		if (!encryption_->setupEncryption(body.data(), body.size(), true))
			throw std::runtime_error("Failed to process encryption request");
		if (!MicrosoftAccounts::hasAccount())
			throw std::runtime_error("Online-mode server requires a signed-in Microsoft account");
		std::string error;
		if (!MicrosoftAccounts::ensureFreshToken(error) ||
		    !MicrosoftAccounts::joinServer(encryption_->sessionHash(), error))
			throw std::runtime_error("Online-mode session join failed: " + error);
		const std::vector<uint8_t> &response = encryption_->encryptionResponse();
		// Last plain packet: the cipher starts right after it, in both directions.
		if (!writeNettyFrame(os, kNoCompression, 0x01, response.data(), response.size(), true))
			throw std::runtime_error("Failed to write encryption response");
		encryptionActivated_ = true;
		return nullptr;
	}
	case 0x02: // S02PacketLoginSuccess
		(void)readString(c, 36); // UUID
		(void)readString(c, 16); // name
		state_.store(State::Play, std::memory_order_release);
		// The rest of the client still waits for the 1.5.2 login milestones: an empty
		// Packet252SharedKey tells NetClientHandler the login is done.
		return std::make_unique<Packet252SharedKey>();
	default:
		throw std::runtime_error("Bad packet id " + std::to_string(id));
	}
}

} // namespace java17
} // namespace protocol
