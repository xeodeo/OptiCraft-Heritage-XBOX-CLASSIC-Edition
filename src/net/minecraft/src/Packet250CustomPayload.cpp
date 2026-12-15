#include "Packet250CustomPayload.h"

#include <stdexcept>

#include "NetHandler.h"

Packet250CustomPayload *Packet250CustomPayload::make(const jstring &channel, const std::vector<byte_t> &payload)
{
	Packet250CustomPayload *p = new Packet250CustomPayload();
	p->channel = channel;
	p->data = payload;
	p->length = static_cast<int_t>(payload.size());
	return p;
}

void Packet250CustomPayload::readPacketData(std::istream &is)
{
	// Java 1.5.2 (proto 61, Packet250CustomPayload.java:27): max channel length raised from 16 to 20.
	channel = readString(is, 20);
	length = IOUtil::readShort(is);
	if (length <= 0)
	{
		data.clear();
		return;
	}
	if (length >= 32767)
		throw std::runtime_error("Invalid custom payload length: " + std::to_string(length));

	data.resize(static_cast<size_t>(length));
	is.read(reinterpret_cast<char *>(data.data()), length);
	if (!is)
		throw std::runtime_error("Unexpected EOF while reading custom payload");
}

void Packet250CustomPayload::writePacketData(std::ostream &os)
{
	if (length < 0 || length >= 32767)
		throw std::runtime_error("Invalid custom payload length: " + std::to_string(length));
	if (static_cast<size_t>(length) > data.size())
		throw std::runtime_error("Custom payload length exceeds data size");
	writeString(channel, os);
	IOUtil::writeShort(os, length);
	if (length > 0)
	{
		os.write(reinterpret_cast<const char *>(data.data()), static_cast<std::streamsize>(length));
		if (!os)
			throw std::runtime_error("Failed to write custom payload");
	}
}

void Packet250CustomPayload::processPacket(NetHandler &nethandler)
{
	nethandler.handleCustomPayload(*this);
}

int_t Packet250CustomPayload::getPacketSize()
{
	return 4 + static_cast<int_t>(String::toUtf16(channel).size()) * 2 + length;
}
