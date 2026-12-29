#include "xbox/render/XboxFarTerrain.h"

#if PLATFORM_XBOX

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>

#include "java/Arithmetic.h"
#include "net/minecraft/src/AxisAlignedBB.h"
#include "net/minecraft/src/Block.h"
#include "net/minecraft/src/BlockGrass.h"
#include "net/minecraft/src/Chunk.h"
#include "net/minecraft/src/ChunkProvider.h"
#include "net/minecraft/src/Config.h"
#include "net/minecraft/src/CustomColorizer.h"
#include "net/minecraft/src/EntityLivingBase.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/ICamera.h"
#include "net/minecraft/src/Material.h"
#include "net/minecraft/src/MathHelper.h"
#include "net/minecraft/src/Tessellator.h"
#include "net/minecraft/src/World.h"
#include "net/minecraft/src/WorldProvider.h"
#include "platform/Diagnostics.h"
#include "platform/Log.h"
#include "platform/PlatformCompat.h"
#include "platform/RenderAPI.h"
#include "xbox/tuning/XboxMeshMemoryPolicy.h"

namespace
{
	constexpr int_t kMaxRadius = PLATFORM_CHUNK_CACHE_RADIUS;
	constexpr int_t kMaxSide = kMaxRadius * 2 + 1;
	// Blocks to a side of a cell. The last ring is nearly all inside the fog.
	constexpr int_t kFineCell = 2;
	constexpr int_t kCoarseCell = 4;
	constexpr int_t kMaxCells = 16 / kFineCell;
	// A skirt hides the step to the neighbour column, whose height is not known here.
	constexpr int_t kSkirtDepth = 16;
	// The compact vertex layout reaches 32 blocks from its origin.
	constexpr float kCompactReach = 31.9f;
	constexpr long kTightEnterFreeKb = 7168;
	constexpr long kTightExitFreeKb = 9216;
	// Below this the far ring asks for no new columns: generation stops at 3072.
	constexpr long kRequestMinFreeKb = 4096;
	// A column still without trees waits this long for the neighbours that let it grow them.
	constexpr std::uint64_t kDecorateWaitUs = 10000000u;

	struct Column
	{
		int_t x = 0, z = 0;
		bool built = false;
		int_t cell = 0;
		bool empty = true;
		bool decorated = false;
		bool inFrustum = false;
		bool hidden = false;
		std::uint32_t shape = 0;
		std::uint64_t builtUs = 0;
		int_t minY = 0, maxY = 0;
		float baseY = 0.0f;
	};

	struct Surface
	{
		float top = -1.0f; // below 0: nothing to draw
		int_t topTexture = 0, sideTexture = 0;
		bool tintSide = false;
		float red = 1.0f, green = 1.0f, blue = 1.0f;
	};

	// Leaves hang over the ground as a box of their own. As one height with it,
	// every tree was a green tower down to the floor (first capture, buzon 262).
	struct Cell
	{
		Surface ground, leaves;
		float leavesBottom = 0.0f;
		int_t trunkX = -1, trunkZ = -1; // local block, -1: no trunk here
		int_t trunkTexture = 0;
	};

	Column s_columns[kMaxSide * kMaxSide];
	World *s_world = nullptr;
	int_t s_radius = 0;
	int_t s_detail = 0;
	int_t s_centerX = 0, s_centerZ = 0;
	int s_listBase = 0;
	bool s_tight = false;
	int_t s_checkIndex = 0;

	// Reading the chunk and making the mesh go in different frames: together they
	// were a 9 ms hitch in xemu.
	struct Sampled
	{
		bool ready = false;
		Column column;
		Cell cells[kMaxCells][kMaxCells];
	};
	Sampled s_sampled;

	// Biome tint of a block, one per quarter of the chunk being read.
	struct Tint
	{
		int_t block = -1, metadata = 0, quarter = 0, color = 0;
	};
	Tint s_tints[8];
	int_t s_tintCount = 0;

#if MC_LOG_LEVEL > 0
	std::uint64_t s_logUs = 0, s_buildUs = 0, s_buildMaxUs = 0, s_sampleUs = 0;
	long s_builds = 0, s_requests = 0, s_quads = 0, s_draws = 0, s_frames = 0;
#endif

	int_t mod(int_t value, int_t m)
	{
		const int_t r = value % m;
		return r < 0 ? r + m : r;
	}

	int_t slotOf(int_t x, int_t z)
	{
		const int_t side = s_radius * 2 + 1;
		return mod(z, side) * side + mod(x, side);
	}

	int_t ringOf(int_t x, int_t z)
	{
		return std::max(std::abs(x - s_centerX), std::abs(z - s_centerZ));
	}

	Column *find(int_t x, int_t z)
	{
		if (s_radius <= 0)
			return nullptr;
		Column &c = s_columns[slotOf(x, z)];
		return c.built && c.x == x && c.z == z ? &c : nullptr;
	}

	int_t cellFor(int_t x, int_t z)
	{
		return ringOf(x, z) >= 4 ? kCoarseCell : kFineCell;
	}

	void drop(int_t slot)
	{
		if (s_columns[slot].built && !s_columns[slot].empty)
			renderDeleteDisplayLists(s_listBase + slot, 1);
		s_columns[slot] = Column();
	}

	// Heights only. The block revisions also count changes under the surface and
	// made a still view rebuild a column every few frames.
	std::uint32_t shapeOf(Chunk *chunk)
	{
		std::uint32_t hash = 2166136261u;
		for (int_t z = 0; z < 16; ++z)
			for (int_t x = 0; x < 16; ++x)
				hash = (hash ^ static_cast<std::uint32_t>(chunk->getHeightValue(x, z))) * 16777619u;
		return hash;
	}

	Chunk *residentChunk(World *world, int_t x, int_t z)
	{
		if (!world->chunkExists(x, z))
			return nullptr;
		Chunk *chunk = world->getChunkFromChunkCoords(x, z);
		return chunk != nullptr && !chunk->isEmptyChunk() ? chunk : nullptr;
	}

	Block *blockAt(Chunk *chunk, int_t x, int_t y, int_t z)
	{
		const int_t id = chunk->getBlockID(x, y, z);
		return id > 0 && id < Block::BLOCK_REGISTRY_SIZE ? Block::blocksList[id] : nullptr;
	}

	bool isLeaves(const Block *block) { return block != nullptr && block->blockMaterial == Material::leaves; }
	bool isLog(const Block *block)
	{
		return block != nullptr && (block == Block::wood || block == Block::wood2);
	}

	int_t tintOf(World *world, Chunk *chunk, Block *block, int_t metadata, int_t x, int_t y, int_t z)
	{
		const int_t quarter = (z >> 3) * 2 + (x >> 3);
		for (int_t i = 0; i < s_tintCount; ++i)
			if (s_tints[i].block == block->blockID && s_tints[i].metadata == metadata && s_tints[i].quarter == quarter)
				return s_tints[i].color;
		// Biome colours average the 3x3 blocks around. Staying off the chunk edge
		// keeps that inside this chunk: a missing neighbour would run the biome
		// generator in the middle of a frame.
		Tint tint;
		tint.block = block->blockID;
		tint.metadata = metadata;
		tint.quarter = quarter;
		tint.color = CustomColorizer::getColorMultiplier(block, world,
			chunk->xPosition * 16 + std::min<int_t>(std::max<int_t>(x, 1), 14), y,
			chunk->zPosition * 16 + std::min<int_t>(std::max<int_t>(z, 1), 14));
		if (s_tintCount < static_cast<int_t>(sizeof(s_tints) / sizeof(s_tints[0])))
			s_tints[s_tintCount++] = tint;
		return tint.color;
	}

	// Surface whose highest block is at (x, y, z), local to the chunk.
	Surface sampleSurface(World *world, Chunk *chunk, Block *block, int_t x, int_t y, int_t z)
	{
		Surface out;
		out.top = static_cast<float>(y + 1);
		int_t metadata = chunk->getBlockMetadata(x, y, z);
		if (chunk->getBlockID(x, y + 1, z) == Block::snow->blockID)
		{
			block = Block::blockSnow;
			metadata = 0;
		}
		else if (block->blockMaterial == Material::water)
			out.top -= 1.0f / 9.0f;
		out.topTexture = block->getBlockTextureFromSideAndMetadata(1, metadata);
		if (block->blockID == Block::grass->blockID)
			// Its side has a green fringe that a stretched wall would smear.
			out.sideTexture = Block::dirt->getBlockTextureFromSideAndMetadata(2, 0);
		else
		{
			out.sideTexture = block->getBlockTextureFromSideAndMetadata(2, metadata);
			out.tintSide = true;
		}

		if (block != Block::blockSnow)
		{
			const int_t color = tintOf(world, chunk, block, metadata, x, y, z);
			out.red = static_cast<float>(color >> 16 & 255) / 255.0f;
			out.green = static_cast<float>(color >> 8 & 255) / 255.0f;
			out.blue = static_cast<float>(color & 255) / 255.0f;
		}
		return out;
	}

	Cell sampleCell(World *world, Chunk *chunk, int_t cellX, int_t cellZ, int_t size)
	{
		// The highest of its columns: a top that is too high only shows a
		// step, one that is too low opens a gap next to a full-detail section.
		int_t height = 0, x = 0, z = 0;
		for (int_t dz = 0; dz < size; ++dz)
			for (int_t dx = 0; dx < size; ++dx)
			{
				const int_t h = chunk->getHeightValue(cellX * size + dx, cellZ * size + dz);
				if (h > height)
				{
					height = h;
					x = cellX * size + dx;
					z = cellZ * size + dz;
				}
			}
		Cell cell;
		int_t y = height - 1;
		Block *block = height > 0 ? blockAt(chunk, x, y, z) : nullptr;
		if (block == nullptr)
			return cell;
		if (isLeaves(block))
		{
			cell.leaves = sampleSurface(world, chunk, block, x, y, z);
			int_t bottom = y;
			// Down to the ground, past branches, trunk and plants.
			for (; y > 0; --y)
			{
				block = blockAt(chunk, x, y, z);
				if (isLeaves(block))
					bottom = y;
				else if (block != nullptr && !isLog(block) &&
				         (Block::opaqueCubeLookup[block->blockID] || block->blockMaterial == Material::water))
					break;
			}
			if (block == nullptr)
				return cell;
			cell.leavesBottom = static_cast<float>(bottom);
			for (int_t i = 0; i < size * size && bottom > y + 1; ++i)
			{
				const int_t tx = cellX * size + i % size, tz = cellZ * size + i / size;
				Block *log = blockAt(chunk, tx, bottom - 1, tz);
				if (isLog(log))
				{
					cell.trunkX = tx;
					cell.trunkZ = tz;
					cell.trunkTexture = log->getBlockTextureFromSideAndMetadata(2, chunk->getBlockMetadata(tx, bottom - 1, tz) & 3);
					break;
				}
			}
		}
		cell.ground = sampleSurface(world, chunk, block, x, y, z);
		return cell;
	}

	struct Emitter
	{
		Tessellator &t;
		int_t quads = 0;
		float u0 = 0, u1 = 0, v0 = 0, v1 = 0;

		void tile(int_t texture)
		{
			u0 = static_cast<float>((texture & 15) << 4) / 256.0f;
			v0 = static_cast<float>(texture & 0xf0) / 256.0f;
			u1 = u0 + 15.99f / 256.0f;
			v1 = v0 + 15.99f / 256.0f;
		}
		// shade: 1 for a top, 0.5 for the underside, as RenderBlocks.
		void useTop(const Surface &s, float shade = 1.0f)
		{
			tile(s.topTexture);
			t.setColorOpaque_F(s.red * shade, s.green * shade, s.blue * shade);
		}
		// The shade of each block face, as RenderBlocks.
		void useSide(const Surface &s, int_t side)
		{
			const float shade = side < 4 ? 0.8f : 0.6f;
			tile(s.sideTexture);
			t.setColorOpaque_F((s.tintSide ? s.red : 1.0f) * shade, (s.tintSide ? s.green : 1.0f) * shade,
			                   (s.tintSide ? s.blue : 1.0f) * shade);
		}
		void top(float x0, float z0, float x1, float z1, float y)
		{
			t.addVertexWithUV(x1, y, z1, u1, v1);
			t.addVertexWithUV(x1, y, z0, u1, v0);
			t.addVertexWithUV(x0, y, z0, u0, v0);
			t.addVertexWithUV(x0, y, z1, u0, v1);
			++quads;
		}
		void bottom(float x0, float z0, float x1, float z1, float y)
		{
			t.addVertexWithUV(x0, y, z1, u0, v1);
			t.addVertexWithUV(x0, y, z0, u0, v0);
			t.addVertexWithUV(x1, y, z0, u1, v0);
			t.addVertexWithUV(x1, y, z1, u1, v1);
			++quads;
		}
		// side: 2 = -z, 3 = +z, 4 = -x, 5 = +x, the block face numbers.
		void wall(int_t side, float x0, float z0, float x1, float z1, float y0, float y1)
		{
			switch (side)
			{
			case 2:
				t.addVertexWithUV(x0, y1, z0, u1, v0);
				t.addVertexWithUV(x1, y1, z0, u0, v0);
				t.addVertexWithUV(x1, y0, z0, u0, v1);
				t.addVertexWithUV(x0, y0, z0, u1, v1);
				break;
			case 3:
				t.addVertexWithUV(x0, y1, z1, u0, v0);
				t.addVertexWithUV(x0, y0, z1, u0, v1);
				t.addVertexWithUV(x1, y0, z1, u1, v1);
				t.addVertexWithUV(x1, y1, z1, u1, v0);
				break;
			case 4:
				t.addVertexWithUV(x0, y1, z1, u1, v0);
				t.addVertexWithUV(x0, y1, z0, u0, v0);
				t.addVertexWithUV(x0, y0, z0, u0, v1);
				t.addVertexWithUV(x0, y0, z1, u1, v1);
				break;
			default:
				t.addVertexWithUV(x1, y0, z1, u0, v1);
				t.addVertexWithUV(x1, y0, z0, u1, v1);
				t.addVertexWithUV(x1, y1, z0, u1, v0);
				t.addVertexWithUV(x1, y1, z1, u0, v0);
				break;
			}
			++quads;
		}
	};

	bool sameLook(const Surface &a, const Surface &b)
	{
		return a.topTexture == b.topTexture && a.sideTexture == b.sideTexture && a.red == b.red &&
		       a.green == b.green && a.blue == b.blue;
	}

	void sample(World *world, Chunk *chunk, int_t size)
	{
		const std::uint64_t startUs = PlatformCompat::getMonotonicMicros();
		s_sampled.ready = true;
		s_tintCount = 0;
		Column column;
		column.x = chunk->xPosition;
		column.z = chunk->zPosition;
		column.cell = size;
		column.decorated = chunk->isTerrainPopulated;
		column.shape = shapeOf(chunk);
		column.builtUs = startUs;
		column.built = true;
		s_sampled.column = column;
		for (int_t z = 0; z < 16 / size; ++z)
			for (int_t x = 0; x < 16 / size; ++x)
				s_sampled.cells[z][x] = sampleCell(world, chunk, x, z, size);
#if MC_LOG_LEVEL > 0
		const std::uint64_t us = PlatformCompat::getMonotonicMicros() - startUs;
		s_sampleUs += us;
		s_buildMaxUs = std::max(s_buildMaxUs, us);
#endif
	}

	// A wall: the open part of a cell's side, bottom to top. Nothing when equal.
	struct Span
	{
		float from = 0.0f, to = 0.0f;
	};

	void build()
	{
		const std::uint64_t startUs = PlatformCompat::getMonotonicMicros();
		s_sampled.ready = false;
		const int_t slot = slotOf(s_sampled.column.x, s_sampled.column.z);
		if (ringOf(s_sampled.column.x, s_sampled.column.z) > s_radius)
			return;
		drop(slot);
		Column &column = s_columns[slot] = s_sampled.column;
		const auto &cells = s_sampled.cells;
		const int_t n = 16 / column.cell;
		const float size = static_cast<float>(column.cell);

		float low = 1.0e6f, high = -1.0f;
		for (int_t z = 0; z < n; ++z)
			for (int_t x = 0; x < n; ++x)
				if (cells[z][x].ground.top >= 0.0f)
				{
					low = std::min(low, cells[z][x].ground.top);
					high = std::max(high, std::max(cells[z][x].ground.top, cells[z][x].leaves.top));
				}
		if (high < 0.0f)
			return;

		column.minY = static_cast<int_t>(low);
		column.maxY = static_cast<int_t>(high);
		column.baseY = std::floor((low + high) * 0.5f);
		const float base = column.baseY;
		float bottom = std::max(0.0f, low - static_cast<float>(kSkirtDepth));
		// Keep the 16-byte vertices when the surface itself fits them.
		if (low - base > -kCompactReach)
			bottom = std::max(bottom, base - kCompactReach);

		const auto spanOf = [&](int_t x, int_t z, int_t side, bool leaves) {
			const Cell &cell = cells[z][x];
			const int_t nx = x + (side == 5) - (side == 4), nz = z + (side == 3) - (side == 2);
			const bool edge = nx < 0 || nz < 0 || nx >= n || nz >= n;
			const Cell *next = edge ? nullptr : &cells[nz][nx];
			Span span;
			if (!leaves)
			{
				span.from = edge ? bottom : std::max(next->ground.top, bottom);
				span.to = cell.ground.top;
				return span;
			}
			// The part of the box that the neighbour's own leaves leave open. Two
			// boxes rarely differ at both ends; the low end is let go then.
			span.from = cell.leavesBottom;
			span.to = cell.leaves.top;
			if (next != nullptr && next->leaves.top >= 0.0f && next->leavesBottom < span.to && next->leaves.top > span.from)
			{
				if (next->leaves.top < span.to)
					span.from = next->leaves.top;
				else
					span.to = next->leavesBottom;
			}
			return span;
		};

		Tessellator &tessellator = Tessellator::instance;
		tessellator.startDrawingQuads();
		tessellator.setTranslationD(0.0, 0.0, 0.0);
		tessellator.setBrightness(15 << 20);
		Emitter out{tessellator};
		// Ground, then leaves. Two equal faces in a row share one quad.
		for (int_t layer = 0; layer < 2; ++layer)
		{
			const bool leaves = layer == 1;
			const auto surfaceOf = [&](int_t x, int_t z) -> const Surface & {
				return leaves ? cells[z][x].leaves : cells[z][x].ground;
			};
			for (int_t z = 0; z < n; ++z)
				for (int_t x = 0; x < n; ++x)
				{
					const Surface &surface = surfaceOf(x, z);
					if (surface.top < 0.0f)
						continue;
					const int_t first = x;
					if (x + 1 < n && surfaceOf(x + 1, z).top == surface.top && sameLook(surface, surfaceOf(x + 1, z)))
						++x;
					out.useTop(surface);
					out.top(first * size, z * size, (x + 1) * size, (z + 1) * size, surface.top - base);
				}
			// Seen from below on a hillside, a box without it let the sky through.
			if (leaves)
				for (int_t z = 0; z < n; ++z)
					for (int_t x = 0; x < n; ++x)
					{
						const Cell &cell = cells[z][x];
						if (cell.leaves.top < 0.0f)
							continue;
						const int_t first = x;
						if (x + 1 < n && cells[z][x + 1].leaves.top >= 0.0f && cells[z][x + 1].leavesBottom == cell.leavesBottom &&
						    sameLook(cell.leaves, cells[z][x + 1].leaves))
							++x;
						out.useTop(cell.leaves, 0.5f);
						out.bottom(first * size, z * size, (x + 1) * size, (z + 1) * size, cell.leavesBottom - base);
					}
			for (int_t side = 2; side < 6; ++side)
				for (int_t row = 0; row < n; ++row)
					for (int_t i = 0; i < n; ++i)
					{
						const bool alongX = side < 4;
						const int_t x = alongX ? i : row, z = alongX ? row : i;
						const Surface &surface = surfaceOf(x, z);
						if (surface.top < 0.0f)
							continue;
						const Span span = spanOf(x, z, side, leaves);
						if (span.from >= span.to)
							continue;
						int_t x1 = x, z1 = z;
						if (i + 1 < n)
						{
							const int_t ax = alongX ? x + 1 : x, az = alongX ? z : z + 1;
							const Surface &after = surfaceOf(ax, az);
							if (after.top >= 0.0f && sameLook(surface, after))
							{
								const Span other = spanOf(ax, az, side, leaves);
								if (other.from == span.from && other.to == span.to)
								{
									x1 = ax;
									z1 = az;
									++i;
								}
							}
						}
						out.useSide(surface, side);
						out.wall(side, x * size, z * size, (x1 + 1) * size, (z1 + 1) * size, span.from - base, span.to - base);
					}
		}
		for (int_t z = 0; z < n; ++z)
			for (int_t x = 0; x < n; ++x)
			{
				const Cell &cell = cells[z][x];
				if (cell.trunkX < 0 || cell.ground.top < 0.0f)
					continue;
				Surface trunk;
				trunk.sideTexture = cell.trunkTexture;
				const float tx = static_cast<float>(cell.trunkX), tz = static_cast<float>(cell.trunkZ);
				for (int_t side = 2; side < 6; ++side)
				{
					out.useSide(trunk, side);
					out.wall(side, tx, tz, tx + 1.0f, tz + 1.0f, cell.ground.top - base, cell.leavesBottom - base);
				}
			}

		RenderCapturedMesh mesh;
		if (tessellator.capture(mesh) && !mesh.empty())
		{
			renderBeginDisplayList(s_listBase + slot);
			renderDrawCaptured(mesh);
			renderEndDisplayList();
			column.empty = false;
		}
#if MC_LOG_LEVEL > 0
		const std::uint64_t us = PlatformCompat::getMonotonicMicros() - startUs;
		++s_builds;
		s_quads += out.quads;
		s_buildUs += us;
		s_buildMaxUs = std::max(s_buildMaxUs, us);
#endif
	}

	int_t wantedRadius(World *world, int_t gridRadius, bool splitScreen)
	{
		if (splitScreen || world == nullptr || world->worldProvider == nullptr ||
		    world->worldProvider->worldType != 0)
			return 0;
		const int_t wanted = std::min<int_t>(Config::getFarTerrainChunks(), kMaxRadius);
		return wanted > gridRadius ? wanted : 0;
	}
}

int_t XboxFarTerrain::radius() { return s_radius; }
int_t XboxFarTerrain::detailRadius() { return s_detail; }
bool XboxFarTerrain::tightMemory() { return s_tight; }

float XboxFarTerrain::viewDistance(float base)
{
	return s_radius > 0 ? std::max(base, static_cast<float>(s_radius * 16)) : base;
}

void XboxFarTerrain::reset()
{
	for (int_t slot = 0; slot < kMaxSide * kMaxSide; ++slot)
		drop(slot);
	s_radius = 0;
	s_world = nullptr;
	s_sampled.ready = false;
}

void XboxFarTerrain::update(World *world, EntityLivingBase *viewer, int_t gridRadius, bool splitScreen)
{
	const int_t wanted = viewer != nullptr ? wantedRadius(world, gridRadius, splitScreen) : 0;
	if (world != s_world || wanted != s_radius)
	{
		reset();
		s_world = world;
		s_radius = wanted;
	}
	s_detail = gridRadius;
	if (s_radius <= 0)
		return;
	if (s_listBase == 0)
		s_listBase = renderGenerateDisplayLists(kMaxSide * kMaxSide);

	s_centerX = JavaArithmetic::intShr(MathHelper::floor_double(viewer->posX), 4);
	s_centerZ = JavaArithmetic::intShr(MathHelper::floor_double(viewer->posZ), 4);
	const long freeKb = platformHeapFreeKb();
	if (freeKb >= 0)
		s_tight = freeKb < (s_tight ? kTightExitFreeKb : kTightEnterFreeKb);

	const int_t side = s_radius * 2 + 1;
	for (int_t slot = 0; slot < side * side; ++slot)
	{
		const Column &c = s_columns[slot];
		if (c.built && ringOf(c.x, c.z) > s_radius)
			drop(slot);
	}

	// Nearest ring first. One step of a build and one chunk request a frame at most.
	bool busy = s_sampled.ready, requested = false;
	if (busy)
		build();
	for (int_t ring = 2; ring <= s_radius && !busy && !requested; ++ring)
		for (int_t dz = -ring; dz <= ring && !busy; ++dz)
			for (int_t dx = -ring; dx <= ring && !busy; ++dx)
			{
				if (std::max(std::abs(dx), std::abs(dz)) != ring)
					continue;
				const int_t x = s_centerX + dx, z = s_centerZ + dz;
				const Column *c = find(x, z);
				if (c != nullptr && c->cell == cellFor(x, z))
					continue;
				if (Chunk *chunk = residentChunk(world, x, z))
				{
					sample(world, chunk, cellFor(x, z));
					busy = true;
				}
				// The grid asks for its own columns and one ring around. A mesh of
				// the wrong size is no reason to load anything.
				else if (c == nullptr && !requested && ring > gridRadius + 1 && (freeKb < 0 || freeKb >= kRequestMinFreeKb))
				{
					if (ChunkProvider *provider = dynamic_cast<ChunkProvider *>(world->getIChunkProvider()))
					{
						provider->provideChunkForMesh(x, z);
						requested = true;
#if MC_LOG_LEVEL > 0
						++s_requests;
#endif
					}
				}
			}

	// One column a frame is compared with its chunk, if that is still loaded:
	// trees grown or blocks changed since. Those next to the player are drawn by
	// the grid, so a stale mesh there is never seen.
	if (!busy)
	{
		s_checkIndex = (s_checkIndex + 1) % (side * side);
		const Column &c = s_columns[s_checkIndex];
		if (c.built && ringOf(c.x, c.z) >= 2)
			if (Chunk *chunk = residentChunk(world, c.x, c.z))
				if (chunk->isTerrainPopulated != c.decorated || shapeOf(chunk) != c.shape)
					sample(world, chunk, cellFor(c.x, c.z));
	}

#if MC_LOG_LEVEL > 0
	++s_frames;
	const std::uint64_t nowUs = PlatformCompat::getMonotonicMicros();
	if (nowUs - s_logUs >= 5000000u)
	{
		int_t ready = 0, bare = 0;
		for (int_t slot = 0; slot < side * side; ++slot)
		{
			ready += s_columns[slot].built ? 1 : 0;
			bare += s_columns[slot].built && !s_columns[slot].decorated ? 1 : 0;
		}
		MC_LOG_INFO("xbox.far", "radius=%d detail=%d columns=%d bare=%d draws=%.1f | builds=%ld avg=%.2fms (reading %.2fms) max=%.2fms quads=%.0f requests=%ld | tight=%d free=%ldKB meshes=%ldKB\n",
			(int)s_radius, (int)s_detail, (int)ready, (int)bare, (double)s_draws / (double)s_frames, s_builds,
			s_builds > 0 ? (double)s_buildUs / 1000.0 / (double)s_builds : 0.0,
			s_builds > 0 ? (double)s_sampleUs / 1000.0 / (double)s_builds : 0.0, (double)s_buildMaxUs / 1000.0,
			s_builds > 0 ? (double)s_quads / (double)s_builds : 0.0, s_requests, s_tight ? 1 : 0, freeKb,
			static_cast<long>(xboxRecordedMeshBytes() / 1024u));
		s_logUs = nowUs;
		s_buildUs = s_buildMaxUs = s_sampleUs = 0;
		s_builds = s_requests = s_quads = s_draws = s_frames = 0;
	}
#endif
}

void XboxFarTerrain::clip(ICamera *camera)
{
	const int_t side = s_radius * 2 + 1;
	for (int_t slot = 0; s_radius > 0 && slot < side * side; ++slot)
	{
		Column &c = s_columns[slot];
		if (c.built && !c.empty)
			c.inFrustum = camera->isBoundingBoxInFrustum(AxisAlignedBB::getBoundingBoxFromPool(
				c.x * 16, std::max<int_t>(0, c.minY - kSkirtDepth), c.z * 16, c.x * 16 + 16, c.maxY + 1, c.z * 16 + 16));
	}
}

bool XboxFarTerrain::surfaceRange(int_t chunkX, int_t chunkZ, int_t &minY, int_t &maxY)
{
	const Column *c = find(chunkX, chunkZ);
	if (c == nullptr || c->empty)
		return false;
	minY = c->minY;
	maxY = c->maxY;
	return true;
}

void XboxFarTerrain::hide(int_t chunkX, int_t chunkZ)
{
	if (Column *c = find(chunkX, chunkZ))
		c->hidden = true;
}

void XboxFarTerrain::draw(double cameraX, double cameraY, double cameraZ)
{
	const int_t side = s_radius * 2 + 1;
	for (int_t slot = 0; s_radius > 0 && slot < side * side; ++slot)
	{
		Column &c = s_columns[slot];
		// One frame only: the grid says again next time which ones it covers.
		const bool hidden = c.hidden;
		c.hidden = false;
		if (!c.built || c.empty || hidden || !c.inFrustum)
			continue;
		renderPushMatrix();
		renderTranslate(static_cast<float>(c.x * 16 - cameraX), static_cast<float>(c.baseY - cameraY),
		                static_cast<float>(c.z * 16 - cameraZ));
		renderCallDisplayList(s_listBase + slot);
		renderPopMatrix();
#if MC_LOG_LEVEL > 0
		++s_draws;
#endif
	}
}

bool XboxFarTerrain::needsChunk(int_t chunkX, int_t chunkZ)
{
	if (s_radius <= 0 || ringOf(chunkX, chunkZ) > s_radius)
		return false;
	const Column *c = find(chunkX, chunkZ);
	return c == nullptr || c->cell != cellFor(chunkX, chunkZ) ||
	       (!c->decorated && PlatformCompat::getMonotonicMicros() - c->builtUs < kDecorateWaitUs);
}

#endif
