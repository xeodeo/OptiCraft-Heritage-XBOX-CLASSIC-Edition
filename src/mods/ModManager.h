#pragma once

#include "java/Type.h"
#include "IMod.h"
#include "OchPackReader.h"
#include <vector>
#include <string>
#include <memory>

class Minecraft;
class GuiContainer;
class GuiIngame;
class Entity;
class IRecipe;

struct CompiledModInfo
{
    std::string id;
    std::string name;
    std::string version;
    std::string author;
    std::string description;
    bool builtIn = true;
    bool installed = true;
    bool enabled = false;
    bool removable = false;
    bool hasConfig = false;
};

class ModManager
{
public:
    static ModManager &getInstance();

    void init(Minecraft *mc);
    void shutdown();

    void registerMod(std::unique_ptr<IMod> mod);
    const std::vector<std::unique_ptr<IMod>> &getMods() const { return mods; }
    std::vector<std::unique_ptr<IMod>> &getMods() { return mods; }

    IMod *getMod(const std::string &id);
    bool isModEnabled(const std::string &id);
    void setModEnabled(const std::string &id, bool enabled);

    // Store / Catalog API (compiled internal mods + optional local mods/catalog.txt)
    std::vector<CompiledModInfo> getCatalogEntries() const;

    // .ochpack Pack Management
    void scanAndLoadPacks();
    std::string getInstalledModVersion(const std::string &id) const;
    bool installModPack(const std::string &sourcePath, std::string &outError);
    bool deleteMod(const std::string &id);
    std::string getGameModsDir() const;

    // Per-world mod detector (encargo 115): "id@version;..." of the enabled mods, the game
    // version written to level.dat, and which mods change the world (creatures, blocks...).
    std::string getEnabledModsSignature() const;
    static const char *gameVersion();
    static bool isWorldContentMod(const std::string &id);

    // Content ownership & active-mod gating (encargo 115 point 1: true disable without data loss).
    static const char *getOwnerModForBlock(int_t blockId);
    static const char *getOwnerModForItem(int_t itemId);
    static const char *getOwnerModForEntityId(const std::string &entityId);
    static const char *getOwnerModForEntity(const Entity *entity);
    static bool isBlockAllowed(int_t blockId);
    static bool isItemAllowed(int_t itemId);
    static bool isEntityIdAllowed(const std::string &entityId);
    static bool isEntityAllowed(const Entity *entity);
    static bool isRecipeAllowed(IRecipe *recipe);

    // Persistence: saves/loads enabled states to/from mods.txt
    void load();
    void save();

    // Dispatched events to all enabled mods
    void onTick();
    void onRenderGameOverlay(GuiIngame *gui, int_t screenWidth, int_t screenHeight, float_t partialTick);
    void onDrawContainer(GuiContainer *container, int_t mouseX, int_t mouseY);
    bool onContainerMouseClicked(GuiContainer *container, int_t x, int_t y, int_t button);
    bool onContainerKeyTyped(char_t c, int_t key);
    void onChatMessageReceived(const std::string &message);

private:
    ModManager();
    ~ModManager();
    ModManager(const ModManager &) = delete;
    ModManager &operator=(const ModManager &) = delete;

    std::string getConfigPath() const;
    std::string getExtraCatalogPath() const;

    Minecraft *mc;
    std::vector<std::unique_ptr<IMod>> mods;
    bool initialized;
};
