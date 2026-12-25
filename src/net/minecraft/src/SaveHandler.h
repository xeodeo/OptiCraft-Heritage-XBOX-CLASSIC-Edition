#pragma once

#include "ISaveHandler.h"
#include <string>
#include "java/Type.h"

class WorldProvider;
class WorldInfo;
class IChunkLoader;
class NBTTagCompound;

// net.minecraft.src.SaveHandler
class SaveHandler : public ISaveHandler
{
public:
    SaveHandler(const std::string &baseDir, const std::string &name, bool createPlayers, bool readOnly = false);
    ~SaveHandler() override = default;

    // Experimental Xbox build: while set (only around the in-game autosave,
    // see World::tick), level.dat is gzipped and written on the file IO
    // thread instead of here. Every other save stays synchronous and first
    // waits for a level.dat still on that thread, so an older copy can never
    // land after a newer one.
    static bool asyncLevelWrites;

    WorldInfo* loadWorldInfo() override;
    void checkSessionLock() override;
    IChunkLoader* getChunkLoader(WorldProvider *worldprovider) override;
    void saveWorldInfoAndPlayer(WorldInfo *worldinfo, const std::vector<EntityPlayer *> &players) override;
    void saveWorldInfo(WorldInfo *worldinfo) override;
    std::string getMapFile(const jstring &s) override;
    std::string getSaveDirectoryName() const override;
    std::string getSaveDirectory() const override { return saveDirectory; }
    bool isReadOnly() const override { return readOnly; }

private:
    void writeSessionLock();

    std::string saveDirectory;
    std::string saveDirectoryName;
    std::string playersDirectory;
    std::string dataDirectory;
    long_t sessionTime;
    long_t lastSessionCheckMs = 0; // Xbox: throttle of checkSessionLock() (see .cpp)
    bool readOnly;
};
