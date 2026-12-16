#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "java/Type.h"

// Compact 128-bit UUID value type matching java.util.UUID (most/least significant 64-bit halves),
// avoiding heap-allocated string UUIDs on 64 MB consoles.
struct AttributeUuid
{
	int64_t most = 0;
	int64_t least = 0;

	constexpr AttributeUuid() = default;
	constexpr AttributeUuid(int64_t mostBits, int64_t leastBits) : most(mostBits), least(leastBits) {}

	static AttributeUuid fromString(const char *uuidStr);
	static AttributeUuid randomUuid();

	bool operator==(const AttributeUuid &other) const
	{
		return most == other.most && least == other.least;
	}
	bool operator!=(const AttributeUuid &other) const
	{
		return !(*this == other);
	}
};

// net.minecraft.src.AttributeModifier (Java 1.6.4):
// operation 0 = add amount to base,
// operation 1 = add (base_after_op0 * amount),
// operation 2 = multiply total by (1.0 + amount).
class AttributeModifier
{
public:
	static constexpr int_t OPERATION_ADDITION = 0;
	static constexpr int_t OPERATION_MULTIPLY_BASE = 1;
	static constexpr int_t OPERATION_MULTIPLY_TOTAL = 2;

	AttributeModifier() = default;
	AttributeModifier(const std::string &name, double amount, int_t operation);
	AttributeModifier(const AttributeUuid &id, const std::string &name, double amount, int_t operation);

	const AttributeUuid &getID() const { return id; }
	const std::string &getName() const { return name; }
	int_t getOperation() const { return operation; }
	double getAmount() const { return amount; }
	bool isSaved() const { return saved; }
	AttributeModifier &setSaved(bool saveFlag)
	{
		saved = saveFlag;
		return *this;
	}

	bool operator==(const AttributeModifier &other) const { return id == other.id; }
	bool operator!=(const AttributeModifier &other) const { return id != other.id; }

private:
	AttributeUuid id;
	std::string name;
	double amount = 0.0;
	int_t operation = 0;
	bool saved = true;
};

// Lightweight replacement for Guava Multimap<String, AttributeModifier> returned by Item/ItemStack.
using AttributeModifierList = std::vector<std::pair<std::string, AttributeModifier>>;
