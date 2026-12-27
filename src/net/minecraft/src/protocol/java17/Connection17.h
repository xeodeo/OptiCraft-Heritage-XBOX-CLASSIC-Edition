#pragma once

// Java 1.7.10 connection (protocol 5), read and written natively: bytes to Packet objects and
// back, without the Java 1.6.4 byte dialect the 1.7 adapter goes through
// (PreFlatteningAdapter). It is an IProtocolAdapter so NetworkManager drives it, encryption
// switch included, like any other connection.
//
// States as in net.minecraft.network.EnumConnectionState. The status one (server list ping)
// is not here: pollNettySlp already speaks it for every Netty version.

#include "protocol/ProtocolAdapter.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace protocol
{
namespace java17
{

class Connection17 final : public IProtocolAdapter
{
public:
	Connection17(const std::string &host, int port);
	~Connection17() override;

	int targetProtocolId() const override;
	ProtocolCapabilities capabilities() const override;
	void writeTranslated(Packet *packet, std::ostream &os) override;
	std::unique_ptr<Packet> readTranslated(std::istream &is, std::ostream &os) override;
	bool pollEncryptionActivated() override;
	EncryptionAdapter_189 *encryption() override { return encryption_.get(); }

	// The Packet objects carry what a Java 1.6.4 connection would: same metadata layout, chat,
	// float health and horses.
	int wireDialect() const override { return 78; }
	int horseWire() const override { return 1; }
	bool java17() const override { return true; }

private:
	enum class State
	{
		Handshake,
		Login,
		Play
	};

	void startLogin(const std::string &username, std::ostream &os);
	std::unique_ptr<Packet> readLogin(uint32_t id, const std::vector<uint8_t> &body, std::ostream &os);

	std::string host_;
	int port_ = 25565;
	// Written by one network thread, read by the other.
	std::atomic<State> state_{State::Handshake};
	std::unique_ptr<EncryptionAdapter_189> encryption_;
	bool encryptionActivated_ = false; // reader thread only
};

} // namespace java17
} // namespace protocol
