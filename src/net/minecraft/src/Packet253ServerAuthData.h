#pragma once

#include "Packet.h"
#include <vector>

class NetHandler;

// net.minecraft.src.Packet253ServerAuthData (Java 1.5.2, protocol 61).
// Sent S->C right after Packet2ClientProtocol with serverId ("-" in offline-mode),
// DER-encoded RSA public key, and 4-byte verify token.
class Packet253ServerAuthData : public Packet
{
public:
	Packet253ServerAuthData() = default;

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	jstring serverId;
	std::vector<byte_t> publicKeyDer;
	std::vector<byte_t> verifyToken;
};
