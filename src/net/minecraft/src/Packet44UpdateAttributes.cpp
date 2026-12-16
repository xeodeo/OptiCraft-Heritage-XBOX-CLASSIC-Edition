#include "Packet44UpdateAttributes.h"
#include "NetHandler.h"

#include <stdexcept>

namespace
{
// Vanilla sends at most a handful of attributes with 0-3 modifiers each. A corrupt or
// hostile count must not make a 64 MB console reserve memory for millions of entries,
// so anything past these bounds is treated as a broken stream (Java would OOM instead).
constexpr int_t kMaxAttributes = 64;
constexpr int_t kMaxModifiers = 64;
}

void Packet44UpdateAttributes::readPacketData(std::istream &is)
{
	entityId = IOUtil::readInt(is);
	const int_t count = IOUtil::readInt(is);
	if (count < 0 || count > kMaxAttributes)
		throw std::runtime_error("Packet44 attribute count out of range: " + std::to_string(count));
	snapshots.clear();
	snapshots.reserve(static_cast<std::size_t>(count));
	for (int_t i = 0; i < count; ++i)
	{
		Snapshot snap;
		snap.name = readString(is, 64);
		snap.baseValue = IOUtil::readDouble(is);
		const short_t modifierCount = IOUtil::readShort(is);
		if (modifierCount < 0 || modifierCount > kMaxModifiers)
			throw std::runtime_error("Packet44 modifier count out of range");
		snap.modifiers.reserve(static_cast<std::size_t>(modifierCount));
		for (short_t m = 0; m < modifierCount; ++m)
		{
			const long_t most = IOUtil::readLong(is);
			const long_t least = IOUtil::readLong(is);
			const double amount = IOUtil::readDouble(is);
			const int_t operation = IOUtil::readByte(is);
			// Java names them all "Unknown synced attribute modifier"; the name is never
			// shown, so an empty string saves an allocation per modifier.
			snap.modifiers.emplace_back(AttributeUuid(most, least), std::string(), amount, operation);
		}
		snapshots.push_back(std::move(snap));
	}
}

void Packet44UpdateAttributes::writePacketData(std::ostream &os)
{
	IOUtil::writeInt(os, entityId);
	IOUtil::writeInt(os, static_cast<int_t>(snapshots.size()));
	for (const Snapshot &snap : snapshots)
	{
		writeString(snap.name, os);
		IOUtil::writeDouble(os, snap.baseValue);
		IOUtil::writeShort(os, static_cast<int_t>(snap.modifiers.size()));
		for (const AttributeModifier &mod : snap.modifiers)
		{
			IOUtil::writeLong(os, mod.getID().most);
			IOUtil::writeLong(os, mod.getID().least);
			IOUtil::writeDouble(os, mod.getAmount());
			IOUtil::writeByte(os, mod.getOperation());
		}
	}
}

void Packet44UpdateAttributes::processPacket(NetHandler &nethandler)
{
	nethandler.handleUpdateAttributes(*this);
}

int_t Packet44UpdateAttributes::getPacketSize()
{
	return 8 + static_cast<int_t>(snapshots.size()) * 24;
}
