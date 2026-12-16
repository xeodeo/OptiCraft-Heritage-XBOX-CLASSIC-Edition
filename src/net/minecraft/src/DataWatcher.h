#pragma once

#include <map>
#include <vector>
#include <any>
#include <iostream>
#include "java/Type.h"
#include "java/HashSet.h"
#include "platform/PlatformConfig.h"

class WatchableObject;
class ItemStack;
class ChunkCoordinates;

struct DataWatcherIdHash
{
    int_t operator()(int_t value) const { return value; }
};

struct DataWatcherIdEqual
{
    bool operator()(int_t lhs, int_t rhs) const { return lhs == rhs; }
};

// net.minecraft.src.DataWatcher
class DataWatcher
{
public:
    DataWatcher();
    ~DataWatcher();

    void addObject(int_t id, std::any obj);
    void addObjectByDataType(int_t id, int_t type);
    bool hasObject(int_t id) const;

    byte_t getWatchableObjectByte(int_t id);
    short_t getWatchableObjectShort(int_t id);
    int_t getWatchableObjectInt(int_t id);
    float getWatchableObjectFloat(int_t id);
    std::string getWatchableObjectString(int_t id);
    ItemStack *getWatchableObjectItemStack(int_t id);

    void updateObject(int_t id, std::any obj);
    void setObjectWatched(int_t id);

    static void writeObjectsInListToStream(const std::vector<WatchableObject*> &list, std::ostream &os);
    void writeWatchableObjects(std::ostream &os);

    static std::vector<WatchableObject*> readWatchableObjects(std::istream &is);
    void updateWatchedObjectsFromList(const std::vector<WatchableObject*> &list);
    // idRemap (32 entries, -1 = drop) renames incoming slot ids before they are applied:
    // proto 61 servers send the 1.5.2 living layout, our entities use the 1.6.4 one.
    void updateWatchedObjectsFromList(const std::vector<WatchableObject*> &list, const signed char *idRemap);

private:
    static void writeWatchableObject(std::ostream &os, WatchableObject *obj);
    static int_t getTypeId(const std::any &obj);
#if PLATFORM_PS2
    WatchableObject *findFastSlot(int_t id) const
    {
        return (id >= 0 && id < 32) ? fastSlots[id] : nullptr;
    }

    WatchableObject *fastSlots[32]{};
#endif
    std::map<int_t, WatchableObject*> watchedObjects;
    JavaHashSet<int_t, DataWatcherIdHash, DataWatcherIdEqual> watchedObjectOrder;
    bool objectChanged;
};
