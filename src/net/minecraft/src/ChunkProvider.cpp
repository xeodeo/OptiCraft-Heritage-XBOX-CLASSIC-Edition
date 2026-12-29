#include "platform/Log.h"
#include "ChunkProvider.h"
#include "PocketOptimizations.h"
#include "Config.h"

#include <cstdio>
#include <algorithm>
#include <sstream>

#include "World.h"
#include "WorldInfo.h"
#include "WorldProvider.h"
#include "Chunk.h"
#include "EmptyChunk.h"
#include "EnumSkyBlock.h"
#include "IChunkLoader.h"
#include "IProgressUpdate.h"
#include "ThreadedFileIOBase.h"
#include "ChunkCoordIntPair.h"
#include "ChunkProviderLoadOrGenerate.h"
#include "ChunkProviderGenerate.h"
#include "ChunkProviderHell.h"
#include "ChunkProviderEnd.h"
#include "McRegionChunkLoader.h"
#include "AnvilChunkLoader.h"
#include "java/Arithmetic.h"
#include "java/String.h"
#include "java/System.h"
#include "platform/PlatformTuning.h"
#include "platform/WorldLoadTrace.h"
#include "platform/Diagnostics.h"
#include "platform/chunks/ChunkGenerationScheduler.h"
#include "platform/chunks/ChunkMemoryPolicy.h"
#if PLATFORM_XBOX
#include "xbox/render/XboxFarTerrain.h"
#endif
#include "platform/world/StreamingFrameBudget.h"
#include "ISaveHandler.h"

#include "platform/Profiler.h"
#if MC_LOG_LEVEL > 0
static int_t stat_sync = 0;
static int_t stat_async = 0;
static int_t stat_alreadyQueued = 0;
static int_t stat_queueFull = 0;
static int_t stat_popNeighbour = 0;
static int_t stat_adopted = 0;
static long_t stat_lastLog = 0;
#endif

namespace
{
	int_t clampInt(int_t value, int_t minValue, int_t maxValue)
	{
		if (value < minValue) return minValue;
		if (value > maxValue) return maxValue;
		return value;
	}

	// Only the unbounded (desktop) path uses this; PLATFORM_BOUNDED_WORLD takes
	// both radii straight from the tuning table instead of deriving one.
	const int_t CACHE_RADIUS_MARGIN = 4;


#if PLATFORM_DEFERRED_POPULATE
	const int_t POPULATION_FOOTPRINT_AXIS = 2;
	const int_t POPULATION_SECTION_COUNT = 8;
#endif
}

ChunkProvider::ChunkProvider(World *world, IChunkLoader *ichunkloader, IChunkProvider *ichunkprovider)
#if PLATFORM_ASYNC_CHUNK_GENERATION
	: asyncGenerationScheduler(nullptr)
	, droppedChunksSet()
#else
	: droppedChunksSet()
#endif
	, blankChunk(nullptr)
	, chunkProvider(ichunkprovider)
	, chunkLoader(ichunkloader)
	, chunkMap()
	, chunkList()
	, lastChunk(nullptr)
	, lastChunkX(0)
	, lastChunkZ(0)
	, worldObj(world)
	, curChunkX(0)
	, curChunkZ(0)
	, chunkLoadRadius(15)
	, chunkUnloadRadius(15)
	, chunkTopologyVersion(1)
{
	blankChunk = new EmptyChunk(world, std::vector<byte_t>(32768, 0), 0, 0);
#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
	generationMoveX = 0;
	generationMoveZ = 0;
	generationCenterInitialized = false;
#endif
#if PLATFORM_BOUNDED_WORLD
	{
		// A resident region (the End) sits on top of the sliding window.
		std::size_t reserve = PLATFORM_CHUNK_MAP_RESERVE;
		const int_t residentRadius = world != nullptr && world->worldProvider != nullptr
			? world->worldProvider->getResidentChunkRadius() : -1;
		if (residentRadius >= 0)
			reserve += static_cast<std::size_t>(residentRadius * 2 + 1) * (residentRadius * 2 + 1);
		chunkMap.reserve(reserve);
		chunkList.reserve(reserve);
	}
	genChunksThisTick = 0;
	setChunkLoadRadius(PLATFORM_CHUNK_CACHE_RADIUS);
#else
	chunkMap.reserve(256);
	chunkList.reserve(256);
#endif
#if PLATFORM_ASYNC_CHUNK_GENERATION
	asyncGenerationScheduler = nullptr;
	asyncSavedChunkProbe = nullptr;
	McRegionChunkLoader *asyncRegionLoader = dynamic_cast<McRegionChunkLoader *>(ichunkloader);
	AnvilChunkLoader *asyncAnvilLoader = dynamic_cast<AnvilChunkLoader *>(ichunkloader);
	// The worker reads region files only through McRegionChunkLoader. With the
	// Anvil loader it runs generation alone (a nullptr region loader), and
	// requestChunkDetailed() checks the save first so nothing on disk is ever
	// handed to it. Release worlds are Anvil, so without this branch the
	// worker never existed and every chunk generated on the game thread.
	if (dynamic_cast<ChunkProviderGenerate *>(chunkProvider) != nullptr && worldObj != nullptr &&
	    (asyncRegionLoader != nullptr || asyncAnvilLoader != nullptr))
	{
		asyncSavedChunkProbe = asyncRegionLoader == nullptr ? asyncAnvilLoader : nullptr;
#if PLATFORM_PC_LEGACY || PLATFORM_WII || PLATFORM_XBOX
		// The worker only builds terrain/cave buffers. Structure discovery,
		// decoration, Chunk construction, lighting and publication stay on the
		// game thread: the per-biome BiomeDecorator and the chunk-local
		// decoration scope on World are shared state, and a worker running
		// provideChunk() to completion raced the game thread's own decoration
		// ("Already decorating!!" on Wii).
		asyncGenerationScheduler = new ChunkGenerationScheduler(
			new ChunkProviderGenerate(
				worldObj, worldObj->getRandomSeed(), false,
				PLATFORM_ASYNC_ISOLATED_BIOME_SOURCE != 0),
			asyncRegionLoader, worldObj);
#else
		asyncGenerationScheduler = new ChunkGenerationScheduler(
			new ChunkProviderGenerate(worldObj, worldObj->getRandomSeed()),
			asyncRegionLoader, worldObj);
#endif
		if (!asyncGenerationScheduler->start())
		{
			delete asyncGenerationScheduler;
			asyncGenerationScheduler = nullptr;
			asyncSavedChunkProbe = nullptr;
		}
	}
#endif
}

ChunkProvider::~ChunkProvider()
{
#if PLATFORM_ASYNC_CHUNK_GENERATION
	delete asyncGenerationScheduler;
	asyncGenerationScheduler = nullptr;
#endif
#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
	if (ChunkProviderGenerate *generator = dynamic_cast<ChunkProviderGenerate *>(chunkProvider))
		generator->cancelGenerationTask();
	if (ChunkProviderHell *hell = dynamic_cast<ChunkProviderHell *>(chunkProvider))
	{
		hell->cancelGenerationTask();
		hell->cancelPopulateTask();
	}
	if (ChunkProviderEnd *end = dynamic_cast<ChunkProviderEnd *>(chunkProvider))
	{
		end->cancelGenerationTask();
		end->cancelPopulateTask();
	}
	generationQueue.clear();
	generationQueued.clear();
	netherPopulateQueue.clear();
	netherPopulateQueued.clear();
#endif
	std::unordered_set<Chunk *> uniqueChunks;
	uniqueChunks.reserve(chunkMap.size());
	for (auto &entry : chunkMap)
	{
		Chunk *chunk = entry.second;
		if (chunk != nullptr && chunk != blankChunk)
			uniqueChunks.insert(chunk);
	}

	for (Chunk *chunk : uniqueChunks)
		delete chunk;

	chunkMap.clear();
	chunkList.clear();
	droppedChunksSet.clear();

	delete blankChunk;
	delete chunkLoader;
	delete chunkProvider;

	blankChunk = nullptr;
	chunkLoader = nullptr;
	chunkProvider = nullptr;
	worldObj = nullptr;
}

std::uint64_t ChunkProvider::chunkKey(int_t i, int_t j)
{
	return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(i)) << 32)
	     | static_cast<std::uint32_t>(j);
}

void ChunkProvider::markChunkTopologyChanged()
{
	++chunkTopologyVersion;
	if (chunkTopologyVersion == 0)
		++chunkTopologyVersion;
	if (worldObj != nullptr)
		worldObj->chunkTopologyChanged();
}

void ChunkProvider::setCurrentChunkOver(int_t i, int_t j)
{
#if PLATFORM_XBOX && PLATFORM_ASYNC_CHUNK_GENERATION
	// provideChunk() only gives chunks within the load radius of this centre, so
	// a decoration still queued for the far edge would be skipped after the move
	// and the chunk stay bare. Inline decoration ran before any move: finish first.
	if ((i != curChunkX || j != curChunkZ) && !pendingDecorations.empty() && !runningDecoration)
		runPendingDecorations(true);
#endif
#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
	if (generationCenterInitialized)
	{
		const int_t deltaX = JavaArithmetic::intSub(i, curChunkX);
		const int_t deltaZ = JavaArithmetic::intSub(j, curChunkZ);
		if (deltaX != 0 || deltaZ != 0)
		{
			generationMoveX = deltaX > 0 ? 1 : (deltaX < 0 ? -1 : 0);
			generationMoveZ = deltaZ > 0 ? 1 : (deltaZ < 0 ? -1 : 0);
#if PLATFORM_ASYNC_CHUNK_GENERATION
			if (asyncGenerationScheduler != nullptr && asyncGenerationScheduler->active())
			{
				for (int_t dist = 1; dist <= 3; ++dist)
				{
					int_t anticipX = i + generationMoveX * dist;
					int_t anticipZ = j + generationMoveZ * dist;
					requestChunkDetailed(anticipX, anticipZ);
					requestChunkDetailed(anticipX + 1, anticipZ);
					requestChunkDetailed(anticipX, anticipZ + 1);
					requestChunkDetailed(anticipX + 1, anticipZ + 1);
				}
			}
#endif
		}
	}
	else
	{
		generationMoveX = 0;
		generationMoveZ = 0;
		generationCenterInitialized = true;
	}
#endif
	curChunkX = i;
	curChunkZ = j;

	// Propagate the player-centred unload origin to the inner provider. Without
	// this the inner ChunkProviderLoadOrGenerate keeps curChunkX/Z at its initial
	// (spawn) value, so its distance-based unload100OldestChunks() never evicts the
	// chunks it generates around the moving player -- they accumulate and leak RAM
	// as you walk (the 32 MB "OOM after ~30 s of moving"). Both cache tiers must be
	// centred on the player. dynamic_cast because setCurrentChunkOver is not on the
	// IChunkProvider interface.
	if (ChunkProviderLoadOrGenerate *inner = dynamic_cast<ChunkProviderLoadOrGenerate *>(chunkProvider))
		inner->setCurrentChunkOver(i, j);
	else if (ChunkProvider *inner2 = dynamic_cast<ChunkProvider *>(chunkProvider))
		inner2->setCurrentChunkOver(i, j);
}

#if PLATFORM_BOUNDED_WORLD || PLATFORM_ASYNC_CHUNK_GENERATION
void ChunkProvider::notifyChunkPublished(Chunk *chunk)
{
	if (worldObj == nullptr || chunk == nullptr || chunk == blankChunk)
		return;

	// A console renderer at the edge of the sliding world cache is allowed to
	// build against EmptyChunk for source chunks outside the current load radius.
	// If that chunk later becomes resident, its completed empty column is stale.
	// Chunk publication is the authoritative transition, so invalidate that
	// column here. Use the interior range because RenderGlobal expands dirty
	// ranges by one block; this reaches the chunk bounds without rebuilding all
	// eight horizontal neighbours for every streamed chunk. Active neighbouring
	// builds detect source availability changes themselves in WorldRenderer.
	const int_t minX = JavaArithmetic::intMul(chunk->xPosition, 16);
	const int_t minZ = JavaArithmetic::intMul(chunk->zPosition, 16);
	worldObj->markBlocksDirty(minX + 1, 1, minZ + 1,
	                          minX + 14, 126, minZ + 14);
#if PLATFORM_PS2
	worldObj->notifyChunkPublishedForRender(chunk->xPosition, chunk->zPosition);
#endif
}
#endif

void ChunkProvider::setChunkLoadRadius(int_t radius)
{
	// Use a slightly larger RAM cache than the strict visible radius.  This avoids
	// unloading/reloading the same chunks when the player moves a few blocks,
	// without going back to the old fixed 1024-slot cache.
#if PLATFORM_BOUNDED_WORLD
	(void)radius;
	ISaveHandler *saveHandler = worldObj != nullptr ? worldObj->getSaveHandler() : nullptr;
	const ChunkMemoryPolicy::RetentionPolicy policy =
		ChunkMemoryPolicy::retentionPolicy(saveHandler != nullptr && saveHandler->isReadOnly());
	chunkLoadRadius = policy.loadRadius;
	chunkUnloadRadius = policy.unloadRadius;
#if PLATFORM_XBOX
	// Keep resident only what the renderer can reach plus one column of
	// neighbours for meshing, capped by the tuning radius. At a short render
	// distance this holds 7x7 columns instead of 11x11 (several MB of the
	// 64 MB); farther distances keep the full radius, so nothing is lost on
	// screen. Evicted columns are saved to T: and reloaded when revisited.
	chunkLoadRadius = std::min<int_t>(policy.loadRadius, Config::getRendererGridRadiusChunks() + 1);
	chunkUnloadRadius = std::min<int_t>(policy.unloadRadius, chunkLoadRadius + 1);
	if (XboxFarTerrain::radius() > 0)
	{
		// The far ring may load its columns, but owes them no RAM: once turned
		// into a mesh they go as soon as memory is short, down to what the
		// full-detail grid needs (its own columns and one ring for meshing).
		const int_t gridNeeds = chunkLoadRadius;
		chunkLoadRadius = std::min<int_t>(policy.loadRadius, std::max<int_t>(gridNeeds, XboxFarTerrain::radius()));
		chunkUnloadRadius = XboxFarTerrain::tightMemory() ? gridNeeds : std::max<int_t>(gridNeeds + 1, chunkLoadRadius);
	}
#endif
#elif PLATFORM_PC_LEGACY
	(void)radius;
	chunkLoadRadius = PLATFORM_CHUNK_CACHE_RADIUS;
	chunkUnloadRadius = PLATFORM_CHUNK_UNLOAD_RADIUS;
#else
	chunkLoadRadius = clampInt(radius, 2, 15);
	chunkUnloadRadius = clampInt(chunkLoadRadius + CACHE_RADIUS_MARGIN, chunkLoadRadius, 15);
#endif
}

void ChunkProvider::setChunkLoadRadiusFromRenderDistance(int_t renderDistance)
{
	renderDistance = PocketOptimizations::chunkCacheRenderDistance(renderDistance);
#if PLATFORM_BOUNDED_WORLD || PLATFORM_PC_LEGACY
	(void)renderDistance;
	setChunkLoadRadius(0);
#else
	renderDistance &= 3;
	int_t blocks = 64 << (3 - renderDistance);
	if (blocks > 400)
		blocks = 400;

	const int_t renderChunksWide = blocks / 16 + 1;
	setChunkLoadRadius(renderChunksWide / 2 + 2);
#endif
}

bool ChunkProvider::canChunkExist(int_t i, int_t j) const
{
	if (worldObj != nullptr && worldObj->isLimitedWorld() &&
	    (worldObj->worldProvider == nullptr || worldObj->worldProvider->worldType == 0))
	{
		const int_t minChunk = worldObj->getWorldInfo() != nullptr ? worldObj->getWorldInfo()->getLimitedWorldMinChunk() : -8;
		const int_t maxChunk = worldObj->getWorldInfo() != nullptr ? worldObj->getWorldInfo()->getLimitedWorldMaxChunk() : 7;
		if (i < minChunk || i > maxChunk || j < minChunk || j > maxChunk)
			return false;
	}
	const int_t minX = JavaArithmetic::intSub(curChunkX, chunkLoadRadius);
	const int_t minZ = JavaArithmetic::intSub(curChunkZ, chunkLoadRadius);
	const int_t maxX = JavaArithmetic::intAdd(curChunkX, chunkLoadRadius);
	const int_t maxZ = JavaArithmetic::intAdd(curChunkZ, chunkLoadRadius);
	if (i >= minX && j >= minZ && i <= maxX && j <= maxZ)
		return true;
	if (worldObj != nullptr && worldObj->isChunkResident(i, j))
		return true;
#if PLATFORM_ENTITY_CHUNK_RETENTION
	return worldObj != nullptr && worldObj->isChunkRetainedByEntity(i, j);
#else
	return false;
#endif
}

long_t ChunkProvider::currentWorldTime() const
{
	return worldObj != nullptr ? worldObj->getTotalWorldTime() : 0LL;
}

bool ChunkProvider::isOutsideUnloadRadius(int_t i, int_t j) const
{
	if (worldObj != nullptr && worldObj->isChunkResident(i, j))
		return false;
#if PLATFORM_ENTITY_CHUNK_RETENTION
	if (worldObj != nullptr && worldObj->isChunkRetainedByEntity(i, j))
		return false;
#endif
#if PLATFORM_XBOX
	// Dropping it before the far mesh exists would only load it again.
	if (XboxFarTerrain::needsChunk(i, j))
		return false;
#endif
	const long_t dx = static_cast<long_t>(i) - static_cast<long_t>(curChunkX);
	const long_t dz = static_cast<long_t>(j) - static_cast<long_t>(curChunkZ);
	const long_t radius = static_cast<long_t>(chunkUnloadRadius);
	return dx < -radius || dz < -radius || dx > radius || dz > radius;
}

bool ChunkProvider::chunkExists(int_t i, int_t j)
{
	return chunkMap.count(chunkKey(i, j)) != 0;
}

bool ChunkProvider::chunkExistsForPopulate(int_t i, int_t j)
{
	if (worldObj != nullptr && worldObj->isLimitedWorld() &&
	    (worldObj->worldProvider == nullptr || worldObj->worldProvider->worldType == 0))
	{
		const WorldInfo *info = worldObj->getWorldInfo();
		const int_t minChunk = info != nullptr ? info->getLimitedWorldMinChunk() : -8;
		const int_t maxChunk = info != nullptr ? info->getLimitedWorldMaxChunk() : 7;
		if (i < minChunk || i > maxChunk || j < minChunk || j > maxChunk)
			return true;
	}
	return chunkExists(i, j);
}

Chunk *ChunkProvider::getChunkIfExists(int_t i, int_t j)
{
	const std::uint64_t key = chunkKey(i, j);
	auto it = chunkMap.find(key);
	if (it == chunkMap.end())
		return nullptr;

#if PLATFORM_BOUNDED_WORLD
	if (worldObj != nullptr && !worldObj->findingSpawnPoint && !canChunkExist(i, j))
		return blankChunk;
#endif
	if (lastChunk != nullptr && i == lastChunkX && j == lastChunkZ)
		return lastChunk;

	Chunk *chunk = it->second;
	if (chunk != nullptr)
		chunk->lastAccessTick = currentWorldTime();
	if (chunk != nullptr && chunk != blankChunk)
	{
		lastChunk = chunk;
		lastChunkX = i;
		lastChunkZ = j;
	}
	return chunk;
}

#if PLATFORM_ASYNC_CHUNK_GENERATION
ChunkProvider::ChunkRequestStatus ChunkProvider::requestChunkDetailed(int_t i, int_t j)
{
	if (asyncGenerationScheduler == nullptr || !asyncGenerationScheduler->active())
		return ChunkRequestStatus::Inactive;
	if (worldObj != nullptr && !worldObj->findingSpawnPoint && !canChunkExist(i, j))
		return ChunkRequestStatus::OutOfRange;
	if (chunkMap.count(chunkKey(i, j)) != 0)
		return ChunkRequestStatus::AlreadyLoaded;
	if (asyncSavedChunkProbe != nullptr && asyncSavedChunkProbe->isChunkSaved(i, j))
		return ChunkRequestStatus::SavedOnDisk;

	switch (asyncGenerationScheduler->requestDetailed(i, j, PLATFORM_ASYNC_GENERATION_QUEUE_LIMIT))
	{
	case ChunkGenerationScheduler::RequestStatus::Accepted:
		return ChunkRequestStatus::Accepted;
	case ChunkGenerationScheduler::RequestStatus::AlreadyQueued:
		return ChunkRequestStatus::AlreadyQueued;
	case ChunkGenerationScheduler::RequestStatus::QueueFull:
		return ChunkRequestStatus::QueueFull;
	case ChunkGenerationScheduler::RequestStatus::Inactive:
	default:
		return ChunkRequestStatus::Inactive;
	}
}

bool ChunkProvider::requestChunk(int_t i, int_t j)
{
	return requestChunkDetailed(i, j) == ChunkRequestStatus::Accepted;
}

void ChunkProvider::serviceAsyncChunkStreaming()
{
	if (asyncGenerationScheduler == nullptr || !asyncGenerationScheduler->active())
		return;

	asyncGenerationScheduler->setFocus(curChunkX, curChunkZ);
	if (PLATFORM_ASYNC_GENERATION_PUBLISH_PER_FRAME > 0)
		drainAsyncGeneratedChunks(PLATFORM_ASYNC_GENERATION_PUBLISH_PER_FRAME);
	if (PLATFORM_ASYNC_GENERATION_REQUESTS_PER_FRAME > 0)
		drainAsyncGenerationRequests(PLATFORM_ASYNC_GENERATION_REQUESTS_PER_FRAME);
}

bool ChunkProvider::acceptAsyncGenerationCoordinate(void* context, int_t i, int_t j)
{
	ChunkProvider* self = static_cast<ChunkProvider*>(context);
	if (self == nullptr)
		return false;
	if (self->chunkMap.count(chunkKey(i, j)) != 0)
		return false;
	return self->worldObj == nullptr || self->worldObj->findingSpawnPoint || self->canChunkExist(i, j);
}

bool ChunkProvider::drainAsyncGenerationRequests(int_t budget)
{
	return asyncGenerationScheduler != nullptr &&
		asyncGenerationScheduler->dispatch(budget, &ChunkProvider::acceptAsyncGenerationCoordinate, this);
}

#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
// Decoration run by publishPreparedChunk since the last reset, for the
// "slow publish" line below.
static long_t s_publishPopulateNs = 0;
static int_t s_publishPopulateCount = 0;
#endif

bool ChunkProvider::drainAsyncGeneratedChunks(int_t budget)
{
	if (asyncGenerationScheduler == nullptr || budget <= 0)
		return false;

	bool published = false;
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	// Where a slow publish goes: building the chunk (structures, skylight),
	// putting it in the world, or decorating the chunks it completes.
	const long_t drainStartNs = System::nanoTime();
	long_t buildNs = 0;
	int_t publishedCount = 0;
	s_publishPopulateNs = 0;
	s_publishPopulateCount = 0;
	struct SlowPublishTrace
	{
		const long_t &start, &build;
		const int_t &count;
		~SlowPublishTrace()
		{
			const long_t total = System::nanoTime() - start;
			if (total > 25000000LL)
				MC_LOG_WARN("chunk", "slow publish %.1fms: chunks=%d build=%.1f decorate=%.1f(%d) rest=%.1f\n",
					total / 1e6, (int)count, build / 1e6, s_publishPopulateNs / 1e6, (int)s_publishPopulateCount,
					(total - build - s_publishPopulateNs) / 1e6);
		}
	} slowPublishTrace{drainStartNs, buildNs, publishedCount};
#endif
#if PLATFORM_XBOX
	// Decorating a chunk costs 20-40 ms on the console and one new chunk can
	// complete four, all in the same frame. The world tick and the render pass
	// both come through here, so: at most one decoration per call, none in the
	// call after it (the same frame's other caller), and nothing else is
	// published until the queue is empty. Decorations therefore still run in
	// the order, and over the same chunks, as when they ran inline; a tree that
	// crosses a chunk border depends on that order.
	const bool spreadDecorations = worldObj != nullptr && !worldObj->findingSpawnPoint;
	if (spreadDecorations)
	{
		if (decoratedLastDrain)
		{
			decoratedLastDrain = false;
			return false;
		}
		if (runPendingDecorations(false))
		{
			decoratedLastDrain = true;
			return true;
		}
	}
#endif
	for (int_t n = 0; n < budget; ++n)
	{
		ChunkGenerationScheduler::Result result;
		if (!asyncGenerationScheduler->popResult(result))
			break;

		const std::uint64_t key = chunkKey(result.x, result.z);
		asyncRequestedChunks.erase(key);
		const bool wanted = chunkMap.count(key) == 0
			&& (worldObj == nullptr || worldObj->findingSpawnPoint || canChunkExist(result.x, result.z));

		Chunk *chunk = nullptr;
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
		const long_t buildStartNs = System::nanoTime();
#endif
		if (wanted)
		{
			switch (result.kind)
			{
			case ChunkGenerationScheduler::ResultKind::LoadedData:
			{
				McRegionChunkLoader* regionLoader = dynamic_cast<McRegionChunkLoader*>(chunkLoader);
				if (regionLoader != nullptr)
				{
					ChunkLoadStatus loadStatus = ChunkLoadStatus::ReadError;
					chunk = regionLoader->loadChunkFromData(worldObj, result.x, result.z, result.data, &loadStatus);
					if (chunk != nullptr)
						chunk->lastSaveTime = currentWorldTime();
					else if (loadStatus == ChunkLoadStatus::ReadError)
						chunk = blankChunk;
				}
				break;
			}
			case ChunkGenerationScheduler::ResultKind::LoadedChunk:
				chunk = result.chunk;
				result.chunk = nullptr;
				McRegionChunkLoader::attachChunkEntities(worldObj, chunk, result.nbt.get());
				chunk->lastSaveTime = currentWorldTime();
				break;
			case ChunkGenerationScheduler::ResultKind::GeneratedData:
			{
				ChunkProviderGenerate *generator = dynamic_cast<ChunkProviderGenerate *>(chunkProvider);
				if (generator != nullptr)
					chunk = generator->finishAsyncChunkData(result.x, result.z, result.data);
				break;
			}
			case ChunkGenerationScheduler::ResultKind::Generated:
				chunk = result.chunk;
				result.chunk = nullptr;
				break;
			case ChunkGenerationScheduler::ResultKind::ReadError:
				chunk = blankChunk;
				break;
			}
		}

#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
		buildNs += System::nanoTime() - buildStartNs;
		publishedCount += chunk != nullptr ? 1 : 0;
#endif
		if (chunk != nullptr)
		{
#if MC_LOG_LEVEL > 0
			stat_adopted++;
#endif
			published = true;
#if PLATFORM_XBOX
			queueDecorations = spreadDecorations;
			publishPreparedChunk(result.x, result.z, chunk);
			queueDecorations = false;
#else
			publishPreparedChunk(result.x, result.z, chunk);
#endif
		}

		delete result.chunk;
		asyncGenerationScheduler->complete(result.x, result.z);
#if PLATFORM_XBOX
		if (runPendingDecorations(false))
		{
			decoratedLastDrain = true;
			break;
		}
#endif
	}
	return published;
}

#if PLATFORM_XBOX
// Runs queued decorations in order: all of them, or up to the first one that
// really decorates a chunk. Returns whether any did.
bool ChunkProvider::runPendingDecorations(bool all)
{
	bool decorated = false;
	while (!pendingDecorations.empty())
	{
		const PendingDecoration next = pendingDecorations.front();
		pendingDecorations.pop_front();
		runningDecoration = true;
		const bool ran = decorateCompletedChunk(next.x, next.z, next.candidate);
		runningDecoration = false;
		decorated = decorated || ran;
		if (ran && !all)
			break;
	}
	return decorated;
}
#endif
#endif

void ChunkProvider::publishPreparedChunk(int_t i, int_t j, Chunk *chunk)
{
	if (chunk == nullptr || chunk == blankChunk)
		return;

#if PLATFORM_XBOX && PLATFORM_ASYNC_CHUNK_GENERATION
	// A chunk made on the game thread (the player outran the worker) must not
	// get ahead of decorations that are still queued. Not while one is running:
	// a decoration that loads a chunk always finished before its siblings.
	if (!queueDecorations && !runningDecoration)
		runPendingDecorations(true);
#endif

#if XBOX_AUTOPILOT
	// With the "genpop" lines, lets a script check that chunks are decorated in
	// the order Java's inline decoration would give for these publications.
	MC_LOG_INFO("genpub", "pub %d %d populated=%d centre=%d %d radius=%d\n", (int)i, (int)j,
		chunk->isTerrainPopulated ? 1 : 0, (int)curChunkX, (int)curChunkZ, (int)chunkLoadRadius);
#endif
	const std::uint64_t key = chunkKey(i, j);
	chunkMap[key] = chunk;
	markChunkTopologyChanged();
	chunkList.push_back(chunk);
	chunk->lastAccessTick = currentWorldTime();
	chunk->onChunkLoadData();
	chunk->onChunkLoad();

#if PLATFORM_BOUNDED_WORLD
	notifyChunkPublished(chunk);
#endif

	const int_t westX = JavaArithmetic::intSub(i, 1);
	const int_t northZ = JavaArithmetic::intSub(j, 1);
#if PLATFORM_DEFERRED_POPULATE
	const bool deferPopulate =
#if PLATFORM_PC_LEGACY
		worldObj == nullptr || !worldObj->findingSpawnPoint;
#else
		true;
#endif
	if (deferPopulate)
	{
		enqueuePopulate(i, j);
		enqueuePopulate(westX, j);
		enqueuePopulate(i, northZ);
		enqueuePopulate(westX, northZ);
		return;
	}
#elif PLATFORM_INCREMENTAL_CHUNK_GENERATION
	// Nether 1.16.5 decoration (especially Basalt Deltas + ModernTerrainCache
	// misses) can stall 100-1000 ms if up to 4 chunks populate synchronously on
	// publish. Queue ready Nether chunks for sliced population inside
	// drainPendingGeneration(); Overworld keeps its exact synchronous path.
	if (ChunkProviderHell *hellProvider = dynamic_cast<ChunkProviderHell *>(chunkProvider))
	{
		if (hellProvider->isModernNether() && (worldObj == nullptr || !worldObj->findingSpawnPoint))
		{
			enqueueNetherPopulateIfReady(i, j);
			enqueueNetherPopulateIfReady(westX, j);
			enqueueNetherPopulateIfReady(i, northZ);
			enqueueNetherPopulateIfReady(westX, northZ);
			return;
		}
	}
	else if (dynamic_cast<ChunkProviderEnd *>(chunkProvider) != nullptr
		&& (worldObj == nullptr || !worldObj->findingSpawnPoint))
	{
		// End obsidian pillars can write up to ~1900 blocks with skylight updates;
		// queue ready End chunks for sliced population instead of up to 4 inline.
		enqueueNetherPopulateIfReady(i, j);
		enqueueNetherPopulateIfReady(westX, j);
		enqueueNetherPopulateIfReady(i, northZ);
		enqueueNetherPopulateIfReady(westX, northZ);
		return;
	}
#endif

#if PLATFORM_XBOX && PLATFORM_ASYNC_CHUNK_GENERATION
	if (queueDecorations)
	{
		for (int_t candidate = 0; candidate < 4; ++candidate)
			pendingDecorations.push_back(PendingDecoration{i, j, candidate});
		return;
	}
#endif
	for (int_t candidate = 0; candidate < 4; ++candidate)
		decorateCompletedChunk(i, j, candidate);
}

// Java ChunkProviderServer.loadChunk: a new chunk can be the missing neighbour of
// itself, its west, its north and its north-west one. Decorates that candidate
// if it is loaded, still bare and complete. Returns whether it did.
bool ChunkProvider::decorateCompletedChunk(int_t i, int_t j, int_t candidate)
{
	const int_t eastX = JavaArithmetic::intAdd(i, 1);
	const int_t westX = JavaArithmetic::intSub(i, 1);
	const int_t southZ = JavaArithmetic::intAdd(j, 1);
	const int_t northZ = JavaArithmetic::intSub(j, 1);
	int_t x = i, z = j;
	bool complete = false;
	switch (candidate)
	{
	case 0:
		// chunkExists: with the decoration queued, the chunk itself may be gone.
		complete = chunkExists(i, j)
			&& chunkExistsForPopulate(eastX, southZ)
			&& chunkExistsForPopulate(i, southZ)
			&& chunkExistsForPopulate(eastX, j);
		break;
	case 1:
		x = westX;
		complete = chunkExists(westX, j)
			&& chunkExistsForPopulate(westX, southZ)
			&& chunkExistsForPopulate(i, southZ)
			&& chunkExists(i, j);
		break;
	case 2:
		z = northZ;
		complete = chunkExists(i, northZ)
			&& chunkExistsForPopulate(eastX, northZ)
			&& chunkExistsForPopulate(eastX, j)
			&& chunkExists(i, j);
		break;
	default:
		x = westX;
		z = northZ;
		complete = chunkExists(westX, northZ)
			&& chunkExists(i, northZ)
			&& chunkExists(westX, j)
			&& chunkExists(i, j);
		break;
	}
	if (!complete)
		return false;
	// The shared blank chunk (never populated) if it is outside the load radius.
	Chunk *chunk = provideChunk(x, z);
	if (chunk->isTerrainPopulated || chunk == blankChunk)
		return false;
	populate(this, x, z);
	return true;
}

Chunk *ChunkProvider::prepareChunk(int_t i, int_t j)
{
	return prepareChunkInternal(i, j, false);
}

Chunk *ChunkProvider::prepareChunkInternal(int_t i, int_t j, bool deferGeneration)
{
#if !PLATFORM_INCREMENTAL_CHUNK_GENERATION
	(void)deferGeneration;
#endif
#if PLATFORM_BOUNDED_WORLD
	if (worldObj != nullptr && !worldObj->findingSpawnPoint && !canChunkExist(i, j))
		return blankChunk;
#endif
	const std::uint64_t key = chunkKey(i, j);
	droppedChunksSet.erase(key);

	auto it = chunkMap.find(key);
	Chunk *chunk = (it != chunkMap.end()) ? it->second : nullptr;
	if (chunk != nullptr)
	{
		chunk->lastAccessTick = currentWorldTime();
		return chunk;
	}

	WORLD_LOAD_STAGE("prepareChunk");
#if PLATFORM_BOUNDED_WORLD && PLATFORM_INCREMENTAL_CHUNK_GENERATION && defined(PLATFORM_DEFERRED_DISK_LOADS_PER_TICK)
	// A request that can wait (outside the synchronous radius) loads at most
	// PLATFORM_DEFERRED_DISK_LOADS_PER_TICK saved columns per tick; the rest
	// get the blank chunk now and are asked for again, like deferred
	// generation. Reading + inflating + decoding a column took 25-450 ms in
	// one tick when several arrived together.
	if (deferGeneration && diskLoadsThisTick >= PLATFORM_DEFERRED_DISK_LOADS_PER_TICK)
		return blankChunk;
#endif
	bool readFailed = false;
#if PLATFORM_PROFILE_STREAMING
	const long_t chunkLoadStartNs = System::nanoTime();
#endif
	WorldLoadTrace::step("loadChunkFromFile");
	chunk = loadChunkFromFile(i, j, readFailed);
#if PLATFORM_PROFILE_STREAMING
	platformProfileChunkLoad(System::nanoTime() - chunkLoadStartNs);
#endif
#if PLATFORM_BOUNDED_WORLD
	if (chunk != nullptr && deferGeneration)
		++diskLoadsThisTick;
#endif
	if (chunk == nullptr && readFailed)
	{
		MC_LOG_ERROR("chunk", "ChunkProvider: refusing to regenerate unreadable chunk %d,%d\n", i, j);
		chunk = blankChunk;
	}
	else if (chunk == nullptr)
	{
#if PLATFORM_XBOX
		if (worldObj != nullptr && !worldObj->findingSpawnPoint)
		{
			const long freeKb = platformHeapFreeKb();
			if (freeKb >= 0 && freeKb < 3072)
				return blankChunk;
		}
#endif
#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
		if (deferGeneration)
		{
			enqueueGeneration(i, j);
			return blankChunk;
		}
#endif
		if (chunkProvider == nullptr)
		{
			chunk = blankChunk;
		}
		else
		{
#if PLATFORM_PROFILE_STREAMING
			const long_t generateStartNs = System::nanoTime();
#endif
			WorldLoadTrace::step("generate");
			chunk = chunkProvider->provideChunk(i, j);
#if PLATFORM_PROFILE_STREAMING
			platformProfileGenerate(System::nanoTime() - generateStartNs);
#endif
		}
	}
	if (chunk == nullptr)
		chunk = blankChunk;

	publishPreparedChunk(i, j, chunk);
	return chunk;
}

#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
void ChunkProvider::enqueueGeneration(int_t i, int_t j)
{
	const std::uint64_t key = chunkKey(i, j);
	if (generationQueued.insert(key).second)
		generationQueue.emplace_back(i, j);
}

void ChunkProvider::cancelQueuedGeneration(int_t i, int_t j)
{
	const std::uint64_t key = chunkKey(i, j);
	generationQueued.erase(key);
	generationQueue.erase(
		std::remove_if(generationQueue.begin(), generationQueue.end(),
			[i, j](const std::pair<int_t, int_t> &coord)
			{
				return coord.first == i && coord.second == j;
			}),
		generationQueue.end());

	ChunkProviderGenerate *generator = dynamic_cast<ChunkProviderGenerate *>(chunkProvider);
	if (generator != nullptr && generator->hasGenerationTask()
		&& generator->generationTaskX() == i && generator->generationTaskZ() == j)
	{
		generator->cancelGenerationTask();
	}
	ChunkProviderHell *hell = dynamic_cast<ChunkProviderHell *>(chunkProvider);
	if (hell != nullptr && hell->hasGenerationTask()
		&& hell->generationTaskX() == i && hell->generationTaskZ() == j)
	{
		hell->cancelGenerationTask();
	}
	ChunkProviderEnd *end = dynamic_cast<ChunkProviderEnd *>(chunkProvider);
	if (end != nullptr && end->hasGenerationTask()
		&& end->generationTaskX() == i && end->generationTaskZ() == j)
	{
		end->cancelGenerationTask();
	}
}

int_t ChunkProvider::countLoadedGenerationNeighbours(int_t i, int_t j) const
{
	int_t loaded = 0;
	for (int_t dx = -1; dx <= 1; ++dx)
	{
		for (int_t dz = -1; dz <= 1; ++dz)
		{
			if (dx == 0 && dz == 0)
				continue;

			const int_t neighbourX = JavaArithmetic::intAdd(i, dx);
			const int_t neighbourZ = JavaArithmetic::intAdd(j, dz);
			auto it = chunkMap.find(chunkKey(neighbourX, neighbourZ));
			if (it != chunkMap.end() && it->second != nullptr && it->second != blankChunk)
				++loaded;
		}
	}
	return loaded;
}

std::deque<std::pair<int_t, int_t>>::iterator ChunkProvider::selectNextGenerationCoordinate()
{
	auto best = generationQueue.begin();
	if (best == generationQueue.end())
		return best;

	auto chebyshevDistance = [this](const std::pair<int_t, int_t> &coord)
	{
		long_t dx = static_cast<long_t>(coord.first) - static_cast<long_t>(curChunkX);
		long_t dz = static_cast<long_t>(coord.second) - static_cast<long_t>(curChunkZ);
		if (dx < 0) dx = -dx;
		if (dz < 0) dz = -dz;
		return dx > dz ? dx : dz;
	};

	auto movementAlignment = [this](const std::pair<int_t, int_t> &coord)
	{
		const long_t dx = static_cast<long_t>(coord.first) - static_cast<long_t>(curChunkX);
		const long_t dz = static_cast<long_t>(coord.second) - static_cast<long_t>(curChunkZ);
		return dx * static_cast<long_t>(generationMoveX)
		     + dz * static_cast<long_t>(generationMoveZ);
	};

	long_t bestDistance = chebyshevDistance(*best);
	for (auto it = generationQueue.begin() + 1; it != generationQueue.end(); ++it)
	{
		const long_t distance = chebyshevDistance(*it);
		if (distance < bestDistance)
		{
			best = it;
			bestDistance = distance;
		}
	}

	int_t bestNeighbours = countLoadedGenerationNeighbours(best->first, best->second);
	long_t bestAlignment = movementAlignment(*best);
	for (auto it = generationQueue.begin(); it != generationQueue.end(); ++it)
	{
		if (it == best || chebyshevDistance(*it) != bestDistance)
			continue;

		const int_t neighbours = countLoadedGenerationNeighbours(it->first, it->second);
		if (neighbours < bestNeighbours)
			continue;

		const long_t alignment = movementAlignment(*it);
		if (neighbours > bestNeighbours || alignment > bestAlignment)
		{
			best = it;
			bestNeighbours = neighbours;
			bestAlignment = alignment;
		}
	}

	return best;
}

bool ChunkProvider::drainPendingGeneration(int_t stepBudget, bool &publishedChunk)
{
	return drainPendingGeneration(stepBudget,
		static_cast<long_t>(PLATFORM_GENERATION_BUDGET_US) * 1000LL, publishedChunk);
}

void ChunkProvider::serviceFrameGeneration()
{
	if (PLATFORM_GENERATION_STEPS_PER_FRAME <= 0)
		return;
	bool publishedChunk = false;
	drainPendingGeneration(PLATFORM_GENERATION_STEPS_PER_FRAME,
		static_cast<long_t>(PLATFORM_GENERATION_FRAME_BUDGET_US) * 1000LL, publishedChunk);
}

bool ChunkProvider::drainPendingGeneration(int_t stepBudget, long_t budgetNs, bool &publishedChunk)
{
	// publishedChunk reports the subset of the work below that actually adds a
	// chunk to chunkMap, which is a different question from the return value.
	// See the decoration gate in unload100OldestChunks().
	publishedChunk = false;
	if (stepBudget <= 0)
		return false;

	if (ChunkProviderHell *hell = dynamic_cast<ChunkProviderHell *>(chunkProvider))
		return drainPendingNetherGeneration(hell, stepBudget, budgetNs, publishedChunk);
	if (ChunkProviderEnd *end = dynamic_cast<ChunkProviderEnd *>(chunkProvider))
		return drainPendingEndGeneration(end, stepBudget, budgetNs, publishedChunk);

	ChunkProviderGenerate *generator = dynamic_cast<ChunkProviderGenerate *>(chunkProvider);
	if (generator == nullptr)
		return false;

	bool didWork = false;
	int_t steps = 0;
	// Both slices (tick and frame) come through here, so the shared frame
	// allowance is applied once, in one place.
	PlatformStreamingFrameBudgetScope frameBudgetScope;
	budgetNs = PlatformStreamingFrameBudget::clampUs(budgetNs / 1000LL) * 1000LL;
	const long_t budgetStartNs = budgetNs > 0 ? System::nanoTime() : 0;

	while (steps < stepBudget)
	{
		if (!generator->hasGenerationTask())
		{
			bool started = false;
			while (!generationQueue.empty())
			{
				auto coordIt = selectNextGenerationCoordinate();
				if (coordIt == generationQueue.end())
					break;
				const std::pair<int_t, int_t> coord = *coordIt;
				generationQueue.erase(coordIt);
				const std::uint64_t key = chunkKey(coord.first, coord.second);
				if (generationQueued.count(key) == 0)
					continue;

				const bool wanted = chunkMap.count(key) == 0
					&& (worldObj == nullptr || worldObj->findingSpawnPoint
						|| canChunkExist(coord.first, coord.second));
				if (!wanted)
				{
					generationQueued.erase(key);
					continue;
				}

				started = generator->beginGenerationTask(coord.first, coord.second);
				if (started)
					break;
				generationQueue.emplace_back(coord);
				return didWork;
			}
			if (!started)
				break;
		}

		const int_t taskX = generator->generationTaskX();
		const int_t taskZ = generator->generationTaskZ();
		const std::uint64_t key = chunkKey(taskX, taskZ);
		const bool wanted = chunkMap.count(key) == 0
			&& (worldObj == nullptr || worldObj->findingSpawnPoint || canChunkExist(taskX, taskZ));
		if (!wanted)
		{
			generator->cancelGenerationTask();
			generationQueued.erase(key);
			continue;
		}

		if (!generator->advanceGenerationTask())
			break;
		didWork = true;
		++steps;

		Chunk *completed = generator->takeGeneratedChunk();
		if (completed != nullptr)
		{
			generationQueued.erase(key);
			const bool stillWanted = chunkMap.count(key) == 0
				&& (worldObj == nullptr || worldObj->findingSpawnPoint || canChunkExist(taskX, taskZ));
			if (stillWanted)
			{
				publishPreparedChunk(taskX, taskZ, completed);
				publishedChunk = true;
			}
			else
			{
				delete completed;
			}
		}

		if (budgetNs > 0 && System::nanoTime() - budgetStartNs >= budgetNs)
			break;
	}
	return didWork;
}

bool ChunkProvider::isChunkGenerationPending(int_t i, int_t j) const
{
	return generationQueued.count(chunkKey(i, j)) != 0;
}

bool ChunkProvider::canPopulateNetherChunk(int_t i, int_t j)
{
	Chunk *c = getChunkIfExists(i, j);
	if (c == nullptr || c == blankChunk || c->isTerrainPopulated)
		return false;
	const int_t eastX = JavaArithmetic::intAdd(i, 1);
	const int_t southZ = JavaArithmetic::intAdd(j, 1);
	return chunkExistsForPopulate(eastX, j)
		&& chunkExistsForPopulate(i, southZ)
		&& chunkExistsForPopulate(eastX, southZ);
}

void ChunkProvider::enqueueNetherPopulateIfReady(int_t i, int_t j)
{
	if (!canPopulateNetherChunk(i, j))
		return;
	ChunkProviderHell *hell = dynamic_cast<ChunkProviderHell *>(chunkProvider);
	if (hell != nullptr && hell->hasPopulateTask()
		&& hell->populateTaskX() == i && hell->populateTaskZ() == j)
	{
		return;
	}
	ChunkProviderEnd *end = dynamic_cast<ChunkProviderEnd *>(chunkProvider);
	if (end != nullptr && end->hasPopulateTask()
		&& end->populateTaskX() == i && end->populateTaskZ() == j)
	{
		return;
	}
	const std::uint64_t key = chunkKey(i, j);
	if (netherPopulateQueued.insert(key).second)
		netherPopulateQueue.emplace_back(i, j);
}

void ChunkProvider::cancelQueuedNetherPopulate(int_t i, int_t j)
{
	const std::uint64_t key = chunkKey(i, j);
	if (netherPopulateQueued.erase(key) == 0)
		return;
	netherPopulateQueue.erase(
		std::remove_if(netherPopulateQueue.begin(), netherPopulateQueue.end(),
			[i, j](const std::pair<int_t, int_t> &coord)
			{
				return coord.first == i && coord.second == j;
			}),
		netherPopulateQueue.end());
}

bool ChunkProvider::drainPendingNetherGeneration(ChunkProviderHell *hell, int_t stepBudget,
                                                 long_t budgetNs, bool &publishedChunk)
{
	publishedChunk = false;
	if (hell == nullptr || stepBudget <= 0)
		return false;

	bool didWork = false;
	int_t steps = 0;
	PlatformStreamingFrameBudgetScope frameBudgetScope;
	budgetNs = PlatformStreamingFrameBudget::clampUs(budgetNs / 1000LL) * 1000LL;
	const long_t budgetStartNs = budgetNs > 0 ? System::nanoTime() : 0;

	auto chebDist = [this](int_t x, int_t z) -> long_t
	{
		long_t dx = static_cast<long_t>(x) - static_cast<long_t>(curChunkX);
		long_t dz = static_cast<long_t>(z) - static_cast<long_t>(curChunkZ);
		if (dx < 0) dx = -dx;
		if (dz < 0) dz = -dz;
		return dx > dz ? dx : dz;
	};

	while (steps < stepBudget)
	{
		// Prioritize nearby terrain (cheb <= 2) or an in-flight terrain task so
		// solid ground around the player arrives promptly, then interleave
		// sliced Nether decoration and further terrain under the same budget.
		bool preferTerrain = hell->hasGenerationTask();
		if (!preferTerrain && !generationQueue.empty())
		{
			if (!hell->hasPopulateTask() && netherPopulateQueue.empty())
			{
				preferTerrain = true;
			}
			else
			{
				auto nearestIt = selectNextGenerationCoordinate();
				if (nearestIt != generationQueue.end() && chebDist(nearestIt->first, nearestIt->second) <= 2)
					preferTerrain = true;
			}
		}

		if (preferTerrain)
		{
			if (!hell->hasGenerationTask())
			{
				bool started = false;
				while (!generationQueue.empty())
				{
					auto coordIt = selectNextGenerationCoordinate();
					if (coordIt == generationQueue.end())
						break;
					const std::pair<int_t, int_t> coord = *coordIt;
					generationQueue.erase(coordIt);
					const std::uint64_t key = chunkKey(coord.first, coord.second);
					if (generationQueued.count(key) == 0)
						continue;

					const bool wanted = chunkMap.count(key) == 0
						&& (worldObj == nullptr || worldObj->findingSpawnPoint
							|| canChunkExist(coord.first, coord.second));
					if (!wanted)
					{
						generationQueued.erase(key);
						continue;
					}

					hell->beginGenerationTask(coord.first, coord.second);
					started = true;
					break;
				}
				if (!started)
					continue;
			}

			const int_t taskX = hell->generationTaskX();
			const int_t taskZ = hell->generationTaskZ();
			const std::uint64_t key = chunkKey(taskX, taskZ);
			const bool wanted = chunkMap.count(key) == 0
				&& (worldObj == nullptr || worldObj->findingSpawnPoint || canChunkExist(taskX, taskZ));
			if (!wanted)
			{
				hell->cancelGenerationTask();
				generationQueued.erase(key);
				continue;
			}

			hell->advanceGenerationTask();
			didWork = true;
			++steps;

			Chunk *completed = hell->takeGeneratedChunk();
			if (completed != nullptr)
			{
				generationQueued.erase(key);
				const bool stillWanted = chunkMap.count(key) == 0
					&& (worldObj == nullptr || worldObj->findingSpawnPoint || canChunkExist(taskX, taskZ));
				if (stillWanted)
				{
					publishPreparedChunk(taskX, taskZ, completed);
					publishedChunk = true;
				}
				else
				{
					delete completed;
				}
			}
		}
		else if (hell->hasPopulateTask() || !netherPopulateQueue.empty())
		{
			if (!hell->hasPopulateTask())
			{
				bool started = false;
				while (!netherPopulateQueue.empty())
				{
					auto bestIt = netherPopulateQueue.begin();
					long_t bestDist = chebDist(bestIt->first, bestIt->second);
					for (auto it = netherPopulateQueue.begin() + 1; it != netherPopulateQueue.end(); ++it)
					{
						const long_t d = chebDist(it->first, it->second);
						if (d < bestDist)
						{
							bestDist = d;
							bestIt = it;
						}
					}
					const int_t px = bestIt->first;
					const int_t pz = bestIt->second;
					netherPopulateQueue.erase(bestIt);
					netherPopulateQueued.erase(chunkKey(px, pz));

					if (!canPopulateNetherChunk(px, pz))
						continue;
					hell->beginPopulateTask(this, px, pz);
					started = true;
					break;
				}
				if (!started)
				{
					if (generationQueue.empty())
						break;
					continue;
				}
			}

			const int_t popX = hell->populateTaskX();
			const int_t popZ = hell->populateTaskZ();
			Chunk *popChunk = getChunkIfExists(popX, popZ);
			if (popChunk == nullptr || popChunk == blankChunk || popChunk->isTerrainPopulated)
			{
				hell->cancelPopulateTask();
				continue;
			}

			const bool popDone = hell->advancePopulateTask(this);
			didWork = true;
			++steps;
			if (popDone)
			{
				popChunk = getChunkIfExists(popX, popZ);
				if (popChunk != nullptr && popChunk != blankChunk)
				{
					popChunk->isTerrainPopulated = true;
					popChunk->setChunkModified();
				}
			}
		}
		else
		{
			break;
		}

		if (budgetNs > 0 && System::nanoTime() - budgetStartNs >= budgetNs)
			break;
	}
	return didWork;
}

bool ChunkProvider::drainPendingEndGeneration(ChunkProviderEnd *end, int_t stepBudget,
                                              long_t budgetNs, bool &publishedChunk)
{
	publishedChunk = false;
	if (end == nullptr || stepBudget <= 0)
		return false;

	bool didWork = false;
	int_t steps = 0;
	PlatformStreamingFrameBudgetScope frameBudgetScope;
	budgetNs = PlatformStreamingFrameBudget::clampUs(budgetNs / 1000LL) * 1000LL;
	const long_t budgetStartNs = budgetNs > 0 ? System::nanoTime() : 0;

	auto chebDist = [this](int_t x, int_t z) -> long_t
	{
		long_t dx = static_cast<long_t>(x) - static_cast<long_t>(curChunkX);
		long_t dz = static_cast<long_t>(z) - static_cast<long_t>(curChunkZ);
		if (dx < 0) dx = -dx;
		if (dz < 0) dz = -dz;
		return dx > dz ? dx : dz;
	};

	while (steps < stepBudget)
	{
		bool preferTerrain = end->hasGenerationTask();
		if (!preferTerrain && !generationQueue.empty())
		{
			if (!end->hasPopulateTask() && netherPopulateQueue.empty())
			{
				preferTerrain = true;
			}
			else
			{
				auto nearestIt = selectNextGenerationCoordinate();
				if (nearestIt != generationQueue.end() && chebDist(nearestIt->first, nearestIt->second) <= 2)
					preferTerrain = true;
			}
		}

		if (preferTerrain)
		{
			if (!end->hasGenerationTask())
			{
				bool started = false;
				while (!generationQueue.empty())
				{
					auto coordIt = selectNextGenerationCoordinate();
					if (coordIt == generationQueue.end())
						break;
					const std::pair<int_t, int_t> coord = *coordIt;
					generationQueue.erase(coordIt);
					const std::uint64_t key = chunkKey(coord.first, coord.second);
					if (generationQueued.count(key) == 0)
						continue;

					const bool wanted = chunkMap.count(key) == 0
						&& (worldObj == nullptr || worldObj->findingSpawnPoint
							|| canChunkExist(coord.first, coord.second));
					if (!wanted)
					{
						generationQueued.erase(key);
						continue;
					}

					end->beginGenerationTask(coord.first, coord.second);
					started = true;
					break;
				}
				if (!started)
					continue;
			}

			const int_t taskX = end->generationTaskX();
			const int_t taskZ = end->generationTaskZ();
			const std::uint64_t key = chunkKey(taskX, taskZ);
			const bool wanted = chunkMap.count(key) == 0
				&& (worldObj == nullptr || worldObj->findingSpawnPoint || canChunkExist(taskX, taskZ));
			if (!wanted)
			{
				end->cancelGenerationTask();
				generationQueued.erase(key);
				continue;
			}

			end->advanceGenerationTask();
			didWork = true;
			++steps;

			Chunk *completed = end->takeGeneratedChunk();
			if (completed != nullptr)
			{
				generationQueued.erase(key);
				const bool stillWanted = chunkMap.count(key) == 0
					&& (worldObj == nullptr || worldObj->findingSpawnPoint || canChunkExist(taskX, taskZ));
				if (stillWanted)
				{
					publishPreparedChunk(taskX, taskZ, completed);
					publishedChunk = true;
				}
				else
				{
					delete completed;
				}
			}
		}
		else if (end->hasPopulateTask() || !netherPopulateQueue.empty())
		{
			if (!end->hasPopulateTask())
			{
				bool started = false;
				while (!netherPopulateQueue.empty())
				{
					auto bestIt = netherPopulateQueue.begin();
					long_t bestDist = chebDist(bestIt->first, bestIt->second);
					for (auto it = netherPopulateQueue.begin() + 1; it != netherPopulateQueue.end(); ++it)
					{
						const long_t d = chebDist(it->first, it->second);
						if (d < bestDist)
						{
							bestDist = d;
							bestIt = it;
						}
					}
					const int_t px = bestIt->first;
					const int_t pz = bestIt->second;
					netherPopulateQueue.erase(bestIt);
					netherPopulateQueued.erase(chunkKey(px, pz));

					if (!canPopulateNetherChunk(px, pz))
						continue;
					end->beginPopulateTask(this, px, pz);
					started = true;
					break;
				}
				if (!started)
				{
					if (generationQueue.empty())
						break;
					continue;
				}
			}

			const int_t popX = end->populateTaskX();
			const int_t popZ = end->populateTaskZ();
			Chunk *popChunk = getChunkIfExists(popX, popZ);
			if (popChunk == nullptr || popChunk == blankChunk || popChunk->isTerrainPopulated)
			{
				end->cancelPopulateTask();
				continue;
			}

			const bool popDone = end->advancePopulateTask(this);
			didWork = true;
			++steps;
			if (popDone)
			{
				popChunk = getChunkIfExists(popX, popZ);
				if (popChunk != nullptr && popChunk != blankChunk)
				{
					popChunk->isTerrainPopulated = true;
					popChunk->setChunkModified();
				}
			}
		}
		else
		{
			break;
		}

		if (budgetNs > 0 && System::nanoTime() - budgetStartNs >= budgetNs)
			break;
	}
	return didWork;
}

Chunk *ChunkProvider::provideChunkForMesh(int_t i, int_t j)
{
	if (worldObj != nullptr && worldObj->isLimitedWorld() &&
	    (worldObj->worldProvider == nullptr || worldObj->worldProvider->worldType == 0))
	{
		const int_t minChunk = worldObj->getWorldInfo() != nullptr ? worldObj->getWorldInfo()->getLimitedWorldMinChunk() : -8;
		const int_t maxChunk = worldObj->getWorldInfo() != nullptr ? worldObj->getWorldInfo()->getLimitedWorldMaxChunk() : 7;
		if (i < minChunk || i > maxChunk || j < minChunk || j > maxChunk)
			return blankChunk;
	}
#if PLATFORM_BOUNDED_WORLD
	if (worldObj != nullptr && !worldObj->findingSpawnPoint && !canChunkExist(i, j))
		return blankChunk;
#endif
	if (lastChunk != nullptr && i == lastChunkX && j == lastChunkZ)
		return lastChunk;

	const std::uint64_t key = chunkKey(i, j);
	auto it = chunkMap.find(key);
	if (it != chunkMap.end())
	{
		if (it->second != nullptr)
			it->second->lastAccessTick = currentWorldTime();
		if (it->second != nullptr && it->second != blankChunk)
		{
			lastChunk = it->second;
			lastChunkX = i;
			lastChunkZ = j;
		}
		return it->second;
	}

	if (worldObj == nullptr || !worldObj->findingSpawnPoint)
	{
#if PLATFORM_ASYNC_CHUNK_GENERATION
		if (asyncGenerationScheduler != nullptr && asyncGenerationScheduler->active())
		{
			const ChunkRequestStatus requestStatus = requestChunkDetailed(i, j);
			if (requestStatus == ChunkRequestStatus::Accepted)
			{
				asyncRequestedChunks.insert(key);
				requestChunkDetailed(i + 1, j);
				requestChunkDetailed(i, j + 1);
				requestChunkDetailed(i + 1, j + 1);
				return blankChunk;
			}
			else if (requestStatus == ChunkRequestStatus::AlreadyQueued)
			{
				asyncRequestedChunks.insert(key);
				return blankChunk;
			}
			else if (requestStatus == ChunkRequestStatus::QueueFull)
			{
				return blankChunk;
			}
		}
#endif
		// Never synchronously generate a missing column inside a render/mesh step
		// (even at cheb <= PLATFORM_GENERATE_SYNC_RADIUS): enqueue it into the
		// incremental generator and return blankChunk so the section waits cleanly.
		if (dynamic_cast<ChunkProviderGenerate *>(chunkProvider) != nullptr
			|| dynamic_cast<ChunkProviderHell *>(chunkProvider) != nullptr
			|| dynamic_cast<ChunkProviderEnd *>(chunkProvider) != nullptr)
		{
			if (generationQueued.count(key) != 0)
				return blankChunk;
			return prepareChunkInternal(i, j, true);
		}
	}
	return provideChunk(i, j);
}
#endif

Chunk *ChunkProvider::provideChunk(int_t i, int_t j)
{
	if (worldObj != nullptr && worldObj->isLimitedWorld() &&
	    (worldObj->worldProvider == nullptr || worldObj->worldProvider->worldType == 0))
	{
		const int_t minChunk = worldObj->getWorldInfo() != nullptr ? worldObj->getWorldInfo()->getLimitedWorldMinChunk() : -8;
		const int_t maxChunk = worldObj->getWorldInfo() != nullptr ? worldObj->getWorldInfo()->getLimitedWorldMaxChunk() : 7;
		if (i < minChunk || i > maxChunk || j < minChunk || j > maxChunk)
			return blankChunk;
	}
#if PLATFORM_BOUNDED_WORLD
	if (worldObj != nullptr && !worldObj->findingSpawnPoint && !canChunkExist(i, j))
		return blankChunk;
#endif
	// Fast path: same chunk as the previous lookup. Skips the chunkMap hash
	// lookup entirely and, same as before, does not bother updating the access
	// timestamp here -- a chunk only reached through this path is the one the
	// player is standing in, always inside the unload radius regardless of how
	// stale lastAccessTick is. Last-access tracking lives on the Chunk itself
	// now (see Chunk::lastAccessTick), not a side map keyed by chunk coordinate.
	if (lastChunk != nullptr && i == lastChunkX && j == lastChunkZ)
		return lastChunk;

	const std::uint64_t key = chunkKey(i, j);
	auto it = chunkMap.find(key);
	if (it == chunkMap.end())
	{
#if PLATFORM_ASYNC_CHUNK_GENERATION && PLATFORM_PC_LEGACY
		if (worldObj == nullptr || !worldObj->findingSpawnPoint)
		{
			long_t dcx = static_cast<long_t>(i) - static_cast<long_t>(curChunkX);
			long_t dcz = static_cast<long_t>(j) - static_cast<long_t>(curChunkZ);
			if (dcx < 0) dcx = -dcx;
			if (dcz < 0) dcz = -dcz;
			const long_t cheb = dcx > dcz ? dcx : dcz;
			const bool critical = cheb <= PLATFORM_GENERATE_SYNC_RADIUS;
			if (!critical && asyncGenerationScheduler != nullptr && asyncGenerationScheduler->active())
			{
				const ChunkRequestStatus requestStatus = requestChunkDetailed(i, j);
				if (requestStatus == ChunkRequestStatus::Accepted ||
					requestStatus == ChunkRequestStatus::AlreadyQueued ||
					requestStatus == ChunkRequestStatus::QueueFull)
					return blankChunk;
			}
		}
#endif
#if PLATFORM_BOUNDED_WORLD && PLATFORM_GENERATE_CHUNKS_PER_TICK > 0
		if (worldObj == nullptr || !worldObj->findingSpawnPoint)
		{
			long_t dcx = static_cast<long_t>(i) - static_cast<long_t>(curChunkX);
			long_t dcz = static_cast<long_t>(j) - static_cast<long_t>(curChunkZ);
			if (dcx < 0) dcx = -dcx;
			if (dcz < 0) dcz = -dcz;
			const long_t cheb = dcx > dcz ? dcx : dcz;
			bool critical = cheb <= PLATFORM_GENERATE_SYNC_RADIUS;
#if PLATFORM_ENTITY_CHUNK_RETENTION
			critical = critical || (worldObj != nullptr && worldObj->isChunkRequiredByRetainedEntity(i, j));
#endif
#if PLATFORM_ASYNC_CHUNK_GENERATION
			// Non-critical terrain can be queued on a low-priority generation service.
			// Minecraft keeps rendering the current frame until the completed chunk is
			// published on a later tick.
			if (!critical && asyncGenerationScheduler != nullptr && asyncGenerationScheduler->active())
			{
				if (asyncRequestedChunks.count(key) != 0)
				{
					// Avoid repeatedly asking the scheduler. A job the worker
					// dropped without a result (dispatch filter, failed
					// generation) is no longer queued there: forget it and ask
					// again, or the column would stay blank for good.
					if (asyncGenerationScheduler->isWorkingOn(i, j))
						return blankChunk;
					asyncRequestedChunks.erase(key);
				}

				const ChunkRequestStatus requestStatus = requestChunkDetailed(i, j);
				if (requestStatus == ChunkRequestStatus::Accepted)
				{
					asyncRequestedChunks.insert(key);
#if MC_LOG_LEVEL > 0
					stat_async++;
#endif
					requestChunkDetailed(i + 1, j);
					requestChunkDetailed(i, j + 1);
					requestChunkDetailed(i + 1, j + 1);
					return blankChunk;
				}
				else if (requestStatus == ChunkRequestStatus::AlreadyQueued)
				{
					asyncRequestedChunks.insert(key);
#if MC_LOG_LEVEL > 0
					stat_alreadyQueued++;
#endif
					return blankChunk;
				}
				else if (requestStatus == ChunkRequestStatus::QueueFull)
				{
#if MC_LOG_LEVEL > 0
					stat_queueFull++;
#endif
					return blankChunk;
				}
			}
#endif
#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
			ChunkProviderGenerate *incrementalGenerator = dynamic_cast<ChunkProviderGenerate *>(chunkProvider);
			ChunkProviderHell *incrementalHell = dynamic_cast<ChunkProviderHell *>(chunkProvider);
			ChunkProviderEnd *incrementalEnd = dynamic_cast<ChunkProviderEnd *>(chunkProvider);
			if (incrementalGenerator != nullptr || incrementalHell != nullptr || incrementalEnd != nullptr)
			{
				if (critical)
				{
					cancelQueuedGeneration(i, j);
				}
				else
				{
					if (generationQueued.count(key) != 0)
						return blankChunk;
#if MC_LOG_LEVEL > 0
					stat_sync++;
#endif
					return prepareChunkInternal(i, j, true);
				}
			}
#endif
			if (!critical && genChunksThisTick >= PLATFORM_GENERATE_CHUNKS_PER_TICK)
				return blankChunk;
			genChunksThisTick++;
#if MC_LOG_LEVEL > 0
			if (critical) stat_sync++;
#endif
		}
#endif
		return prepareChunk(i, j);
	}

	if (it->second != nullptr)
		it->second->lastAccessTick = currentWorldTime();
	if (it->second != nullptr && it->second != blankChunk)
	{
		lastChunk  = it->second;
		lastChunkX = i;
		lastChunkZ = j;
	}
	return it->second;
}

Chunk *ChunkProvider::loadChunkFromFile(int_t i, int_t j, bool &readFailed)
{
	readFailed = false;
	if (chunkLoader == nullptr) return nullptr;
	try
	{
		ChunkLoadStatus status = ChunkLoadStatus::Missing;
		Chunk *chunk = chunkLoader->loadChunk(worldObj, i, j, &status);
		readFailed = status == ChunkLoadStatus::ReadError;
		if (chunk != nullptr)
		{
			chunk->lastSaveTime = worldObj->getTotalWorldTime();
			if (chunkProvider != nullptr)
				chunkProvider->recreateStructures(i, j);
		}
		return chunk;
	}
	catch (...)
	{
		readFailed = true;
		MC_LOG_ERROR("chunk", "ChunkProvider::loadChunkFromFile - exception loading %d,%d\n", i, j);
	}
	return nullptr;
}

void ChunkProvider::saveExtraChunkData(Chunk *chunk)
{
	if (chunkLoader == nullptr || chunk == nullptr || chunk == blankChunk) return;
	try
	{
		chunkLoader->saveExtraChunkData(worldObj, chunk);
	}
	catch (...)
	{
		MC_LOG_ERROR("chunk", "ChunkProvider::saveExtraChunkData - exception\n");
	}
}

void ChunkProvider::saveChunkToFile(Chunk *chunk)
{
	if (chunkLoader == nullptr || chunk == nullptr || chunk == blankChunk) return;
	try
	{
		chunk->lastSaveTime = worldObj->getTotalWorldTime();
		chunkLoader->saveChunk(worldObj, chunk);
	}
	catch (...)
	{
		MC_LOG_ERROR("chunk", "ChunkProvider::saveChunkToFile - exception\n");
	}
}

#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
// Where the Xbox "chunkUnload" tick phase goes (user 09-12-2026: 40-63 ms per
// tick with no slow chunk save left after 5cd88cab). The phase holds generation,
// decoration, eviction, the loader tick and the child provider, so split it.
static int_t s_unloadSaves = 0;
static long_t s_unloadSaveNs = 0;
static long_t s_unloadFreeNs = 0;
#endif

#if XBOX_AUTOPILOT
// Test builds: D:\\gentest.txt lists chunk regions ("cx cz size" per line). Each one is generated and
// populated here, on the main thread, in row order, with no ticks and no worker in between: the only
// way to get (a) CPU time per phase that no other thread interrupts and (b) the same populate order in
// two builds, so every block, metadata, height and light byte can be compared between them. World
// sets findingSpawnPoint around the call, which makes the provider generate synchronously anywhere.
extern void autotestGenPhasesReset();
extern void autotestGenPhasesLog(const char *label, int chunks, int populates);

void ChunkProvider::autotestGenRegions()
{
	FILE *f = std::fopen("D:\\gentest.txt", "r");
	if (f == nullptr)
		return;
	int cx0 = 0, cz0 = 0, size = 0;
	while (std::fscanf(f, "%d %d %d", &cx0, &cz0, &size) == 3)
	{
		autotestGenPhasesReset();
		const long_t start = System::nanoTime();
		for (int_t z = cz0; z < cz0 + size; ++z)
			for (int_t x = cx0; x < cx0 + size; ++x)
				prepareChunk(x, z);
		const long_t total = System::nanoTime() - start;
		MC_LOG_INFO("gentest", "region %d %d size %d: total=%.1fms\n", cx0, cz0, size, total / 1e6);
		char label[48];
		std::snprintf(label, sizeof(label), "%d %d", cx0, cz0);
		autotestGenPhasesLog(label, size * size, (size - 1) * (size - 1));
		for (int_t z = cz0; z < cz0 + size; ++z)
			for (int_t x = cx0; x < cx0 + size; ++x)
			{
				Chunk *chunk = provideChunk(x, z);
				std::uint32_t blocks = 2166136261u, light = 2166136261u;
				for (int_t y = 0; y < 256; ++y)
					for (int_t bz = 0; bz < 16; ++bz)
						for (int_t bx = 0; bx < 16; ++bx)
						{
							blocks = (blocks ^ static_cast<std::uint32_t>(chunk->getBlockID(bx, y, bz))) * 16777619u;
							blocks = (blocks ^ static_cast<std::uint32_t>(chunk->getBlockMetadata(bx, y, bz))) * 16777619u;
							light = (light ^ static_cast<std::uint32_t>(chunk->getSavedLightValue(EnumSkyBlock::Sky, bx, y, bz))) * 16777619u;
							light = (light ^ static_cast<std::uint32_t>(chunk->getSavedLightValue(EnumSkyBlock::Block, bx, y, bz))) * 16777619u;
						}
				for (int_t i = 0; i < 256; ++i)
					light = (light ^ static_cast<std::uint32_t>(chunk->heightMap[i])) * 16777619u;
				MC_LOG_INFO("gentest", "chunk %d %d blocks %08x light %08x\n", (int)x, (int)z, blocks, light);
			}
		// Drop the region without writing it to the test console's disk. Every
		// chunk leaves the map first and they are freed after, with
		// findingSpawnPoint off: a chest invalidated on unload looks at its
		// neighbour, and one chunk at a time that neighbour was either freed
		// already or, still in synchronous mode, generated again in the middle
		// of the unload (the 1.6.4 harness crashed that way, buzon 247; from
		// 641c3dfe there).
		const bool wasFindingSpawn = worldObj != nullptr && worldObj->findingSpawnPoint;
		if (worldObj != nullptr)
			worldObj->findingSpawnPoint = false;
		std::vector<std::pair<std::uint64_t, Chunk *>> dropped;
		for (int_t z = cz0; z < cz0 + size; ++z)
			for (int_t x = cx0; x < cx0 + size; ++x)
			{
				auto it = chunkMap.find(chunkKey(x, z));
				if (it == chunkMap.end() || it->second == nullptr || it->second == blankChunk)
					continue;
				dropped.emplace_back(it->first, it->second);
				chunkList.erase(std::remove(chunkList.begin(), chunkList.end(), it->second), chunkList.end());
				chunkMap.erase(it);
			}
		markChunkTopologyChanged();
		for (const auto &entry : dropped)
		{
			entry.second->neverSave = true;
			unloadChunk(entry.first, entry.second);
		}
		if (worldObj != nullptr)
			worldObj->findingSpawnPoint = wasFindingSpawn;
	}
	std::fclose(f);
	MC_LOG_INFO("gentest", "done\n");
}
#endif

void ChunkProvider::unloadChunk(std::uint64_t key, Chunk *chunk)
{
#if XBOX_AUTOPILOT
	if (chunk != nullptr)
		MC_LOG_INFO("genpub", "gone %d %d\n", (int)chunk->xPosition, (int)chunk->zPosition);
#endif
	(void)key; // no longer needed: last-access tracking moved onto Chunk itself
	if (chunk == nullptr || chunk == blankChunk)
		return;

	// Drop the single-entry cache if it points at the chunk being freed.
	if (lastChunk == chunk)
		lastChunk = nullptr;

#if PLATFORM_SAVE_RUNTIME_CHUNK_EDITS_ON_UNLOAD
	// PS2 serializes only gameplay-edited chunks here. Generated/lighting-only
	// dirtiness stays memory-only so walking does not create continuous writes.
	if (!chunk->neverSave && (chunk->isRuntimeSaveRequired() || (chunk->hasEntities && chunk->isModified)))
	{
#if PLATFORM_PROFILE_STREAMING
		const long_t unloadSaveStartNs = System::nanoTime();
#endif
		saveChunkToFile(chunk);
		chunk->isModified = false;
		chunk->clearRuntimeSaveRequired();
		saveExtraChunkData(chunk);
#if PLATFORM_PROFILE_STREAMING
		platformProfileUnloadSave(System::nanoTime() - unloadSaveStartNs);
#endif
	}
#elif !PLATFORM_CONSOLE_LOW
	// Unloading must not force a disk write for clean chunks. The v10 cache
	// optimization saved every chunk on eviction, which caused heavy IO spikes
	// while walking. Save only chunks that Java would consider dirty/stale.
	if (!chunk->neverSave && chunk->needsSaving(false))
	{
#if PLATFORM_PROFILE_STREAMING
		const long_t unloadSaveStartNs = System::nanoTime();
#endif
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
		const long_t splitSaveNs = System::nanoTime();
#endif
		saveChunkToFile(chunk);
		chunk->isModified = false;
		chunk->clearRuntimeSaveRequired();
		saveExtraChunkData(chunk);
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
		s_unloadSaves++;
		s_unloadSaveNs += System::nanoTime() - splitSaveNs;
#endif
#if PLATFORM_PROFILE_STREAMING
		platformProfileUnloadSave(System::nanoTime() - unloadSaveStartNs);
#endif
	}
#endif

#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t splitFreeNs = System::nanoTime();
#endif
	chunk->onChunkUnload();
	// Invalidating tile entities can query neighbouring blocks and repopulate
	// the one-entry cache with this chunk after the pre-unload clear above.
	// Drop it again before freeing the chunk so the next lookup cannot reuse
	// the now-dangling pointer.
	if (lastChunk == chunk)
		lastChunk = nullptr;
	delete chunk;
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	s_unloadFreeNs += System::nanoTime() - splitFreeNs;
#endif
}

bool ChunkProvider::isChunkPopulationPending(int_t i, int_t j) const
{
#if PLATFORM_DEFERRED_POPULATE
	return populateQueued.find(chunkKey(i, j)) != populateQueued.end();
#elif PLATFORM_INCREMENTAL_CHUNK_GENERATION
	if (netherPopulateQueued.find(chunkKey(i, j)) != netherPopulateQueued.end())
		return true;
	const ChunkProviderHell *hell = dynamic_cast<const ChunkProviderHell *>(chunkProvider);
	if (hell != nullptr && hell->hasPopulateTask()
		&& hell->populateTaskX() == i && hell->populateTaskZ() == j)
	{
		return true;
	}
	const ChunkProviderEnd *end = dynamic_cast<const ChunkProviderEnd *>(chunkProvider);
	if (end != nullptr && end->hasPopulateTask()
		&& end->populateTaskX() == i && end->populateTaskZ() == j)
	{
		return true;
	}
	return false;
#else
	(void)i;
	(void)j;
	return false;
#endif
}

void ChunkProvider::populate(IChunkProvider *ichunkprovider, int_t i, int_t j)
{
#if PLATFORM_DEFERRED_POPULATE
	while (!populateDeferredStep(i, j))
	{
	}
#else
	Chunk *chunk = provideChunk(i, j);
	if (chunk != nullptr && chunk != blankChunk && !chunk->isTerrainPopulated)
	{
#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
		cancelQueuedNetherPopulate(i, j);
		if (ChunkProviderHell *hell = dynamic_cast<ChunkProviderHell *>(chunkProvider))
		{
			if (hell->hasPopulateTask() && hell->populateTaskX() == i && hell->populateTaskZ() == j)
			{
				while (!hell->advancePopulateTask(ichunkprovider))
				{
				}
				chunk->isTerrainPopulated = true;
				chunk->setChunkModified();
				return;
			}
		}
		if (ChunkProviderEnd *end = dynamic_cast<ChunkProviderEnd *>(chunkProvider))
		{
			if (end->hasPopulateTask() && end->populateTaskX() == i && end->populateTaskZ() == j)
			{
				while (!end->advancePopulateTask(ichunkprovider))
				{
				}
				chunk->isTerrainPopulated = true;
				chunk->setChunkModified();
				return;
			}
		}
#endif
		chunk->isTerrainPopulated = true;
		if (chunkProvider != nullptr)
		{
			struct SquareScope
			{
				World *world;
				World::PopulationSquare previous;
				SquareScope(World *w, int_t x, int_t z) : world(w)
				{
					if (world != nullptr)
						previous = world->bindPopulationSquare(x, z);
				}
				~SquareScope()
				{
					if (world != nullptr)
						world->restorePopulationSquare(previous);
				}
			} squareScope(worldObj, i, j);
#if PLATFORM_XBOX && PLATFORM_ASYNC_CHUNK_GENERATION && MC_LOG_LEVEL > 0
			const long_t populateStartNs = System::nanoTime();
#endif
			chunkProvider->populate(ichunkprovider, i, j);
			chunk->setChunkModified();
#if PLATFORM_XBOX && PLATFORM_ASYNC_CHUNK_GENERATION && MC_LOG_LEVEL > 0
			s_publishPopulateNs += System::nanoTime() - populateStartNs;
			++s_publishPopulateCount;
#endif
		}
	}
#endif
}

#if PLATFORM_DEFERRED_POPULATE
bool ChunkProvider::populateDeferredBatch(int_t i, int_t j, int_t maxSteps, long_t deadlineNs, int_t &stepsRun)
{
	stepsRun = 0;
	Chunk *chunk = provideChunk(i, j);
	if (chunk == nullptr || chunk == blankChunk || chunk->isTerrainPopulated)
		return true;
	if (chunkProvider == nullptr)
	{
		chunk->isTerrainPopulated = true;
		stepsRun = 1;
		return true;
	}

	Chunk *populationChunks[POPULATION_FOOTPRINT_AXIS * POPULATION_FOOTPRINT_AXIS] = {};
	std::uint32_t before[POPULATION_FOOTPRINT_AXIS * POPULATION_FOOTPRINT_AXIS]
	                    [POPULATION_SECTION_COUNT] = {};
	for (int_t dz = 0; dz < POPULATION_FOOTPRINT_AXIS; ++dz)
	{
		for (int_t dx = 0; dx < POPULATION_FOOTPRINT_AXIS; ++dx)
		{
			const int_t footprintIndex = dz * POPULATION_FOOTPRINT_AXIS + dx;
			Chunk *footprintChunk = getLoadedChunk(JavaArithmetic::intAdd(i, dx), JavaArithmetic::intAdd(j, dz));
			populationChunks[footprintIndex] = footprintChunk;
			for (int_t sectionY = 0; sectionY < POPULATION_SECTION_COUNT; ++sectionY)
			{
				before[footprintIndex][sectionY] = footprintChunk != nullptr
					? footprintChunk->getBlockSectionRevision(sectionY)
					: 0u;
			}
		}
	}

	if (worldObj != nullptr)
		worldObj->beginPopulationFastPath(i, j);

	bool complete = false;
	try
	{
		while (stepsRun < maxSteps && !complete)
		{
			complete = chunkProvider->populateStep(this, i, j);
			++stepsRun;
			if (deadlineNs > 0 && System::nanoTime() >= deadlineNs)
				break;
		}
	}
	catch (...)
	{
		if (worldObj != nullptr)
			worldObj->endPopulationFastPath();
		throw;
	}

	if (worldObj != nullptr)
		worldObj->endPopulationFastPath();

	if (worldObj != nullptr)
	{
		for (int_t footprintIndex = 0;
			 footprintIndex < POPULATION_FOOTPRINT_AXIS * POPULATION_FOOTPRINT_AXIS;
			 ++footprintIndex)
		{
			Chunk *footprintChunk = populationChunks[footprintIndex];
			if (footprintChunk == nullptr || footprintChunk == blankChunk)
				continue;

			for (int_t sectionY = 0; sectionY < POPULATION_SECTION_COUNT; ++sectionY)
			{
				if (before[footprintIndex][sectionY] ==
					footprintChunk->getBlockSectionRevision(sectionY))
					continue;

				const int_t minX = JavaArithmetic::intMul(footprintChunk->xPosition, 16);
				const int_t minY = sectionY << 4;
				const int_t minZ = JavaArithmetic::intMul(footprintChunk->zPosition, 16);
				worldObj->markBlocksDirty(minX, minY, minZ,
				                          JavaArithmetic::intAdd(minX, 15), minY + 15,
				                          JavaArithmetic::intAdd(minZ, 15));
			}
		}
	}

	if (complete)
	{
		chunk->isTerrainPopulated = true;
		chunk->setChunkModified();
	}
	return complete;
}

bool ChunkProvider::populateDeferredStep(int_t i, int_t j)
{
	int_t stepsRun = 0;
	return populateDeferredBatch(i, j, 1, 0, stepsRun);
}

Chunk *ChunkProvider::getLoadedChunk(int_t i, int_t j)
{
	auto it = chunkMap.find(chunkKey(i, j));
	return it != chunkMap.end() ? it->second : nullptr;
}

bool ChunkProvider::canPopulateChunk(int_t i, int_t j)
{
	// Read straight from the map -- never call provideChunk() here, or the gate
	// would force-generate the very neighbours we are only meant to test for.
	Chunk *c = getLoadedChunk(i, j);
	if (c == nullptr || c == blankChunk || c->isTerrainPopulated)
		return false;
	// Decoration writes up to +8 blocks into the +x/+z neighbours, so they (and
	// the diagonal) must already exist. Same invariant the inline path enforced.
	const int_t eastX = JavaArithmetic::intAdd(i, 1);
	const int_t southZ = JavaArithmetic::intAdd(j, 1);
	return chunkExistsForPopulate(eastX, j)
		&& chunkExistsForPopulate(i, southZ)
		&& chunkExistsForPopulate(eastX, southZ);
}

void ChunkProvider::enqueuePopulate(int_t i, int_t j)
{
#if PLATFORM_POPULATE_CHUNKS_PER_TICK <= 0
	// Deferred decoration is disabled on this platform; do not let the queue grow
	// (drainPendingPopulate never runs, so entries would accumulate forever).
	(void)i; (void)j;
	return;
#else
	Chunk *c = getLoadedChunk(i, j);
	if (c == nullptr || c == blankChunk || c->isTerrainPopulated)
		return;
	const std::uint64_t key = chunkKey(i, j);
	if (populateQueued.insert(key).second)
		populateQueue.emplace_back(i, j);
#endif
}

void ChunkProvider::drainPendingPopulate(int_t budget)
{
	if (budget <= 0)
		return;
	// Bound the scan to the current queue length so dropping not-yet-ready entries
	// cannot spin. A dropped chunk is re-enqueued when its last missing neighbour
	// is generated (that prepareChunk enqueues this chunk as one of its four).
	int_t scan = (int_t)populateQueue.size();
	int_t steps = 0;
#if PLATFORM_POPULATE_BUDGET_US > 0
	PlatformStreamingFrameBudgetScope frameBudgetScope;
	const long_t budgetStartNs = System::nanoTime();
	const long_t budgetNs =
		PlatformStreamingFrameBudget::clampUs((long_t)PLATFORM_POPULATE_BUDGET_US) * 1000LL;
	const long_t deadlineNs = budgetStartNs + budgetNs;
#else
	const long_t deadlineNs = 0;
#endif
	while (steps < budget && scan-- > 0 && !populateQueue.empty())
	{
		const std::pair<int_t, int_t> coord = populateQueue.front();
		populateQueue.pop_front();
		const std::uint64_t key = chunkKey(coord.first, coord.second);

		// Keep the key registered while the step runs. Population writes dirty
		// render sections before populateDeferredStep() returns, and the Legacy
		// renderer uses this set to coalesce those mutations instead of restarting
		// an active staging mesh. It also prevents recursive enqueue attempts from
		// creating a duplicate queue entry for the chunk currently being processed.
		if (!canPopulateChunk(coord.first, coord.second))
		{
			populateQueued.erase(key);
			continue;
		}

		int_t batchSteps = 0;
		const bool complete = populateDeferredBatch(
			coord.first, coord.second, budget - steps, deadlineNs, batchSteps);
		steps += batchSteps;
		if (!complete)
		{
			populateQueue.emplace_front(coord);
			scan++;
		}
		else
		{
			populateQueued.erase(key);
		}
#if PLATFORM_POPULATE_BUDGET_US > 0
		if (System::nanoTime() - budgetStartNs >= budgetNs)
			break;
#endif
		if (!complete)
			continue;
	}
}
#endif

bool ChunkProvider::saveChunks(bool flag, IProgressUpdate *iprogressupdate)
{
#if PLATFORM_XBOX && PLATFORM_ASYNC_CHUNK_GENERATION
	// Leaving the world: finish what would already have been decorated.
	if (flag)
		runPendingDecorations(true);
#endif
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t saveStartNs = System::nanoTime();
#endif
	// Structure data first: the chunk loop below may return early on autosaves.
	if (chunkProvider != nullptr)
		chunkProvider->saveStructureData(!flag);
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t saveStructuresNs = System::nanoTime() - saveStartNs;
#endif
	// Chunk persistence is region-file backed. Runtime autosaves call this with
	// flag=false from inside World::tick(), so keep that path deliberately small:
	// compressing and writing a large dirty batch synchronously produces a visible
	// libfat stall. Full/menu saves still drain every dirty chunk and flush the
	// RegionFile cache through saveExtraData() below.
	int_t saved = 0;
	int_t totalToSave = 0;
	if (iprogressupdate != nullptr)
	{
		for (Chunk *chunk : chunkList)
		{
			if (chunk != nullptr && chunk != blankChunk && chunk->needsSaving(flag))
				totalToSave++;
		}
	}

	int_t progress = 0;
	for (Chunk *chunk : chunkList)
	{
		if (chunk == nullptr || chunk == blankChunk) continue;
		if (flag && !chunk->neverSave)
			saveExtraChunkData(chunk);
		if (!chunk->needsSaving(flag))
			continue;
		saveChunkToFile(chunk);
		chunk->isModified = false;
		chunk->clearRuntimeSaveRequired();
		++saved;

		// Java can let the threaded writer queue grow because the desktop JVM has
		// a large GC heap.  In this C++ port every queued chunk owns a complete NBT
		// tree until the writer consumes it.  A new-world full save can otherwise
		// retain hundreds of chunk NBT trees at once and exhaust/fragment the heap
		// while the loading screen says "Saving chunks".  Drain in bounded batches
		// without changing which chunks are saved or the on-disk format.
		if (flag && (saved % std::max<int_t>(1, PLATFORM_INCREMENTAL_CHUNK_SAVE_LIMIT)) == 0)
			ThreadedFileIOBase::threadedIOInstance.waitForFinish();

		// Release 1.2.5 uses 24 here. Platform tuning may lower the batch on
		// storage-constrained consoles without changing desktop/parity behavior.
		if (saved == PLATFORM_INCREMENTAL_CHUNK_SAVE_LIMIT && !flag)
		{
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
			// The pause menu calls this once per frame until nothing is left.
			MC_LOG_INFO("save", "chunk batch %d in %.1fms (structures %.1f)\n", (int)saved,
				(System::nanoTime() - saveStartNs) / 1e6, saveStructuresNs / 1e6);
#endif
			return false;
		}
		if (iprogressupdate != nullptr && totalToSave > 0 && ++progress % 10 == 0)
			iprogressupdate->setLoadingProgress((progress * 100) / totalToSave);
	}
	if (flag)
	{
		if (chunkLoader == nullptr) return true;
		chunkLoader->saveExtraData();
	}
	return true;
}

int_t ChunkProvider::saveSomeChunks(int_t maxChunks, bool withStructures)
{
	// Same choice of chunks as saveChunks(false): the first dirty ones in
	// chunkList; each is cleared as it is saved, so successive calls move on.
	if (withStructures && chunkProvider != nullptr)
		chunkProvider->saveStructureData(true);
	int_t saved = 0;
	for (Chunk *chunk : chunkList)
	{
		if (saved >= maxChunks)
			break;
		if (chunk == nullptr || chunk == blankChunk || !chunk->needsSaving(false))
			continue;
		saveChunkToFile(chunk);
		chunk->isModified = false;
		chunk->clearRuntimeSaveRequired();
		++saved;
	}
	return saved;
}

bool ChunkProvider::unload100OldestChunks()
{
#if MC_LOG_LEVEL > 0
	long_t currentTimeMs = System::currentTimeMillis();
	if (JavaArithmetic::longSub(currentTimeMs, stat_lastLog) >= 5000LL)
	{
		int_t pendingCount = 0, completedCount = 0;
		long_t workerMs = 0;
#if PLATFORM_ASYNC_CHUNK_GENERATION
		if (asyncGenerationScheduler != nullptr)
		{
			asyncGenerationScheduler->queueSizes(pendingCount, completedCount);
			workerMs = asyncGenerationScheduler->getAndResetWorkerTimeNs() / 1000000;
		}
#endif
		MC_LOG_INFO("xbox.async", "workerMs=%d sync=%d async=%d queued=%d qFull=%d popN=%d adopted=%d pending=%d done=%d\n",
			(int_t)workerMs, (int_t)stat_sync, (int_t)stat_async, (int_t)stat_alreadyQueued, (int_t)stat_queueFull, (int_t)stat_popNeighbour, (int_t)stat_adopted, (int_t)pendingCount, (int_t)completedCount);
		stat_sync = 0;
		stat_async = 0;
		stat_alreadyQueued = 0;
		stat_queueFull = 0;
		stat_popNeighbour = 0;
		stat_adopted = 0;
		stat_lastLog = currentTimeMs;
	}
#endif
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t splitStartNs = System::nanoTime();
	s_unloadSaves = 0;
	s_unloadSaveNs = 0;
	s_unloadFreeNs = 0;
#endif
#if PLATFORM_DEFERRED_POPULATE
	bool publishedThisTick = false;
#endif
#if PLATFORM_BOUNDED_WORLD
	// Per-tick hook (World::tick calls this once). Refill the synchronous-generation
	// budget for the new tick. Deferred decoration has its own feature gate below
	// so unbounded low-end desktop profiles can reuse it without adopting the
	// console chunk-cache policy.
	genChunksThisTick = 0;
	diskLoadsThisTick = 0;
#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
#if PLATFORM_PROFILE_STREAMING
	const long_t generationStartNs = System::nanoTime();
#endif
	bool incrementalPublishedChunk = false;
	const bool incrementalGenerationWorked =
		drainPendingGeneration(PLATFORM_GENERATION_STEPS_PER_TICK, incrementalPublishedChunk);
#if PLATFORM_PROFILE_STREAMING
	if (incrementalGenerationWorked)
		platformProfileGenerate(System::nanoTime() - generationStartNs);
#endif
#if PLATFORM_DEFERRED_POPULATE
	// Advancing a stage does NOT reduce the decoration budget, publishing does
	// -- the same rule the async block below documents at length, applied to the
	// incremental generator.
	//
	// drainPendingGeneration() reports work for any advanced stage, and a chunk
	// takes five to eight of them (ChunkProviderGenerate::advanceGenerationTask).
	// While the player explores the generation queue is never empty, so gating on
	// the old flag closed this branch on essentially every tick: decoration did
	// not slow down, it stopped, and chunks stayed terrain-complete and bare for
	// as long as the walk lasted.
	//
	// Publishing is the tick that actually adds the column to chunkMap and builds
	// its skylight, so that one decorates on the reduced budget instead. Every
	// other generation tick now pays at most one extra PLATFORM_POPULATE_BUDGET_US.
	publishedThisTick = incrementalPublishedChunk;
#endif
#endif
#endif
#if PLATFORM_ASYNC_CHUNK_GENERATION
	const bool asyncPublishedChunk = drainAsyncGeneratedChunks(PLATFORM_ASYNC_GENERATION_PUBLISH_PER_TICK);
	// Dispatching does NOT reduce the decoration budget, publishing does.
	//
	// ChunkGenerationScheduler::dispatch() moves a coordinate from the pending
	// queue to the worker's queue under a mutex and returns; the generation
	// itself runs on ChunkGenerationScheduler::runWorker(). Letting dispatch close
	// this gate costs the whole decoration budget of every tick that
	// queued a request -- while the player explores, nearly all of them. The
	// decorator is one feature per step (see BiomeDecorator's stage machine), so
	// starving it does not slow decoration down, it stops it: chunks stayed
	// terrain-complete and undecorated for as long as the player kept walking.
	// Trees are what you notice, because they sit late in that order, after the
	// ores, clay and sand that are underground or unremarkable.
	//
	// Publishing is a real generation frame -- drainAsyncGeneratedChunks() is
	// what adds the ~80 KB column to chunkMap and regenerates its skylight -- so
	// that one decorates on PLATFORM_POPULATE_STEPS_AFTER_PUBLISH instead of the
	// full budget. It is a smaller share, not a stand-down: once the worker is
	// fed at its queue limit a result is ready on nearly every tick, and a gate
	// that closes on every publish is a gate that never opens.
	drainAsyncGenerationRequests(PLATFORM_ASYNC_GENERATION_REQUESTS_PER_TICK);
#if PLATFORM_DEFERRED_POPULATE
	publishedThisTick = publishedThisTick || asyncPublishedChunk;
#endif
#endif

#if PLATFORM_DEFERRED_POPULATE
	{
		const int_t populateSteps = publishedThisTick
			? PLATFORM_POPULATE_STEPS_AFTER_PUBLISH
			: PLATFORM_POPULATE_STEPS_PER_TICK;
#if PLATFORM_PROFILE_STREAMING
		const long_t populateStartNs = System::nanoTime();
#endif
		// A budget of 0 returns immediately, which is what the platforms that
		// keep PLATFORM_POPULATE_STEPS_AFTER_PUBLISH at 0 rely on.
		drainPendingPopulate(populateSteps);
#if PLATFORM_PROFILE_STREAMING
		platformProfilePopulate(System::nanoTime() - populateStartNs);
#endif
	}
#endif

#if PLATFORM_PROFILE_STREAMING
	const long_t chunkEvictStartNs = System::nanoTime();
#endif
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t splitEvictNs = System::nanoTime();
#endif
	int_t unloaded = 0;
	ISaveHandler *saveHandler = worldObj != nullptr ? worldObj->getSaveHandler() : nullptr;
	const ChunkMemoryPolicy::RetentionPolicy retentionPolicy =
		ChunkMemoryPolicy::retentionPolicy(saveHandler != nullptr && saveHandler->isReadOnly());

	// Old explicit drop queue, kept for compatibility with the decompiled layout.
	while (!droppedChunksSet.empty() && unloaded < retentionPolicy.maxUnloadsPerTick)
	{
		std::uint64_t key = *droppedChunksSet.begin();
		droppedChunksSet.erase(droppedChunksSet.begin());

		auto it = chunkMap.find(key);
		if (it == chunkMap.end())
			continue;

		Chunk *chunk = it->second;
		unloadChunk(key, chunk);
		chunkMap.erase(it);
		markChunkTopologyChanged();
		chunkList.erase(std::remove(chunkList.begin(), chunkList.end(), chunk), chunkList.end());
		unloaded++;
	}

	// Real distance-based unload: the previous port never inserted into
	// droppedChunksSet, so chunks stayed in memory forever. This keeps the visible
	// radius plus margin, and removes only chunks that are already outside it.
	//
	// EMERGENCY UNLOAD: if the resident chunk map has grown well past what the
	// unload radius should ever hold, ignore MAX_UNLOADS_PER_TICK and the time
	// gate and drain out-of-radius chunks at an accelerated bounded rate. Without this, a burst
	// that gets chunks into the map faster than 8/tick can drain them (e.g. a
	// stall or a hitch during initial load bunching several ticks' worth of
	// requests together) lets the map grow without bound until the heap is
	// exhausted -- this mirrors the equivalent fix in
	// ChunkProviderLoadOrGenerate::unload100OldestChunks; both cache tiers need
	// it since ChunkProvider is the one actually in the World::getChunkProvider()
	// path.
	const size_t maxResidentChunks = (size_t)((chunkUnloadRadius * 2 + 1) * (chunkUnloadRadius * 2 + 1));
	size_t chunksOutsideRadius = 0;
	for (const auto &entry : chunkMap)
	{
		Chunk *chunk = entry.second;
		if (chunk != nullptr && chunk != blankChunk
			&& isOutsideUnloadRadius(chunk->xPosition, chunk->zPosition))
		{
			chunksOutsideRadius++;
		}
	}
#if PLATFORM_XBOX
	const long unloadFreeKb = platformHeapFreeKb();
	const bool lowMemoryPressure = unloadFreeKb >= 0 && unloadFreeKb < 4096;
	const bool emergency = (chunkMap.size() > maxResidentChunks || lowMemoryPressure) && chunksOutsideRadius > 0;
#else
	const bool emergency = chunkMap.size() > maxResidentChunks && chunksOutsideRadius > 0;
#endif
	const int_t unloadLimit = ChunkMemoryPolicy::unloadLimit(retentionPolicy, emergency);

	const long_t now = currentWorldTime();
#if PLATFORM_XBOX
	int_t savingUnloadsThisTick = 0;
#endif
	for (auto it = chunkMap.begin(); it != chunkMap.end() && unloaded < unloadLimit; )
	{
		Chunk *chunk = it->second;
		if (chunk == nullptr || chunk == blankChunk)
		{
			it = chunkMap.erase(it);
			markChunkTopologyChanged();
			chunkList.erase(std::remove(chunkList.begin(), chunkList.end(), chunk), chunkList.end());
			continue;
		}

		const long_t lastAccess = chunk->lastAccessTick;

		if (isOutsideUnloadRadius(chunk->xPosition, chunk->zPosition)
			&& (emergency || JavaArithmetic::longSub(now, lastAccess) >= retentionPolicy.minUnusedTicksBeforeUnload))
		{
			bool hasPendingNeighbor = false;
#if PLATFORM_ASYNC_CHUNK_GENERATION
			if (asyncGenerationScheduler != nullptr)
			{
				for (int_t dx = -1; dx <= 1; ++dx)
				{
					for (int_t dz = -1; dz <= 1; ++dz)
					{
						if (asyncGenerationScheduler->isWorkingOn(chunk->xPosition + dx, chunk->zPosition + dz))
						{
							hasPendingNeighbor = true;
							break;
						}
					}
					if (hasPendingNeighbor)
						break;
				}
			}
#endif
#if PLATFORM_INCREMENTAL_CHUNK_GENERATION
			if (!hasPendingNeighbor)
			{
				for (int_t dx = -1; dx <= 1; ++dx)
				{
					for (int_t dz = -1; dz <= 1; ++dz)
					{
						if (isChunkGenerationPending(chunk->xPosition + dx, chunk->zPosition + dz))
						{
							hasPendingNeighbor = true;
							break;
						}
					}
					if (hasPendingNeighbor)
						break;
				}
			}
			if (!hasPendingNeighbor)
			{
				const ChunkProviderHell *hell = dynamic_cast<const ChunkProviderHell *>(chunkProvider);
				if (hell != nullptr && hell->hasPopulateTask())
				{
					const long_t pdx = static_cast<long_t>(chunk->xPosition) - static_cast<long_t>(hell->populateTaskX());
					const long_t pdz = static_cast<long_t>(chunk->zPosition) - static_cast<long_t>(hell->populateTaskZ());
					if (pdx >= -1 && pdx <= 1 && pdz >= -1 && pdz <= 1)
						hasPendingNeighbor = true;
				}
				const ChunkProviderEnd *end = dynamic_cast<const ChunkProviderEnd *>(chunkProvider);
				if (!hasPendingNeighbor && end != nullptr && end->hasPopulateTask())
				{
					const long_t pdx = static_cast<long_t>(chunk->xPosition) - static_cast<long_t>(end->populateTaskX());
					const long_t pdz = static_cast<long_t>(chunk->zPosition) - static_cast<long_t>(end->populateTaskZ());
					if (pdx >= -1 && pdx <= 1 && pdz >= -1 && pdz <= 1)
						hasPendingNeighbor = true;
				}
			}
#endif
			if (hasPendingNeighbor)
			{
#if MC_LOG_LEVEL > 0
				stat_popNeighbour++;
#endif
				++it;
				continue;
			}

#if PLATFORM_XBOX
			// One saving unload per tick unless memory is short. Console log
			// 10-12-2026: two saves a tick at 13-22 ms each made every
			// chunkUnload phase 25-45 ms while walking; clean chunks still go
			// freely, a dirty one waits a tick (it stays resident, nothing lost).
			if (!emergency && savingUnloadsThisTick >= 1 && !chunk->neverSave && chunk->needsSaving(false))
			{
				++it;
				continue;
			}
			if (!chunk->neverSave && chunk->needsSaving(false))
				++savingUnloadsThisTick;
#endif
#if PLATFORM_XBOX
			// Under critical memory AnvilChunkLoader::saveChunk skips the save, so
			// unloading a chunk that still needs saving would throw away the player's
			// edits and its entities: keep it resident until it can be written.
			if (chunk->needsSaving(true))
			{
				const long saveFreeKb = platformHeapFreeKb();
				if (saveFreeKb >= 0 && saveFreeKb < 1536)
				{
					++it;
					continue;
				}
			}
#endif
			unloadChunk(it->first, chunk);
			it = chunkMap.erase(it);
			markChunkTopologyChanged();
			chunkList.erase(std::remove(chunkList.begin(), chunkList.end(), chunk), chunkList.end());
			unloaded++;
			if (chunksOutsideRadius > 0)
				chunksOutsideRadius--;
			if (emergency && chunksOutsideRadius == 0)
				break;
		}
		else
		{
			++it;
		}
	}

#if PLATFORM_PROFILE_STREAMING
	platformProfileChunkEvict(System::nanoTime() - chunkEvictStartNs);
#endif
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t splitLoaderNs = System::nanoTime();
#endif
	if (chunkLoader != nullptr)
		chunkLoader->chunkTick();
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t splitChildNs = System::nanoTime();
#endif

	const bool childUnloaded = chunkProvider != nullptr && chunkProvider->unload100OldestChunks();
#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	const long_t splitEndNs = System::nanoTime();
	if (splitEndNs - splitStartNs > 25000000LL)
		MC_LOG_WARN("chunk", "slow chunkUnload %.1fms: genPop=%.1f evict=%.1f(n=%d saves=%d %.1fms free=%.1fms map=%d) loaderTick=%.1f child=%.1f freeKB=%ld\n",
			(splitEndNs - splitStartNs) / 1e6, (splitEvictNs - splitStartNs) / 1e6, (splitLoaderNs - splitEvictNs) / 1e6,
			(int)unloaded, (int)s_unloadSaves, s_unloadSaveNs / 1e6, s_unloadFreeNs / 1e6, (int)chunkMap.size(),
			(splitChildNs - splitLoaderNs) / 1e6, (splitEndNs - splitChildNs) / 1e6, platformHeapFreeKb());
#endif
	return unloaded > 0 || childUnloaded;
}

bool ChunkProvider::canSave()
{
	return true;
}

jstring ChunkProvider::makeString()
{
	jstring result = "ServerChunkCache: " + String::fromInt((int_t)chunkMap.size())
		+ " Radius: " + String::fromInt(chunkLoadRadius)
		+ " UnloadRadius: " + String::fromInt(chunkUnloadRadius)
		+ " Drop: " + String::fromInt((int_t)droppedChunksSet.size());
#if PLATFORM_ASYNC_CHUNK_GENERATION
	if (asyncGenerationScheduler != nullptr)
	{
		int_t pending = 0, completed = 0;
		asyncGenerationScheduler->queueSizes(pending, completed);
		result += " GenQ: " + String::fromInt(pending)
		       + " GenDone: " + String::fromInt(completed);
	}
#endif
	return result;
}

std::vector<SpawnListEntry> *ChunkProvider::getPossibleCreatures(const EnumCreatureType &type, int_t x, int_t y, int_t z)
{
	return chunkProvider != nullptr ? chunkProvider->getPossibleCreatures(type, x, y, z) : nullptr;
}

ChunkPosition *ChunkProvider::findClosestStructure(World *world, const jstring &name, int_t x, int_t y, int_t z)
{
	return chunkProvider != nullptr ? chunkProvider->findClosestStructure(world, name, x, y, z) : nullptr;
}

void ChunkProvider::removeEntityFromLoadedChunks(Entity *entity)
{
	for (const auto &entry : chunkMap)
	{
		Chunk *chunk = entry.second;
		if (chunk != nullptr && chunk != blankChunk)
			chunk->removeEntityFromAllSections(entity);
	}
}









bool ChunkProvider::hasPendingAsyncWork() const
{
#if PLATFORM_ASYNC_CHUNK_GENERATION
	if (asyncGenerationScheduler == nullptr)
		return false;
	int_t pending = 0, completed = 0;
	asyncGenerationScheduler->queueSizes(pending, completed);
	return pending > 0;
#else
	return false;
#endif
}

void ChunkProvider::recreateStructures(int_t x, int_t z)
{
	if (chunkProvider != nullptr)
		chunkProvider->recreateStructures(x, z);
}
