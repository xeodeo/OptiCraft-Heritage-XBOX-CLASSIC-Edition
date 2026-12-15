#pragma once

#include "Packet.h"

class NetHandler;

// net.minecraft.src.Packet2ClientProtocol (Java 1.5.2, protocol 61).
// Replaces 1.2.5's Packet2Handshake as the opening C->S login packet.
class Packet2ClientProtocol : public Packet
{
public:
	Packet2ClientProtocol() = default;
	Packet2ClientProtocol(int_t protocolVersion, const jstring &username,
	                      const jstring &serverHost, int_t serverPort);

	void readPacketData(std::istream &is) override;
	void writePacketData(std::ostream &os) override;
	void processPacket(NetHandler &nethandler) override;
	int_t getPacketSize() override;

	int_t protocolVersion = 61;
	jstring username;
	jstring serverHost;
	int_t serverPort = 25565;
};
