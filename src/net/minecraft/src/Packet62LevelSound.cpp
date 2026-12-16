#include "Packet62LevelSound.h"

#include "NetHandler.h"

void Packet62LevelSound::readPacketData(std::istream &is)
{
	// Java 1.6.4 raised the limit from 32 to 256 (longer 1.6 sound event names); reading
	// with 32 would throw and drop the connection on the first long name.
	soundName = readString(is, Packet::isWire78() ? 256 : 32);
	effectX = IOUtil::readInt(is);
	effectY = IOUtil::readInt(is);
	effectZ = IOUtil::readInt(is);
	volume = IOUtil::readFloat(is);
	pitch = IOUtil::readUnsignedByte(is);
}

void Packet62LevelSound::writePacketData(std::ostream &os)
{
	writeString(soundName, os);
	IOUtil::writeInt(os, effectX);
	IOUtil::writeInt(os, effectY);
	IOUtil::writeInt(os, effectZ);
	IOUtil::writeFloat(os, volume);
	IOUtil::writeByte(os, static_cast<byte_t>(pitch));
}

void Packet62LevelSound::processPacket(NetHandler &nethandler)
{
	nethandler.handleLevelSound(*this);
}

int_t Packet62LevelSound::getPacketSize()
{
	return 24;
}
