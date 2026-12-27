#pragma once

// Horses through the protocol translators (encargo 212). Shared value mapping from the
// 1.8 .. 26.x server layouts to Java 1.6.4's EntityHorse DataWatcher, which the client
// reads when Packet::hasHorseWire() is on:
//   6 float health, 12 int age (baby < 0), 16 int flags, 19 byte type, 20 int variant,
//   21 string owner, 22 int armor (0 none, 1 iron, 2 gold, 3 diamond).
// Java 1.6.4 flag bits: 2 tame, 4 saddle, 8 chest, 16 bred, 32 eating, 64 rearing,
// 128 mouth open. 1.8 - 1.10 use exactly those; 1.11+ (AbstractHorse) drops the chest bit
// (it became its own boolean on donkeys/mules) and shifts the rest down by one.
// Pure functions, no state: every translator keeps its own per-entity state.

#include <cstdint>
#include <string>

namespace protocol
{
namespace horsewire
{

// Java 1.6.4 EntityHorse types.
enum : uint8_t
{
	kHorse = 0,
	kDonkey = 1,
	kMule = 2,
	kZombieHorse = 3,
	kSkeletonHorse = 4,
};

// Native 1.6.4 EntityList id of EntityHorse.
constexpr uint8_t kNativeHorseMobId = 100;

// Java 1.6.4 DataWatcher slots of EntityHorse (and the float health of EntityLivingBase).
constexpr uint8_t kSlotHealth = 6;
constexpr uint8_t kSlotAge = 12;
constexpr uint8_t kSlotFlags = 16;
constexpr uint8_t kSlotType = 19;
constexpr uint8_t kSlotVariant = 20;
constexpr uint8_t kSlotArmor = 22;

// 1.11+ AbstractHorse flags (0x02 tame, 0x04 saddle, 0x08 bred, 0x10 eating,
// 0x20 rearing, 0x40 mouth) plus the separate chest boolean -> 1.6.4 flags.
inline int32_t flagsFromModern(uint8_t modern, bool chested)
{
	int32_t f = modern & 0x06;           // tame, saddle: same bits
	f |= (modern & 0x78) << 1;           // bred, eating, rearing, mouth: one bit up
	if (chested)
		f |= 0x08;
	return f;
}

// 1.6.4 horse armor from a native item id (Item.horseArmorIron/Gold/Diamond 417-419).
inline int32_t armorFromNativeItem(int itemId)
{
	switch (itemId)
	{
	case 417: return 1;
	case 418: return 2;
	case 419: return 3;
	default: return 0;
	}
}

// Window title key of the horse inventory (Java 1.6.4 EntityHorse.getEntityName keys);
// sent with useProvidedWindowTitle = false so the client translates it.
inline const char *windowTitleKey(uint8_t type)
{
	switch (type)
	{
	case kDonkey: return "entity.donkey.name";
	case kMule: return "entity.mule.name";
	case kZombieHorse: return "entity.zombiehorse.name";
	case kSkeletonHorse: return "entity.skeletonhorse.name";
	default: return "entity.horse.name";
	}
}

// Server attribute name -> the 1.6.4 name the client registered, or "" to drop it.
// 1.8 - 1.15: "generic.movementSpeed", "horse.jumpStrength", "generic.maxHealth".
// 1.16+: "minecraft:generic.movement_speed", "minecraft:horse.jump_strength"...
// 1.21.2+: "minecraft:movement_speed", "minecraft:jump_strength", "minecraft:max_health".
inline std::string attributeName164(std::string name)
{
	if (name.compare(0, 10, "minecraft:") == 0)
		name.erase(0, 10);
	if (name == "generic.movementSpeed" || name == "generic.movement_speed" || name == "movement_speed")
		return "generic.movementSpeed";
	if (name == "horse.jumpStrength" || name == "horse.jump_strength" || name == "generic.jump_strength" ||
	    name == "jump_strength")
		return "horse.jumpStrength";
	if (name == "generic.maxHealth" || name == "generic.max_health" || name == "max_health")
		return "generic.maxHealth";
	return std::string();
}

} // namespace horsewire
} // namespace protocol
