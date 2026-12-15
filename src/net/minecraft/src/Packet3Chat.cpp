#include "Packet3Chat.h"

#include "NetHandler.h"
#include "java/String.h"

Packet3Chat::Packet3Chat(const jstring &s)
{
	if (String::utf16Length(s) > 119)
		message = String::truncateUtf16(s, 119);
	else
		message = s;
}

void Packet3Chat::readPacketData(std::istream &is)
{
	// Java 1.5.2 (proto 61, Packet3Chat.java:10): maxChatLength raised from 119 to 32767.
	message = Packet::readString(is, 32767);
}

void Packet3Chat::writePacketData(std::ostream &os)
{
	Packet::writeString(message, os);
}

void Packet3Chat::processPacket(NetHandler &nethandler)
{
	nethandler.handleChat(*this);
}

int_t Packet3Chat::getPacketSize()
{
	return 2 + String::utf16Length(message) * 2;
}
