#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <unordered_set>
#include <vector>

#include "java/Type.h"
#include "platform/Mutex.h"

class StructureStart;

// net.minecraft.src.MapGenStructureData (Java 1.6.4)
//
// Java keeps the whole data/<Name>.dat compound in memory (every structure the
// world ever generated) and rewrites it on each save. That does not fit an
// infinite world in 64 MB, so this keeps:
//   - the set of chunk keys already in the file (8 bytes each),
//   - the starts touched since the last save, already serialized to raw NBT,
// and on save merges those into the file without building an NBT tree for the
// entries it keeps: they are copied byte for byte. The file is the same one
// Java 1.6.4 writes and reads ({"data":{"Features":{"[x,z]":start,...}}}).
class MapGenStructureData
{
public:
	MapGenStructureData(const char *name, const std::string &filePath);

	// Whether a start for this source chunk was saved before (file or pending).
	bool knows(ulong_t key);

	// MapGenStructure.func_143026_a: (re)serializes the start under "[x,z]".
	void record(ulong_t key, int_t chunkX, int_t chunkZ, const StructureStart *start);

	// Lays the saved state of this key over a start rebuilt from the seed.
	bool restore(ulong_t key, StructureStart *start);

	// Writes pending starts into the file. With onlyIfLarge it only does so once
	// the pending bytes pass a threshold, so an autosave stays cheap.
	void flush(bool onlyIfLarge);

private:
	void ensureIndexLocked();
	bool readRawFileLocked(std::vector<char> &raw);

	std::string name;
	std::string filePath;
	bool indexed = false;
	std::unordered_set<ulong_t> savedKeys;
	std::map<ulong_t, std::string> pending;
	std::size_t pendingBytes = 0;
	PlatformMutex mutex;
};
