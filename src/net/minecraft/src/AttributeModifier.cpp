#include "AttributeModifier.h"

#include <atomic>
#include <cctype>

namespace
{
int hexNibble(char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return 10 + (c - 'a');
	if (c >= 'A' && c <= 'F')
		return 10 + (c - 'A');
	return -1;
}
}

AttributeUuid AttributeUuid::fromString(const char *uuidStr)
{
	if (uuidStr == nullptr)
		return AttributeUuid();

	uint64_t hi = 0;
	uint64_t lo = 0;
	int nibbles = 0;
	for (const char *p = uuidStr; *p != '\0' && nibbles < 32; ++p)
	{
		if (*p == '-')
			continue;
		int v = hexNibble(*p);
		if (v < 0)
			break;
		if (nibbles < 16)
			hi = (hi << 4) | static_cast<uint64_t>(v);
		else
			lo = (lo << 4) | static_cast<uint64_t>(v);
		++nibbles;
	}
	return AttributeUuid(static_cast<int64_t>(hi), static_cast<int64_t>(lo));
}

AttributeUuid AttributeUuid::randomUuid()
{
	// SplitMix64 counter-based generator: deterministic uniqueness without heap/RNG state overhead.
	static std::atomic<uint64_t> counter{0x9E3779B97F4A7C15ULL};
	auto next64 = [&]() -> uint64_t {
		uint64_t z = counter.fetch_add(0x9E3779B97F4A7C15ULL, std::memory_order_relaxed);
		z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
		z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
		return z ^ (z >> 31);
	};
	uint64_t hi = (next64() & 0xFFFFFFFFFFFF0FFFULL) | 0x0000000000004000ULL;
	uint64_t lo = (next64() & 0x3FFFFFFFFFFFFFFFULL) | 0x8000000000000000ULL;
	return AttributeUuid(static_cast<int64_t>(hi), static_cast<int64_t>(lo));
}

AttributeModifier::AttributeModifier(const std::string &nameIn, double amountIn, int_t operationIn)
	: AttributeModifier(AttributeUuid::randomUuid(), nameIn, amountIn, operationIn)
{
}

AttributeModifier::AttributeModifier(const AttributeUuid &idIn, const std::string &nameIn, double amountIn, int_t operationIn)
	: id(idIn), name(nameIn), amount(amountIn), operation(operationIn), saved(true)
{
	if (operation < 0)
		operation = 0;
	else if (operation > 2)
		operation = 2;
}
