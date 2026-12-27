#pragma once

#include <cstddef>
#include <cstdint>

#include "java/Type.h"

// net.minecraft.src.NextTickListEntry
class NextTickListEntry
{
public:
	NextTickListEntry(int_t i, int_t j, int_t k, int_t l);

	bool equals(const NextTickListEntry *nextticklistentry) const;
	int_t hashCode() const;
	NextTickListEntry *setScheduledTime(long_t l);
	int_t comparer(const NextTickListEntry *nextticklistentry) const;
	int_t compareTo(const NextTickListEntry *obj) const;

private:
	static long_t nextTickEntryID;

public:
	int_t xCoord;
	int_t yCoord;
	int_t zCoord;
	int_t blockID;
	long_t scheduledTime = 0;
	int_t priority = 0;
	std::size_t chunkBucketIndex = static_cast<std::size_t>(-1);

	void func_82753_a(int_t p) { priority = p; }

private:
	long_t tickEntryID;
};

// Java TreeSet ordering (compareTo) -> std::set strict-weak-ordering.
struct NextTickListEntryComparator
{
	bool operator()(const NextTickListEntry *a, const NextTickListEntry *b) const
	{
		return a->comparer(b) < 0;
	}
};

// Java HashSet (hashCode/equals) -> std::unordered_set.
struct NextTickListEntryHash
{
	std::size_t operator()(const NextTickListEntry *a) const
	{
		return (std::size_t)a->hashCode();
	}
};

// Same key as hashCode(), spread for std::unordered_set. Java's value is a multiple of 256 and its
// HashMap mixes the bits itself, but MSVC takes the bucket straight from the low bits: every entry
// fell in 1 of 256 buckets, and with a few thousand ticks pending each insert walked a chain of
// hundreds. Only for sets nobody iterates; JavaHashSet needs the real hashCode for its order.
struct NextTickListEntrySpreadHash
{
	std::size_t operator()(const NextTickListEntry *a) const
	{
		std::uint32_t h = (static_cast<std::uint32_t>(a->hashCode()) >> 8) * 0x9E3779B1u;
		h ^= static_cast<std::uint32_t>(a->xCoord) * 0x85EBCA6Bu;
		return h ^ h >> 15;
	}
};

struct NextTickListEntryEqual
{
	bool operator()(const NextTickListEntry *a, const NextTickListEntry *b) const
	{
		return a->equals(b);
	}
};
