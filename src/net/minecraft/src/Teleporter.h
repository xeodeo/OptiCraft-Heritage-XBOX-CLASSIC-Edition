#pragma once

#include "java/Random.h"
#include "java/Type.h"

#include <map>
#include <utility>

class Entity;
class ISaveHandler;
class World;

struct PortalPosition
{
	int_t posX;
	int_t posY;
	int_t posZ;
	long_t lastUpdateTime;
};

// net.minecraft.src.Teleporter
class Teleporter
{
public:
	Teleporter();

	void placeInPortal(World *world, Entity *entity);
	bool placeInExistingPortal(World *world, Entity *entity);
	// Loaded-chunk-only portal placement for deferred non-player portal transfers.
	// Unlike placeInExistingPortal (which calls World::getBlockId across +/-128
	// blocks and would synchronously generate hundreds of chunks on consoles),
	// this scans only already-loaded chunks via ExtendedBlockStorage and only
	// builds a new portal if allowCreatePortal is true and its +/-20 block
	// footprint is already loaded.
	bool placeQueuedEntityInPortal(World *world, Entity *entity, bool allowCreatePortal);
	bool createPortal(World *world, Entity *entity);
	void removeStalePortalLocations(long_t worldTime);
	void clearDestinationCoordinateCache();
	void tick(long_t totalWorldTime);

private:
	bool findNearestPortalInLoadedChunks(World *world, double targetX, double targetY, double targetZ,
	                                     int_t radius, int_t &outX, int_t &outY, int_t &outZ);
	void placeEntityAtPortalCoords(World *world, Entity *entity, int_t portalX, int_t portalY, int_t portalZ);
	Random field_4232_a;
	ISaveHandler *cacheSaveHandler = nullptr;
	long_t currentWorldTime = 0;
	std::map<std::pair<int_t, long_t>, PortalPosition> destinationCoordinateCache;
};
