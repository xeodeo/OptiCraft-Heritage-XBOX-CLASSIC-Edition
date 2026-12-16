#include "Packet202PlayerAbilities.h"

#include "NetHandler.h"
#include "PlayerCapabilities.h"

Packet202PlayerAbilities::Packet202PlayerAbilities(const PlayerCapabilities *capabilities)
{
	if (capabilities == nullptr)
		return;
	disableDamage = capabilities->disableDamage;
	isFlying = capabilities->isFlying;
	allowFlying = capabilities->allowFlying;
	isCreativeMode = capabilities->isCreativeMode;
	flySpeed = capabilities->flySpeed;
	walkSpeed = capabilities->walkSpeed;
}

void Packet202PlayerAbilities::readPacketData(std::istream &is)
{
	// Java 1.5.2 (proto 61, Packet202PlayerAbilities.java:27-34):
	// 1 bitmask byte + 2 speed bytes (flySpeed, walkSpeed scaled by 255; NOT floats, which arrived in 1.6.1).
	const byte_t flags = IOUtil::readByte(is);
	disableDamage = (flags & 1) > 0;
	isFlying = (flags & 2) > 0;
	allowFlying = (flags & 4) > 0;
	isCreativeMode = (flags & 8) > 0;
	if (Packet::isWire78())
	{
		// Java 1.6.1+ (protocol 73..78): the two speeds are plain floats.
		flySpeed = IOUtil::readFloat(is);
		walkSpeed = IOUtil::readFloat(is);
		return;
	}
	flySpeed = static_cast<float>(static_cast<signed char>(IOUtil::readByte(is))) / 255.0f;
	walkSpeed = static_cast<float>(static_cast<signed char>(IOUtil::readByte(is))) / 255.0f;
}

void Packet202PlayerAbilities::writePacketData(std::ostream &os)
{
	byte_t flags = 0;
	if (disableDamage) flags |= 1;
	if (isFlying) flags |= 2;
	if (allowFlying) flags |= 4;
	if (isCreativeMode) flags |= 8;
	IOUtil::writeByte(os, flags);
	if (Packet::isWire78())
	{
		IOUtil::writeFloat(os, flySpeed);
		IOUtil::writeFloat(os, walkSpeed);
		return;
	}
	IOUtil::writeByte(os, static_cast<byte_t>(static_cast<int_t>(flySpeed * 255.0f)));
	IOUtil::writeByte(os, static_cast<byte_t>(static_cast<int_t>(walkSpeed * 255.0f)));
}

void Packet202PlayerAbilities::processPacket(NetHandler &nethandler)
{
	nethandler.func_50100_a(*this);
}

int_t Packet202PlayerAbilities::getPacketSize()
{
	return Packet::isWire78() ? 9 : 3;
}
