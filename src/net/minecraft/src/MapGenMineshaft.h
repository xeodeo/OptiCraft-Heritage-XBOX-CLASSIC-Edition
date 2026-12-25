#pragma once

#include <map>
#include <string>

#include "MapGenStructure.h"

// net.minecraft.src.MapGenMineshaft
class MapGenMineshaft : public MapGenStructure
{
public:
	// Java 1.6.4 func_143025_a: saved to data/Mineshaft.dat.
	const char *getStructureName() const override { return "Mineshaft"; }
	MapGenMineshaft() = default;
	explicit MapGenMineshaft(const std::map<std::string, std::string> &options);

protected:
	bool canSpawnStructureAtCoords(int_t chunkX, int_t chunkZ) override;
	StructureStart *getStructureStart(int_t chunkX, int_t chunkZ) override;

private:
	// Java 1.7.10 MapGenMineshaft.java:8: 0.004, drawn with nextDouble (the old default path
	// rolled nextInt(100), which put mineshafts elsewhere and shifted populate's RNG).
	double field_82673_e = 0.004;
};
