#include "Packet27PlayerInput.h"
#include "NetHandler.h"

Packet27PlayerInput::Packet27PlayerInput(float strafe, float forward, bool jump, bool sneak)
	: strafe(strafe), forward(forward), jump(jump), sneak(sneak)
{
}

void Packet27PlayerInput::readPacketData(std::istream &is)
{
	strafe = IOUtil::readFloat(is);
	forward = IOUtil::readFloat(is);
	jump = IOUtil::readBoolean(is);
	sneak = IOUtil::readBoolean(is);
}

void Packet27PlayerInput::writePacketData(std::ostream &os)
{
	IOUtil::writeFloat(os, strafe);
	IOUtil::writeFloat(os, forward);
	IOUtil::writeBoolean(os, jump);
	IOUtil::writeBoolean(os, sneak);
}

void Packet27PlayerInput::processPacket(NetHandler &nethandler)
{
	// Server-bound only; the client never receives it.
	(void)nethandler;
}

int_t Packet27PlayerInput::getPacketSize()
{
	return 10;
}
