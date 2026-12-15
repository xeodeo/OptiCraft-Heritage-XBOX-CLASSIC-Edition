#pragma once

#include "Packet.h"
#include <vector>

class NetHandler;

// net.minecraft.src.Packet252SharedKey (Java 1.5.2, protocol 61).
// C->S carries RSA-encrypted shared secret + verify token; S->C carries two empty
// byte arrays confirming AES-128-CFB8 activation (TcpConnection.java:105,190).
class Packet252SharedKey : public Packet
{
public:
	Packet252SharedKey() = default;
	Packet252SharedKey(std::vector<byte_t> encryptedSecret, std::vector<byte_t> encryptedToken);

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	std::vector<byte_t> sharedSecret;
	std::vector<byte_t> verifyToken;
};
