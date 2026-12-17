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
	hasVehiclePos = false;
	if (!Packet::isWire78() && Packet::hasHorseWire())
	{
		hasVehiclePos = IOUtil::readBoolean(is);
		if (hasVehiclePos)
		{
			vehicleX = IOUtil::readDouble(is);
			vehicleY = IOUtil::readDouble(is);
			vehicleZ = IOUtil::readDouble(is);
			vehicleYaw = IOUtil::readFloat(is);
			vehiclePitch = IOUtil::readFloat(is);
			vehicleOnGround = IOUtil::readBoolean(is);
		}
	}
}

void Packet27PlayerInput::writePacketData(std::ostream &os)
{
	IOUtil::writeFloat(os, strafe);
	IOUtil::writeFloat(os, forward);
	IOUtil::writeBoolean(os, jump);
	IOUtil::writeBoolean(os, sneak);
	// The translators read the client's packets back from these bytes; a native 78 server
	// must get exactly Java's 10 bytes, so the vehicle tail exists only on a translator.
	if (!Packet::isWire78() && Packet::hasHorseWire())
	{
		IOUtil::writeBoolean(os, hasVehiclePos);
		if (hasVehiclePos)
		{
			IOUtil::writeDouble(os, vehicleX);
			IOUtil::writeDouble(os, vehicleY);
			IOUtil::writeDouble(os, vehicleZ);
			IOUtil::writeFloat(os, vehicleYaw);
			IOUtil::writeFloat(os, vehiclePitch);
			IOUtil::writeBoolean(os, vehicleOnGround);
		}
	}
}

void Packet27PlayerInput::processPacket(NetHandler &nethandler)
{
	// Server-bound only; the client never receives it.
	(void)nethandler;
}

int_t Packet27PlayerInput::getPacketSize()
{
	return (!Packet::isWire78() && Packet::hasHorseWire()) ? (hasVehiclePos ? 44 : 11) : 10;
}
