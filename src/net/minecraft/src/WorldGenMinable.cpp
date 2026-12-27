#include "WorldGenMinable.h"

#include <algorithm>
#include <cstdint>

#include "Block.h"
#include "Chunk.h"
#include "MathHelper.h"
#include "World.h"
#include "java/Arithmetic.h"
#include "platform/PlatformTuning.h"

WorldGenMinable::WorldGenMinable(int_t i, int_t j)
{
	minableBlockId = i;
	numberOfBlocks = j;
	targetBlockId = Block::stone != nullptr ? Block::stone->blockID : 1;
}

WorldGenMinable::WorldGenMinable(int_t i, int_t j, int_t target)
{
	minableBlockId = i;
	numberOfBlocks = j;
	targetBlockId = target;
	numberOfBlocks = j;
}

// Vein placement is the dominant cost of chunk decoration on console, and it is
// dominated in turn by the arithmetic type rather than by the block writes: the
// EE has no hardware double FPU, so every `double` below is software-emulated.
// One populate() runs ~92 veins (10 clay + 20 dirt + 10 gravel + 20 coal +
// 20 iron + 2 gold + 8 redstone + 1 diamond + 1 lapis), each sweeping a ~5^3
// box for 33 steps with several doubles per cell — a few million emulated ops,
// which is the 400-500 ms "chunkUnload" (= drainPendingPopulate -> populate)
// spike in the [PS2][FRAME] log.
//
// Every one of those values feeds either a comparison against 1.0 (the ellipsoid
// test) or a floor(), so float carries ample precision. This is the same trade
// PS2_FLOAT_BIOME_NOISE already makes for the biome field. The RNG call sequence
// is preserved exactly — same calls, same order, same consumed state — so vein
// *placement* still follows the seed; only the vein's rounded shape can differ
// by a block against the double path. Set PLATFORM_FLOAT_ORE_VEINS to 0 to fall
// back to the exact double arithmetic.
#if PLATFORM_FLOAT_ORE_VEINS
typedef float  gen_real_t;
#define GEN_FLOOR(v) MathHelper::floor_float(v)
#else
typedef double gen_real_t;
#define GEN_FLOOR(v) MathHelper::floor_double(v)
#endif

// Literals must carry the working type. Writing a bare `1.0` next to a float
// promotes the whole comparison back to double, which is exactly the emulated
// arithmetic this is trying to avoid.
#define GEN_R(lit) ((gen_real_t)(lit))

bool WorldGenMinable::generate(World *world, Random &random, int_t i, int_t j, int_t k)
{
	float f = random.nextFloat() * 3.1415927f;
	gen_real_t d = (float)JavaArithmetic::intAdd(i, 8) + (MathHelper::sin(f) * (float)numberOfBlocks) / 8.0f;
	gen_real_t d1 = (float)JavaArithmetic::intAdd(i, 8) - (MathHelper::sin(f) * (float)numberOfBlocks) / 8.0f;
	gen_real_t d2 = (float)JavaArithmetic::intAdd(k, 8) + (MathHelper::cos(f) * (float)numberOfBlocks) / 8.0f;
	gen_real_t d3 = (float)JavaArithmetic::intAdd(k, 8) - (MathHelper::cos(f) * (float)numberOfBlocks) / 8.0f;
	gen_real_t d4 = JavaArithmetic::intSub(JavaArithmetic::intAdd(j, random.nextInt(3)), 2);
	gen_real_t d5 = JavaArithmetic::intSub(JavaArithmetic::intAdd(j, random.nextInt(3)), 2);
	// Block::stone is a fixed pointer; the original re-read blockID through it on
	// every voxel test.
	const int_t stoneId = targetBlockId;
#if PLATFORM_FLOAT_ORE_VEINS
	const gen_real_t inverseBlockCount = GEN_R(1.0) / static_cast<gen_real_t>(numberOfBlocks);
#endif
	if (stepWidth.empty())
	{
		stepWidth.resize(static_cast<std::size_t>(numberOfBlocks) + 1);
		for (int_t l = 0; l <= numberOfBlocks; l++)
			stepWidth[l] = (gen_real_t)(MathHelper::sin(((float)l * 3.1415927f) / (float)numberOfBlocks) + 1.0f);
	}

	// Inside a populate the four chunks are at hand. Only cells holding the target block change, so
	// nothing above their highest section can: dirt and gravel veins start at any y up to 255 and
	// most of them end there.
	const World::PopulationSquare *square =
		targetBlockId > 0 && targetBlockId < Block::BLOCK_REGISTRY_SIZE && targetBlockId != minableBlockId &&
		minableBlockId >= 0 && minableBlockId < Block::BLOCK_REGISTRY_SIZE ? world->boundPopulationSquare() : nullptr;
	int_t top = 255;
	if (square != nullptr)
	{
		top = 0;
		for (int_t c = 0; c < 4; ++c)
			top = std::max(top, square->chunks[c]->getTopFilledSegment() + 15);
#if !PLATFORM_FLOAT_ORE_VEINS
		// The lowest cell of the vein is above d4/d5 - radius, and the radius is at most
		// ((1 + 1) * numberOfBlocks / 16 + 1) / 2. Leave the generator after the nextDouble() of
		// every step.
		if (std::min(d4, d5) - (numberOfBlocks / 16.0 + 0.5) - 1.0 > top)
		{
			random.skipNext(2 * (numberOfBlocks + 1));
			return true;
		}
#endif
	}
#if !PLATFORM_FLOAT_ORE_VEINS
	// Dividing by a power of two and multiplying by its inverse give the same double.
	const bool powerOfTwo = (numberOfBlocks & (numberOfBlocks - 1)) == 0;
	const gen_real_t inverse = 1.0 / (gen_real_t)numberOfBlocks;
#endif
	for (int_t l = 0; l <= numberOfBlocks; l++)
	{
#if PLATFORM_FLOAT_ORE_VEINS
		const gen_real_t blockFraction = static_cast<gen_real_t>(l) * inverseBlockCount;
		gen_real_t d6 = d + (d1 - d) * blockFraction;
		gen_real_t d7 = d4 + (d5 - d4) * blockFraction;
		gen_real_t d8 = d2 + (d3 - d2) * blockFraction;
#else
		const gen_real_t s6 = (d1 - d) * (gen_real_t)l;
		const gen_real_t s7 = (d5 - d4) * (gen_real_t)l;
		const gen_real_t s8 = (d3 - d2) * (gen_real_t)l;
		gen_real_t d6 = d + (powerOfTwo ? s6 * inverse : s6 / (gen_real_t)numberOfBlocks);
		gen_real_t d7 = d4 + (powerOfTwo ? s7 * inverse : s7 / (gen_real_t)numberOfBlocks);
		gen_real_t d8 = d2 + (powerOfTwo ? s8 * inverse : s8 / (gen_real_t)numberOfBlocks);
#endif
#if PLATFORM_FLOAT_ORE_VEINS
		const gen_real_t d9 = (static_cast<gen_real_t>(random.nextDoubleFloat()) *
			static_cast<gen_real_t>(numberOfBlocks)) / GEN_R(16.0);
#else
		const gen_real_t d9 = (static_cast<gen_real_t>(random.nextDouble()) *
			static_cast<gen_real_t>(numberOfBlocks)) / GEN_R(16.0);
#endif
		// d10 and d11 were two spellings of one expression, so they were always
		// equal; evaluating it once drops a sin() and a multiply per step.
		gen_real_t d10 = (gen_real_t)stepWidth[l] * d9 + GEN_R(1.0);
		gen_real_t d11 = d10;
		// The half-extents are loop-invariant across the three nested voxel
		// loops, which recomputed `d10 / 2.0` for every single cell. Hoisting is
		// bit-identical (same expression, same operands), it just stops the
		// divide from running ~4000 times per vein instead of once per step.
		const gen_real_t r10 = d10 / GEN_R(2.0);
		const gen_real_t r11 = d11 / GEN_R(2.0);
#if PLATFORM_FLOAT_ORE_VEINS
		const gen_real_t inverseR10 = GEN_R(1.0) / r10;
		const gen_real_t inverseR11 = GEN_R(1.0) / r11;
#endif
		int_t i1 = GEN_FLOOR(d6 - r10);
		int_t j1 = GEN_FLOOR(d7 - r11);
		int_t k1 = GEN_FLOOR(d8 - r10);
		int_t l1 = GEN_FLOOR(d6 + r10);
		int_t i2 = GEN_FLOOR(d7 + r11);
		int_t j2 = GEN_FLOOR(d8 + r10);
		if (j1 > top)
			continue;
		i2 = std::min(i2, top);
#if PLATFORM_FLOAT_ORE_VEINS
		for (int_t k2 = i1; k2 <= l1; k2++)
		{
			gen_real_t d12 = (((gen_real_t)k2 + GEN_R(0.5)) - d6) * inverseR10;
			// The original recomputed d12*d12 up to three times per voxel and
			// d13*d13 twice; the partial sums are the same value each time.
			gen_real_t sx = d12 * d12;
			if (sx >= GEN_R(1.0))
				continue;
			for (int_t l2 = j1; l2 <= i2; l2++)
			{
				gen_real_t d13 = (((gen_real_t)l2 + GEN_R(0.5)) - d7) * inverseR11;
				gen_real_t sxy = sx + d13 * d13;
				if (sxy >= GEN_R(1.0))
					continue;
				for (int_t i3 = k1; i3 <= j2; i3++)
				{
					gen_real_t d14 = (((gen_real_t)i3 + GEN_R(0.5)) - d8) * inverseR10;
					if (sxy + d14 * d14 < GEN_R(1.0))
						world->replaceBlockForPopulation(k2, l2, i3,
						                                 stoneId, minableBlockId);
				}
			}
		}
#else
		// A cell is inside when the sum of its three squared terms, each ((cell + 0.5) - centre) /
		// radius, is below 1 (they are never negative, so the partial sums need no test of their
		// own). Dividing for each term is most of a step's cost on the Pentium III, so the sum is
		// first taken with the inverse of the radius. The two sums differ by a few units in the
		// last place, far less than MARGIN: only a sum that close to 1 needs the real divisions.
		constexpr double MARGIN = 1e-9;
		constexpr int_t MAX_SPAN = 32;
		const bool cached = j2 - k1 < MAX_SPAN && i2 - j1 < MAX_SPAN;
		const auto exactSum = [&](int_t k2, int_t l2, int_t i3) {
			const gen_real_t ex = (((gen_real_t)k2 + GEN_R(0.5)) - d6) / r10;
			const gen_real_t ey = (((gen_real_t)l2 + GEN_R(0.5)) - d7) / r11;
			const gen_real_t ez = (((gen_real_t)i3 + GEN_R(0.5)) - d8) / r10;
			const gen_real_t sxy = ex * ex + ey * ey;
			return sxy + ez * ez;
		};
		double yTerm[MAX_SPAN];
		double zTerm[MAX_SPAN];
		const double inverseRadius = 1.0 / r10;
		if (cached)
		{
			for (int_t l2 = j1; l2 <= i2; l2++)
			{
				const double v = ((static_cast<double>(l2) + 0.5) - d7) * inverseRadius;
				yTerm[l2 - j1] = v * v;
			}
			for (int_t i3 = k1; i3 <= j2; i3++)
			{
				const double v = ((static_cast<double>(i3) + 0.5) - d8) * inverseRadius;
				zTerm[i3 - k1] = v * v;
			}
		}
		for (int_t k2 = i1; k2 <= l1; k2++)
		{
			const double vx = ((static_cast<double>(k2) + 0.5) - d6) * inverseRadius;
			const double sx = vx * vx;
			if (cached && sx > 1.0 + MARGIN)
				continue;
			for (int_t l2 = j1; l2 <= i2; l2++)
			{
				const double sxy = cached ? sx + yTerm[l2 - j1] : 0.0;
				if (cached && sxy > 1.0 + MARGIN)
					continue;
				for (int_t i3 = k1; i3 <= j2; i3++)
				{
					if (cached)
					{
						const double sum = sxy + zTerm[i3 - k1];
						if (sum > 1.0 + MARGIN || (sum > 1.0 - MARGIN && !(exactSum(k2, l2, i3) < GEN_R(1.0))))
							continue;
					}
					else if (!(exactSum(k2, l2, i3) < GEN_R(1.0)))
						continue;
					if (square != nullptr)
					{
						// Most cells of a step are cells the previous one already filled. Outside
						// the population fast path replaceBlockForPopulation() is this same test
						// and setBlock(), behind a longer list of others.
						const std::uint32_t dx = static_cast<std::uint32_t>(k2 >> 4) - static_cast<std::uint32_t>(square->baseX);
						const std::uint32_t dz = static_cast<std::uint32_t>(i3 >> 4) - static_cast<std::uint32_t>(square->baseZ);
						if (dx < 2u && dz < 2u && l2 >= 0)
						{
							if (square->chunks[dz * 2 + dx]->getBlockID(k2 & 15, l2, i3 & 15) == stoneId)
								world->setBlock(k2, l2, i3, minableBlockId);
							continue;
						}
					}
					world->replaceBlockForPopulation(k2, l2, i3, stoneId, minableBlockId);
				}
			}
		}
#endif
	}
	return true;
}

// From erluza 997144c6: same vein shape/RNG sequence as generate(), writing
// directly into Chunk's 16-bit storage so IDs >= 256 (copper ore) can spawn
// before skylight without modifying vanilla BiomeDecorator RNG.
bool WorldGenMinable::generateInChunk(Chunk *chunk, Random &random,
                                      int_t chunkX, int_t chunkZ,
                                      int_t i, int_t j, int_t k)
{
	if (chunk == nullptr)
		return false;

	float f = random.nextFloat() * 3.1415927f;
	gen_real_t d = (float)JavaArithmetic::intAdd(i, 8) + (MathHelper::sin(f) * (float)numberOfBlocks) / 8.0f;
	gen_real_t d1 = (float)JavaArithmetic::intAdd(i, 8) - (MathHelper::sin(f) * (float)numberOfBlocks) / 8.0f;
	gen_real_t d2 = (float)JavaArithmetic::intAdd(k, 8) + (MathHelper::cos(f) * (float)numberOfBlocks) / 8.0f;
	gen_real_t d3 = (float)JavaArithmetic::intAdd(k, 8) - (MathHelper::cos(f) * (float)numberOfBlocks) / 8.0f;
	gen_real_t d4 = JavaArithmetic::intSub(JavaArithmetic::intAdd(j, random.nextInt(3)), 2);
	gen_real_t d5 = JavaArithmetic::intSub(JavaArithmetic::intAdd(j, random.nextInt(3)), 2);
	const int_t stoneId = targetBlockId;
#if PLATFORM_FLOAT_ORE_VEINS
	const gen_real_t inverseBlockCount = GEN_R(1.0) / static_cast<gen_real_t>(numberOfBlocks);
#endif
	for (int_t l = 0; l <= numberOfBlocks; l++)
	{
#if PLATFORM_FLOAT_ORE_VEINS
		const gen_real_t blockFraction = static_cast<gen_real_t>(l) * inverseBlockCount;
		gen_real_t d6 = d + (d1 - d) * blockFraction;
		gen_real_t d7 = d4 + (d5 - d4) * blockFraction;
		gen_real_t d8 = d2 + (d3 - d2) * blockFraction;
#else
		gen_real_t d6 = d + ((d1 - d) * (gen_real_t)l) / (gen_real_t)numberOfBlocks;
		gen_real_t d7 = d4 + ((d5 - d4) * (gen_real_t)l) / (gen_real_t)numberOfBlocks;
		gen_real_t d8 = d2 + ((d3 - d2) * (gen_real_t)l) / (gen_real_t)numberOfBlocks;
#endif
#if PLATFORM_FLOAT_ORE_VEINS
		const gen_real_t d9 = (static_cast<gen_real_t>(random.nextDoubleFloat()) *
			static_cast<gen_real_t>(numberOfBlocks)) / GEN_R(16.0);
#else
		const gen_real_t d9 = (static_cast<gen_real_t>(random.nextDouble()) *
			static_cast<gen_real_t>(numberOfBlocks)) / GEN_R(16.0);
#endif
		gen_real_t d10 = (gen_real_t)(MathHelper::sin(((float)l * 3.1415927f) / (float)numberOfBlocks) + 1.0f) * d9 + GEN_R(1.0);
		gen_real_t d11 = d10;
		const gen_real_t r10 = d10 / GEN_R(2.0);
		const gen_real_t r11 = d11 / GEN_R(2.0);
#if PLATFORM_FLOAT_ORE_VEINS
		const gen_real_t inverseR10 = GEN_R(1.0) / r10;
		const gen_real_t inverseR11 = GEN_R(1.0) / r11;
#endif
		int_t i1 = GEN_FLOOR(d6 - r10);
		int_t j1 = GEN_FLOOR(d7 - r11);
		int_t k1 = GEN_FLOOR(d8 - r10);
		int_t l1 = GEN_FLOOR(d6 + r10);
		int_t i2 = GEN_FLOOR(d7 + r11);
		int_t j2 = GEN_FLOOR(d8 + r10);
		for (int_t k2 = i1; k2 <= l1; k2++)
		{
			if ((k2 >> 4) != chunkX)
				continue;
#if PLATFORM_FLOAT_ORE_VEINS
			gen_real_t d12 = (((gen_real_t)k2 + GEN_R(0.5)) - d6) * inverseR10;
#else
			gen_real_t d12 = (((gen_real_t)k2 + GEN_R(0.5)) - d6) / r10;
#endif
			gen_real_t sx = d12 * d12;
			if (sx >= GEN_R(1.0))
				continue;
			for (int_t l2 = j1; l2 <= i2; l2++)
			{
				if (l2 < 0 || l2 >= 256)
					continue;
#if PLATFORM_FLOAT_ORE_VEINS
				gen_real_t d13 = (((gen_real_t)l2 + GEN_R(0.5)) - d7) * inverseR11;
#else
				gen_real_t d13 = (((gen_real_t)l2 + GEN_R(0.5)) - d7) / r11;
#endif
				gen_real_t sxy = sx + d13 * d13;
				if (sxy >= GEN_R(1.0))
					continue;
				for (int_t i3 = k1; i3 <= j2; i3++)
				{
					if ((i3 >> 4) != chunkZ)
						continue;
#if PLATFORM_FLOAT_ORE_VEINS
					gen_real_t d14 = (((gen_real_t)i3 + GEN_R(0.5)) - d8) * inverseR10;
#else
					gen_real_t d14 = (((gen_real_t)i3 + GEN_R(0.5)) - d8) / r10;
#endif
					if (sxy + d14 * d14 < GEN_R(1.0))
						chunk->replaceBlockIDForPopulation(k2 & 15, l2, i3 & 15,
						                                   stoneId, minableBlockId);
				}
			}
		}
	}
	return true;
}
