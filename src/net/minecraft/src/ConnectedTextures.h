#pragma once

#include <vector>

#include "java/Type.h"
#include "ConnectedProperties.h"

class Block;
class IBlockAccess;
class RenderEngine;

class ConnectedTextures
{
public:
	static void setRenderEngine(RenderEngine *engine);
	static void update(RenderEngine *engine);
	// update() only ran from RenderEngine::refreshTextures (changing a pack or an OptiFine option),
	// so with the default pack the connected textures never existed after boot. Called with the
	// first world; a no-op once update() has run.
	static void ensureUpdated(RenderEngine *engine) { if (!updated) update(engine); }
	static int_t getConnectedTexture(IBlockAccess *blockAccess, Block *block, int_t x, int_t y, int_t z, int_t side, int_t tileNum);
	static bool isConnectedGlassPanes();
	static int_t getTerrainTextureId();
	static int_t getCtmTextureId();
	static int_t getGlassPaneTexture(bool linkP, bool linkN, bool linkYp, bool linkYn);
	static int_t getReverseGlassPaneTexture(int_t texture);
	// OptiFine 1.7.10 default CTM for stained glass/panes (mcpatcher/ctm/default/<n>_glass_<colour>):
	// white tiles in one texture, tinted with stainedGlassColor. -1 when off.
	static int_t getStainedGlassCtmTexture() { return stainedCtmTexture; }
	static int_t stainedGlassColor(int_t metadata);
	static bool hasBlockCtm(int_t blockId)
	{
		return hasBlockProperties && blockId >= 0 && blockId < static_cast<int_t>(blockProperties.size()) &&
			!blockProperties[static_cast<size_t>(blockId)].empty();
	}

private:
	static RenderEngine *renderEngine;
	static std::vector<std::vector<ConnectedProperties>> blockProperties;
	static std::vector<std::vector<ConnectedProperties>> terrainProperties;
	static bool matchingCtmPng;
	static bool hasBlockProperties;
	static bool hasTerrainProperties;
	static int_t stainedCtmTexture;
	static bool updated;

	static void setupStainedGlassCtm(RenderEngine *engine);

	static void readConnectedProperties(const std::string &prefix, std::vector<std::vector<ConnectedProperties>> &out, int_t defaultConnect);
	static int_t getConnectedTexture(const ConnectedProperties &cp, IBlockAccess *blockAccess, Block *block, int_t x, int_t y, int_t z, int_t side, int_t tileNum);
	static int_t getCtm(const ConnectedProperties &cp, IBlockAccess *access, Block *block, int_t x, int_t y, int_t z, int_t side, int_t tile);
	static int_t getHorizontal(const ConnectedProperties &cp, IBlockAccess *access, Block *block, int_t x, int_t y, int_t z, int_t side, int_t tile);
	static int_t getVertical(const ConnectedProperties &cp, IBlockAccess *access, Block *block, int_t x, int_t y, int_t z, int_t side, int_t tile);
	static int_t getTop(const ConnectedProperties &cp, IBlockAccess *access, Block *block, int_t x, int_t y, int_t z, int_t side, int_t tile);
	static int_t getRandom(const ConnectedProperties &cp, int_t x, int_t y, int_t z, int_t side);
	static int_t getRepeat(const ConnectedProperties &cp, int_t x, int_t y, int_t z, int_t side);
	static bool isNeighbour(const ConnectedProperties &cp, IBlockAccess *access, int_t x, int_t y, int_t z, int_t blockId, int_t side, int_t tileNum, int_t metadata = -1);
	static bool metadataMatches(const ConnectedProperties &cp, int_t metadata);
	static ConnectedProperties makeDefault(const std::string &method, RenderEngine *engine);
};
