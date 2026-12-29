#pragma once

#include "platform/PlatformConfig.h"

#if PLATFORM_XBOX

#include "java/Type.h"

class EntityLivingBase;
class ICamera;
class World;

// Cheap terrain beyond the section grid (option "farTerrain", off by default).
//
// 64 MB cannot hold full sections four chunks out: what runs out is the chunk
// data itself, not the meshes (buzon 262). A far column keeps only a mesh, one
// top per 2x2 blocks (4x4 in the last ring) plus the walls between tops, and
// boxes for the trees; no caves, plants or inner faces. It is built from the real chunk once; the chunk can then
// leave RAM and the hills stay on screen.
namespace XboxFarTerrain
{
	// Radius in chunks asked for by the option, 0 when off or not usable here
	// (Nether, End and split screen: one set of columns follows one camera).
	int_t radius();
	// Radius of the full-detail grid, as last seen by update().
	int_t detailRadius();
	// Fog and clip distance in blocks: base, or the far radius when active.
	float viewDistance(float base);

	void reset();
	// Once per frame, before drawing: builds at most one column.
	void update(World *world, EntityLivingBase *viewer, int_t gridRadius, bool splitScreen);
	void clip(ICamera *camera);
	// Lowest and highest surface of a column's mesh; false when it has none.
	bool surfaceRange(int_t chunkX, int_t chunkZ, int_t &minY, int_t &maxY);
	// The grid draws this column itself this frame.
	void hide(int_t chunkX, int_t chunkZ);
	void draw(double cameraX, double cameraY, double cameraZ);

	// True while a loaded column has not been turned into a mesh yet, so the
	// chunk cache does not drop it first.
	bool needsChunk(int_t chunkX, int_t chunkZ);
	// Free RAM is short: keep only the chunks the full-detail grid needs.
	bool tightMemory();
}

#endif
