#pragma once

#include <iostream>
#include <cstddef>
#include <vector>

class NBTTagCompound;

// net.minecraft.src.CompressedStreamTools
class CompressedStreamTools
{
public:
    static NBTTagCompound* readGzippedCompound(std::istream &is);
    static NBTTagCompound* readCompressed(std::istream &is); // alias for readGzippedCompound
    static void writeGzippedCompoundToOutputStream(NBTTagCompound *compound, std::ostream &os);
    static std::vector<char> compress(NBTTagCompound *compound);
    static NBTTagCompound* decompress(const std::vector<char> &compressed);

    // Raw gzip helpers for callers that edit NBT bytes without building a tree
    // (MapGenStructureData merges data/<Structure>.dat this way). gunzip
    // returns false on a corrupt stream or when the output would pass maxOut.
    static bool gunzipBytes(const std::vector<char> &compressed, std::vector<char> &out, std::size_t maxOut);
    static std::vector<char> gzipBytes(const std::vector<char> &raw);

    // Read/write NBT without gzip (used by McRegionChunkLoader via RegionFile)
    static NBTTagCompound* readCompound(std::istream &is);
    static void writeCompound(NBTTagCompound *compound, std::ostream &os);
};
