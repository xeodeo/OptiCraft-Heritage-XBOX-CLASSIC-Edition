#pragma once

#include <cstddef>

#include "platform/PlatformConfig.h"
#include "platform/PlatformTuning.h"

#if PLATFORM_XBOX
// Implemented in src/platform/RenderAPI_D3D8_XBOX.cpp.
long xboxVertexPoolCount();
size_t xboxRecordedMeshBytes();
size_t xboxVertexPoolBytes();
int xboxEvacuateSparseVertexPools(int maxPools);
#endif

// Xbox display-list / vertex-pool memory policy (64 MB unified RAM).
//
// Modeled after Ps2MeshMemoryPolicy, adapted to Xbox's 64 MB budget and
// D3D8 display-list / 512 KB vertex-pool backend:
// - Normal operation (PressureLevel::None): zero evictions, zero pool
//   evacuations, zero scheduler filtering (identical behaviour & FPS).
// - Pressure entry (Soft / Hard): trims farthest published sections beyond a
//   reduced effective radius (preferring off-frustum sections first), gates
//   the mesh scheduler from rebuilding evicted distant sections, and evacuates
//   sparse upper vertex pools so D3D8 buffers actually return RAM to the OS.
// - Hysteresis: stays in pressure until free RAM recovers above 8 MB and mesh
//   bytes settle below 6 MB, restoring full render distance automatically
//   without mutating gameSettings->renderDistance.
//
// Pure header so host unit tests can exercise transitions, hysteresis, and
// eviction/rebuild disjointness without Xbox hardware or D3D8.
namespace XboxMeshMemoryPolicy
{
	enum class PressureLevel
	{
		None = 0,
		Soft = 1,
		Hard = 2
	};

	struct State
	{
		PressureLevel level = PressureLevel::None;

		void reset()
		{
			level = PressureLevel::None;
		}
	};

	inline const char *pressureName(PressureLevel level)
	{
		switch (level)
		{
		case PressureLevel::Soft:
			return "soft";
		case PressureLevel::Hard:
			return "hard";
		default:
			return "none";
		}
	}

	inline PressureLevel updatePressure(State &state, size_t meshBytes, long freeKb)
	{
#if PLATFORM_XBOX
		const bool freeValid = (freeKb >= 0);

		const bool hardEnter =
			(freeValid && freeKb < XBOX_MESH_RAM_HARD_ENTER_FREE_KB) ||
			(meshBytes >= XBOX_MESH_RAM_HARD_ENTER_BYTES);
		const bool softEnter =
			(freeValid && freeKb < XBOX_MESH_RAM_SOFT_ENTER_FREE_KB) ||
			(meshBytes >= XBOX_MESH_RAM_SOFT_ENTER_BYTES);

		const bool exitAll =
			(!freeValid || freeKb >= XBOX_MESH_RAM_EXIT_FREE_KB) &&
			(meshBytes <= XBOX_MESH_RAM_EXIT_BYTES);
		const bool exitHard =
			(!freeValid || freeKb >= XBOX_MESH_RAM_HARD_EXIT_FREE_KB) &&
			(meshBytes <= XBOX_MESH_RAM_SOFT_ENTER_BYTES);

		if (hardEnter)
		{
			state.level = PressureLevel::Hard;
			return state.level;
		}

		switch (state.level)
		{
		case PressureLevel::None:
			if (softEnter)
				state.level = PressureLevel::Soft;
			break;
		case PressureLevel::Soft:
			if (exitAll)
				state.level = PressureLevel::None;
			break;
		case PressureLevel::Hard:
			if (exitAll)
				state.level = PressureLevel::None;
			else if (exitHard)
				state.level = PressureLevel::Soft;
			break;
		}
		return state.level;
#else
		(void)meshBytes;
		(void)freeKb;
		state.level = PressureLevel::None;
		return state.level;
#endif
	}

	inline float keepRadiusBlocks(PressureLevel level)
	{
#if PLATFORM_XBOX
		switch (level)
		{
		case PressureLevel::Hard:
			return XBOX_MESH_TRIM_HARD_KEEP_RADIUS_BLOCKS;
		case PressureLevel::Soft:
			return XBOX_MESH_TRIM_SOFT_KEEP_RADIUS_BLOCKS;
		default:
			return 0.0f;
		}
#else
		(void)level;
		return 0.0f;
#endif
	}

	inline float keepRadiusSq(PressureLevel level)
	{
		const float r = keepRadiusBlocks(level);
		return r * r;
	}

	inline float offFrustumKeepRadiusBlocks(PressureLevel level)
	{
#if PLATFORM_XBOX
		switch (level)
		{
		case PressureLevel::Hard:
			return XBOX_MESH_TRIM_HARD_OFF_FRUSTUM_BLOCKS;
		case PressureLevel::Soft:
			return XBOX_MESH_TRIM_SOFT_OFF_FRUSTUM_BLOCKS;
		default:
			return 0.0f;
		}
#else
		(void)level;
		return 0.0f;
#endif
	}

	inline float offFrustumKeepRadiusSq(PressureLevel level)
	{
		const float r = offFrustumKeepRadiusBlocks(level);
		return r * r;
	}

	inline int maxEvictionsPerFrame(PressureLevel level)
	{
#if PLATFORM_XBOX
		switch (level)
		{
		case PressureLevel::Hard:
			return XBOX_MESH_TRIM_HARD_EVICTIONS_PER_FRAME;
		case PressureLevel::Soft:
			return XBOX_MESH_TRIM_SOFT_EVICTIONS_PER_FRAME;
		default:
			return 0;
		}
#else
		(void)level;
		return 0;
#endif
	}

	inline int maxPoolEvacuationsPerFrame(PressureLevel level)
	{
#if PLATFORM_XBOX
		switch (level)
		{
		case PressureLevel::Hard:
			return XBOX_MESH_TRIM_HARD_POOL_EVAC_PER_FRAME;
		case PressureLevel::Soft:
			return XBOX_MESH_TRIM_SOFT_POOL_EVAC_PER_FRAME;
		default:
			return 0;
		}
#else
		(void)level;
		return 0;
#endif
	}

	// Eviction predicate. Disjoint from canStartRebuild() at every pressure
	// level so a section evicted this frame is never queued right back into a
	// rebuild loop while pressure persists. Never evicts an active build.
	inline bool canEvictRenderer(
		PressureLevel level,
		bool holdsPublishedTerrain,
		bool buildActive,
		bool isInFrustum,
		float distanceSq)
	{
		if (level == PressureLevel::None || !holdsPublishedTerrain || buildActive)
			return false;
		if (distanceSq > keepRadiusSq(level))
			return true;
		if (!isInFrustum && distanceSq > offFrustumKeepRadiusSq(level))
			return true;
		return false;
	}

	// Scheduler gate matching canEvictRenderer(). Active builds are allowed to
	// finish (never evicted mid-build). Under PressureLevel::None everything is
	// allowed, preserving baseline behaviour.
	inline bool canStartRebuild(
		PressureLevel level,
		bool buildActive,
		bool isInFrustum,
		float distanceSq)
	{
		if (level == PressureLevel::None || buildActive)
			return true;
		if (distanceSq > keepRadiusSq(level))
			return false;
		if (!isInFrustum && distanceSq > offFrustumKeepRadiusSq(level))
			return false;
		return true;
	}

	// Returns true when candidate A should be evicted before candidate B:
	// off-frustum sections always go before in-frustum sections, and within
	// the same group the farthest section goes first.
	inline bool isBetterEvictionVictim(
		bool aInFrustum,
		float aDistanceSq,
		bool bInFrustum,
		float bDistanceSq)
	{
		if (aInFrustum != bInFrustum)
			return !aInFrustum;
		return aDistanceSq > bDistanceSq;
	}
}
