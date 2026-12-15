#include "Packet62LevelSound.h"

#include "NetHandler.h"

void Packet62LevelSound::readPacketData(std::istream &is)
{
	soundName = readString(is, 32);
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
