// From erluza 574be913: runtime view-distance ladder for PS2; exact compile-time
// constants on Xbox and all other platforms.
#include "platform/world/ViewDistancePolicy.h"

#include "platform/PlatformConfig.h"
#include "platform/PlatformTuning.h"

#if PLATFORM_PS2
#include "client/Minecraft.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/ChunkProvider.h"
#include "net/minecraft/src/ChunkProviderLoadOrGenerate.h"
#include "net/minecraft/src/Config.h"
#include "net/minecraft/src/IChunkProvider.h"
#include "net/minecraft/src/World.h"
#endif

namespace
{
#if PLATFORM_WII || PLATFORM_XBOX || PLATFORM_PC_LEGACY
int_t clampInt(int_t value, int_t minimum, int_t maximum)
{
	if (value < minimum)
		return minimum;
	if (value > maximum)
		return maximum;
	return value;
}
#endif

#if PLATFORM_PS2
// Config::getRenderDistanceFine() returns the desktop fallback (128) until a
// GameSettings exists; map anything above the PS2 ladder back to the default
// rung (PS2_VIEW_DISTANCE_DEFAULT_RADIUS = 2, i.e. 32 blocks) so boot-time
// readers never size for an unrequested rung.
int_t selectedFineBlocks()
{
	const int_t fine = Config::getRenderDistanceFine();
	if (fine > platformViewDistanceMaxFineBlocks())
		return PS2_VIEW_DISTANCE_DEFAULT_RADIUS * 16;
	return platformViewDistanceClampFine(fine);
}
#endif
}

int_t platformViewDistanceMinFineBlocks()
{
#if PLATFORM_PS2
	return PS2_VIEW_DISTANCE_MIN_RADIUS * 16;
#else
	return 32;
#endif
}

int_t platformViewDistanceMaxFineBlocks()
{
#if PLATFORM_PS2
	return PS2_VIEW_DISTANCE_MAX_RADIUS * 16;
#elif PLATFORM_WII || PLATFORM_XBOX || PLATFORM_PC_LEGACY
	// Preserves the exact previous Config::getMaxRenderDistanceFine() bound on Xbox/Wii/PC-legacy.
	return clampInt(PLATFORM_VISIBLE_CHUNK_RADIUS * 16, 32, 256);
#else
	return 256;
#endif
}

int_t platformViewDistanceFineStepBlocks()
{
	return 16;
}

int_t platformViewDistanceClampFine(int_t fineBlocks)
{
	const int_t minimum = platformViewDistanceMinFineBlocks();
	const int_t maximum = platformViewDistanceMaxFineBlocks();
	if (fineBlocks <= minimum)
		return minimum;
	if (fineBlocks >= maximum)
		return maximum;

#if PLATFORM_PS2
	const int_t step = platformViewDistanceFineStepBlocks();
	const int_t snapped = (fineBlocks / step) * step;
	return snapped < minimum ? minimum : snapped;
#else
	return fineBlocks;
#endif
}

int_t platformViewDistanceVisibleRadius()
{
#if PLATFORM_PS2
	int_t radius = selectedFineBlocks() / 16;
	// Multiplayer adds the deferred compressed chunk cache and pending network
	// entities on top of resident columns; cap multiplayer view distance so a
	// high singleplayer rung cannot OOM the 32 MB console on server join.
	Minecraft *minecraft = Minecraft::getMinecraft();
	// From erluza 8087fd86: Performance Mode pins the distance to its rung.
	if (minecraft != nullptr && minecraft->gameSettings != nullptr &&
	    minecraft->gameSettings->performanceMode && radius > PS2_PERFORMANCE_VIEW_RADIUS)
		radius = PS2_PERFORMANCE_VIEW_RADIUS;
	if (minecraft != nullptr && minecraft->theWorld != nullptr &&
	    minecraft->theWorld->multiplayerWorld && radius > PS2_MP_MAX_VIEW_DISTANCE_RADIUS)
		radius = PS2_MP_MAX_VIEW_DISTANCE_RADIUS;
	return radius;
#else
	return PLATFORM_VISIBLE_CHUNK_RADIUS;
#endif
}

int_t platformViewDistanceVisibleDiameter()
{
#if PLATFORM_PS2
	return platformViewDistanceVisibleRadius() * 2 + 1;
#else
	return PLATFORM_VISIBLE_CHUNK_DIAMETER;
#endif
}

int_t platformViewDistanceChunkCacheRadius()
{
#if PLATFORM_PS2
	return platformViewDistanceVisibleRadius();
#else
	return PLATFORM_CHUNK_CACHE_RADIUS;
#endif
}

int_t platformViewDistanceChunkUnloadRadius()
{
#if PLATFORM_PS2
	return platformViewDistanceChunkCacheRadius() + 1;
#else
	return PLATFORM_CHUNK_UNLOAD_RADIUS;
#endif
}

void platformViewDistanceApplyToWorld(Minecraft *minecraft)
{
#if PLATFORM_PS2
	if (minecraft == nullptr || minecraft->theWorld == nullptr)
		return;

	IChunkProvider *provider = minecraft->theWorld->getIChunkProvider();
	if (provider == nullptr)
		return;

	if (ChunkProviderLoadOrGenerate *cplg = dynamic_cast<ChunkProviderLoadOrGenerate *>(provider))
	{
		cplg->setChunkLoadRadius(0);
	}
	else if (ChunkProvider *cp = dynamic_cast<ChunkProvider *>(provider))
	{
		cp->setChunkLoadRadius(0);
	}
#else
	(void)minecraft;
#endif
}
