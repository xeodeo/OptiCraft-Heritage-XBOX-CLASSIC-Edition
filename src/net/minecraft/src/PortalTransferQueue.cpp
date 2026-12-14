#include "PortalTransferQueue.h"

#include "NBTTagCompound.h"
#include "NBTTagList.h"
#include "platform/Log.h"

PortalTransferQueue::PortalTransferQueue(const std::string &name)
	: MapDataBase(name)
{
}

PortalTransferQueue::~PortalTransferQueue() = default;

MapDataBase *PortalTransferQueue::create(const std::string &name)
{
	return new PortalTransferQueue(name);
}

std::size_t PortalTransferQueue::countForDimension(int_t dimension) const
{
	std::size_t count = 0;
	for (const PendingPortalEntity &entry : pending)
	{
		if (entry.targetDimension == dimension)
			++count;
	}
	return count;
}

bool PortalTransferQueue::hasPendingForDimension(int_t dimension) const
{
	for (const PendingPortalEntity &entry : pending)
	{
		if (entry.targetDimension == dimension)
			return true;
	}
	return false;
}

bool PortalTransferQueue::enqueue(PendingPortalEntity entry)
{
	if (entry.entityNbt == nullptr)
		return false;
	if (countForDimension(entry.targetDimension) >= kMaxPendingPerDimension)
		return false;
	pending.push_back(std::move(entry));
	markDirty();
	return true;
}

void PortalTransferQueue::readFromNBT(NBTTagCompound *nbttagcompound)
{
	pending.clear();
	if (nbttagcompound == nullptr || !nbttagcompound->hasKey("Pending"))
		return;

	NBTTagList *list = nbttagcompound->getTagList("Pending");
	if (list == nullptr)
		return;

	const int_t count = list->tagCount();
	for (int_t i = 0; i < count; ++i)
	{
		NBTTagCompound *item = dynamic_cast<NBTTagCompound *>(list->tagAt(i));
		if (item == nullptr || !item->hasKey("Entity"))
			continue;

		NBTTagCompound *entityTag = item->getCompoundTag("Entity");
		if (entityTag == nullptr || entityTag->getString("id").empty())
			continue;

		PendingPortalEntity entry;
		entry.targetDimension = item->getInteger("TargetDim");
		entry.sourceDimension = item->getInteger("SourceDim");
		entry.destX = item->getDouble("DestX");
		entry.destY = item->getDouble("DestY");
		entry.destZ = item->getDouble("DestZ");
		entry.rotationYaw = item->getFloat("Yaw");
		entry.rotationPitch = item->getFloat("Pitch");
		entry.portalCooldown = item->hasKey("Cooldown") ? item->getInteger("Cooldown") : 900;
		entry.teleportDirection = item->getInteger("TeleportDir");
		entry.entityNbt.reset(dynamic_cast<NBTTagCompound *>(entityTag->copy()));
		if (entry.entityNbt == nullptr)
			continue;

		if (countForDimension(entry.targetDimension) >= kMaxPendingPerDimension)
		{
			MC_LOG_WARN("portal", "discarding saved portal entry %s for dim %d (limit %u reached)\n",
			            entry.entityNbt->getString("id").c_str(),
			            static_cast<int>(entry.targetDimension),
			            static_cast<unsigned>(kMaxPendingPerDimension));
			continue;
		}
		pending.push_back(std::move(entry));
	}
}

void PortalTransferQueue::writeToNBT(NBTTagCompound *nbttagcompound)
{
	if (nbttagcompound == nullptr)
		return;

	NBTTagList *list = new NBTTagList();
	for (const PendingPortalEntity &entry : pending)
	{
		if (entry.entityNbt == nullptr)
			continue;
		NBTTagCompound *entityCopy = dynamic_cast<NBTTagCompound *>(entry.entityNbt->copy());
		if (entityCopy == nullptr)
			continue;

		NBTTagCompound *item = new NBTTagCompound();
		item->setInteger("TargetDim", entry.targetDimension);
		item->setInteger("SourceDim", entry.sourceDimension);
		item->setDouble("DestX", entry.destX);
		item->setDouble("DestY", entry.destY);
		item->setDouble("DestZ", entry.destZ);
		item->setFloat("Yaw", entry.rotationYaw);
		item->setFloat("Pitch", entry.rotationPitch);
		item->setInteger("Cooldown", entry.portalCooldown);
		item->setInteger("TeleportDir", entry.teleportDirection);
		item->setCompoundTag("Entity", entityCopy);
		list->appendTag(item);
	}
	nbttagcompound->setTag("Pending", list);
}
