#pragma once

#include <string>
#include <vector>

class ModelBiped;

struct SkinEntry
{
    std::string id;          // Internal ID, e.g. "LegacySteve", "pack:Halo:Master_Chief", "custom_Goku"
    std::string name;        // Display name, e.g. "Steve", "Master Chief", "Goku"
    std::string skinPath;    // 64x64 or full skin path
    std::string modelPath;   // texture the game binds: 64x64 (ModelPlayer) or 64x32 (ModelBiped)
    std::string frontPath;   // 16x32 2D front preview path (or empty if custom)
    bool isCustom = false;
    std::string filePath;    // Source file path on disk
};

struct SkinPack
{
    std::string folder;      // e.g. "Halo", "MassEffect", "Skyrim"
    std::string name;        // Display name, e.g. "Halo", "Mass Effect", "Skyrim"
    std::vector<SkinEntry> skins;
};

class SkinManager
{
public:
    static void init();
    static void scanCustomSkins();

    // Pack / Tab support
    static int getPackCount();
    static std::string getPackName(int packIndex);
    static const std::vector<SkinEntry>& getSkinsForPack(int packIndex);
    static int getSkinCountForPack(int packIndex);
    static const SkinEntry* getSkin(int packIndex, int skinIndex);

    static int getSelectedPackIndex();
    static void setSelectedPackIndex(int packIndex);

    // Custom skin management
    static std::string getSkinsDir();
    static int getCustomPackIndex();
    static bool convertSkinToRetro32(const unsigned char *pngBytes, std::size_t pngLen,
                                     std::vector<unsigned char> &outRgba64x32,
                                     int &outSrcW, int &outSrcH, bool &outWasSlim,
                                     std::string &outError);
    // Same, but to the 64x64 layout the game draws with ModelPlayer (64x32
    // skins converted like Minecraft 1.8, second layer kept).
    static bool convertSkinTo64(const unsigned char *pngBytes, std::size_t pngLen,
                                std::vector<unsigned char> &outRgba64x64,
                                int &outSrcW, int &outSrcH, bool &outWasSlim,
                                std::string &outError);
    // True when a 64x64 skin texture has slim (3 px, "Alex") arms. Cached per
    // path; the first call for a path decodes the image once.
    static bool isSlimSkinTexture(const std::string &path);
    static bool saveDownloadedSkin(const std::string &username,
                                   const std::vector<unsigned char> &rawPng,
                                   bool applyImmediately,
                                   bool forPlayer2,
                                   std::string &outSkinId,
                                   std::string &outError);
    static bool installCustomSkin(const std::string &sourcePath, const std::string &skinName, std::string &outError);
    static bool deleteCustomSkin(const std::string &id);
    static const std::vector<SkinEntry>& getCustomSkins();

    // Backward-compatible methods operating on current pack
    static const std::vector<SkinEntry>& getSkins();
    static int getSkinCount();
    static const SkinEntry* getSkin(int index);
    static const SkinEntry* getSkinById(const std::string& id);
    static int getIndexById(const std::string& id);

    static std::string getSelectedSkinId();
    static void setSelectedSkinId(const std::string& id);
    static int getSelectedIndex();
    static void setSelectedIndex(int index);

    // Player 2 skin support
    static std::string getSelectedSkinIdP2();
    static void setSelectedSkinIdP2(const std::string& id);
    static std::string getPlayer2SkinTexture();

    // Returns the texture path for the player model (e.g. "/skins/LegacySteve_32.png" or custom path)
    static std::string getActiveSkinTexture();
    static std::string getDefaultSkinTexture();

    // Renders 4J LCE custom SKIN_BOX geometry for pack skins whose standard
    // 64x32 limb UVs were cleared in favour of custom boxes (Halo: Doctor
    // Halsey, Kat, Drone). Fast early-out for all other textures.
    static void renderLceSkinBoxes(const std::string &texPath, const ModelBiped *model,
                                   float scale, bool rightArmOnly = false);
};
