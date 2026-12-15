#include "Packet63WorldParticles.h"

#include "NetHandler.h"
#include "java/String.h"

void Packet63WorldParticles::readPacketData(std::istream &is)
{
	particleName = readString(is, 64);
	posX = IOUtil::readFloat(is);
	posY = IOUtil::readFloat(is);
	posZ = IOUtil::readFloat(is);
	offsetX = IOUtil::readFloat(is);
	offsetY = IOUtil::readFloat(is);
	offsetZ = IOUtil::readFloat(is);
	speed = IOUtil::readFloat(is);
	quantity = IOUtil::readInt(is);
}

void Packet63WorldParticles::writePacketData(std::ostream &os)
{
	writeString(particleName, os);
	IOUtil::writeFloat(os, posX);
	IOUtil::writeFloat(os, posY);
	IOUtil::writeFloat(os, posZ);
	IOUtil::writeFloat(os, offsetX);
	IOUtil::writeFloat(os, offsetY);
	IOUtil::writeFloat(os, offsetZ);
	IOUtil::writeFloat(os, speed);
	IOUtil::writeInt(os, quantity);
}

void Packet63WorldParticles::processPacket(NetHandler &nethandler)
{
	nethandler.handleWorldParticles(*this);
}

int_t Packet63WorldParticles::getPacketSize()
{
	return 64 + 2 * static_cast<int_t>(String::utf16Length(particleName));
}
