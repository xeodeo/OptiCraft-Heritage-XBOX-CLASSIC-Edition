#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "MapDataBase.h"
#include "java/Type.h"

class NBTTagCompound;

// Pending non-player entity waiting to materialize in another dimension.
// WHY: Java 1.5.2 keeps all WorldServer dimensions loaded at once, so
// Entity.travelToDimension immediately spawns the entity in the target world.
// OptiCraft keeps only one dimension in RAM (64 MB Xbox / 32 MB PS2), so when
// a mob, item, arrow, or minecart crosses a Nether portal we serialize its NBT
// here, persist it via MapStorage ("data/portal_queue.dat"), and spawn it in
// the destination portal once that dimension and its destination area load.
struct PendingPortalEntity
{
	int_t targetDimension = 0;
	int_t sourceDimension = 0;
	double destX = 0.0;
	double destY = 0.0;
	double destZ = 0.0;
	float rotationYaw = 0.0f;
	float rotationPitch = 0.0f;
	int_t portalCooldown = 900;
	int_t teleportDirection = 0;
	std::unique_ptr<NBTTagCompound> entityNbt;
};

class PortalTransferQueue : public MapDataBase
{
public:
	static constexpr const char *kStorageName = "portal_queue";
	// Bound RAM footprint on 64 MB / 32 MB consoles: only serialized NBT trees
	// are held (no live Entity/DataWatcher objects), capped per target dimension.
	static constexpr std::size_t kMaxPendingPerDimension = 64;

	explicit PortalTransferQueue(const std::string &name = kStorageName);
	~PortalTransferQueue() override;

	static MapDataBase *create(const std::string &name);

	std::size_t countForDimension(int_t dimension) const;
	bool hasPendingForDimension(int_t dimension) const;
	bool enqueue(PendingPortalEntity entry);

	std::vector<PendingPortalEntity> &entries() { return pending; }
	const std::vector<PendingPortalEntity> &entries() const { return pending; }

	void readFromNBT(NBTTagCompound *nbttagcompound) override;
	void writeToNBT(NBTTagCompound *nbttagcompound) override;

private:
	std::vector<PendingPortalEntity> pending;
};
