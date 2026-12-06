#include "Nether1165Generator.h"

#include "java/Arithmetic.h"

#include <algorithm>
#ifdef NETHER1165_CARVE_LOG
#include <cstdio>
#endif
#include <cmath>
#include <cstring>
#include <vector>

namespace Nether1165
{

namespace
{
// ---- MultiNoiseBiomeSource.Preset.NETHER ------------------------------------
struct ClimateParameters
{
	float temperature, humidity, altitude, weirdness, offset;
};

// Biome.ClimateParameters per biome, in preset order (= enum Biome order).
const ClimateParameters NETHER_PARAMETERS[BIOME_COUNT] = {
	{0.0f, 0.0f, 0.0f, 0.0f, 0.0f},     // nether_wastes
	{0.0f, -0.5f, 0.0f, 0.0f, 0.0f},    // soul_sand_valley
	{0.4f, 0.0f, 0.0f, 0.0f, 0.0f},     // crimson_forest
	{0.0f, 0.5f, 0.0f, 0.0f, 0.375f},   // warped_forest
	{-0.5f, 0.0f, 0.0f, 0.0f, 0.175f},  // basalt_deltas
};

inline float sq(float d) { return jfMul(d, d); }

// Biome.ClimateParameters.fitness, float arithmetic in Java's order.
float fitness(const ClimateParameters &self, const ClimateParameters &o)
{
	float r = sq(jfSub(self.temperature, o.temperature));
	r = jfAdd(r, sq(jfSub(self.humidity, o.humidity)));
	r = jfAdd(r, sq(jfSub(self.altitude, o.altitude)));
	r = jfAdd(r, sq(jfSub(self.weirdness, o.weirdness)));
	r = jfAdd(r, sq(jfSub(self.offset, o.offset)));
	return r;
}

// FuzzyOffsetBiomeZoomer.getFiddle
inline double getFiddle(long_t v)
{
	const double d = static_cast<double>(static_cast<int_t>(JavaArithmetic::longShr(v, 24) & 1023)) / 1024.0;
	return (d - 0.5) * 0.9;
}

// FuzzyOffsetBiomeZoomer.getFiddledDistance
double getFiddledDistance(long_t seed, int_t x, int_t y, int_t z, double dx, double dy, double dz)
{
	long_t v = lcgNext(seed, x);
	v = lcgNext(v, y);
	v = lcgNext(v, z);
	v = lcgNext(v, x);
	v = lcgNext(v, y);
	v = lcgNext(v, z);
	const double fx = getFiddle(v);
	v = lcgNext(v, seed);
	const double fy = getFiddle(v);
	v = lcgNext(v, seed);
	const double fz = getFiddle(v);
	return (dz + fz) * (dz + fz) + (dy + fy) * (dy + fy) + (dx + fx) * (dx + fx);
}

// FuzzyOffsetBiomeZoomer.getBiome, returns the chosen quart (qx, qz); qy is
// irrelevant for the Nether source.
void zoom(long_t zoomSeed, int_t x, int_t y, int_t z, int_t &outQx, int_t &outQz)
{
	const int_t i = x - 2;
	const int_t j = y - 2;
	const int_t k = z - 2;
	const int_t l = i >> 2;
	const int_t m = j >> 2;
	const int_t n = k >> 2;
	const double d = static_cast<double>(i & 3) / 4.0;
	const double e = static_cast<double>(j & 3) / 4.0;
	const double f = static_cast<double>(k & 3) / 4.0;
	int_t best = 0;
	double bestDist = 0.0;
	for (int_t o = 0; o < 8; ++o)
	{
		const bool bx = (o & 4) == 0;
		const bool by = (o & 2) == 0;
		const bool bz = (o & 1) == 0;
		const double dist = getFiddledDistance(zoomSeed, bx ? l : l + 1, by ? m : m + 1, bz ? n : n + 1,
		                                       bx ? d : d - 1.0, by ? e : e - 1.0, bz ? f : f - 1.0);
		if (o == 0 || bestDist > dist)
		{
			best = o;
			bestDist = dist;
		}
	}
	outQx = (best & 4) == 0 ? l : l + 1;
	outQz = (best & 1) == 0 ? n : n + 1;
}

// NoiseBasedChunkGenerator.BIOME_WEIGHTS: 10.0F / Mth.sqrt((float)(x*x+z*z) + 0.2F)
float biomeWeight(int_t dx, int_t dz)
{
	const float r2 = jfAdd(jfFromInt(dx * dx + dz * dz), 0.2f);
	const float root = static_cast<float>(std::sqrt(static_cast<double>(r2)));
	return jfDiv(10.0f, root);
}

// Mojang 1.16.5 NoiseSettings of NoiseGeneratorSettings.NETHER:
// height 128, sampling (1.0, 3.0, 80.0, 60.0), top slide (120, 3, 0),
// bottom slide (320, 4, -1), size horizontal 1, vertical 2, density factor 0,
// density offset 0.019921875, no random density offset, no island noise.
constexpr int_t CHUNK_WIDTH = 4;   // noiseSizeHorizontal * 4
constexpr int_t CHUNK_HEIGHT = 8;  // noiseSizeVertical * 4
constexpr int_t CELLS_X = 16 / CHUNK_WIDTH;
constexpr int_t CELLS_Y = HEIGHT / CHUNK_HEIGHT;
constexpr int_t CELLS_Z = 16 / CHUNK_WIDTH;
const double XZ_SCALE = 684.412 * 1.0;
const double Y_SCALE = 684.412 * 3.0;
const double XZ_MAIN_SCALE = XZ_SCALE / 80.0;
const double Y_MAIN_SCALE = Y_SCALE / 60.0;
const double TOP_SLIDE_TARGET = 120.0, TOP_SLIDE_SIZE = 3.0, TOP_SLIDE_OFFSET = 0.0;
const double BOTTOM_SLIDE_TARGET = 320.0, BOTTOM_SLIDE_SIZE = 4.0, BOTTOM_SLIDE_OFFSET = -1.0;
const double DENSITY_FACTOR = 0.0;
const double DENSITY_OFFSET = 0.019921875;

inline bool isCarverReplaceable(std::uint8_t b)
{
	// NetherWorldCarver.replaceableBlocks (the overworld entries never occur here).
	switch (b)
	{
	case NETHERRACK: case SOUL_SAND: case SOUL_SOIL: case CRIMSON_NYLIUM: case WARPED_NYLIUM:
	case NETHER_WART_BLOCK: case WARPED_WART_BLOCK: case BASALT: case BLACKSTONE:
		return true;
	default:
		return false;
	}
}
}

struct Generator::Impl
{
	explicit Impl(long_t seed);
	~Impl();

	// biome source
	NormalNoise *temperatureNoise;
	NormalNoise *humidityNoise;
	NormalNoise *altitudeNoise;
	NormalNoise *weirdnessNoise;
	long_t zoomSeed;

	// NoiseBasedChunkGenerator
	PerlinNoise *minLimitNoise;
	PerlinNoise *maxLimitNoise;
	PerlinNoise *mainNoise;
	PerlinNoise *surfaceNoise;
	double depthOffset; // fillNoiseColumn's var4: constant, every Nether biome is depth 0.1 / scale 0.2
	double depthScale;  // var6

	// surface builders (each SurfaceBuilder is a singleton seeded with the world seed)
	PerlinNoise *netherDecoration;       // NetherSurfaceBuilder: [-3..0]
	PerlinNoise *forestDecoration;       // NetherForestSurfaceBuilder (crimson + warped share it): [0]
	PerlinNoise *soulFloor[2];           // SoulSandValley floors: soul sand, soul soil
	PerlinNoise *soulCeiling[2];         // ceilings: soul sand, soul soil
	PerlinNoise *soulPatch;
	PerlinNoise *basaltFloor[2];         // BasaltDeltas floors: basalt, blackstone
	PerlinNoise *basaltCeiling[1];       // ceiling: basalt
	PerlinNoise *basaltPatch;

	// per-chunk scratch
	std::uint8_t noiseBiomeCache[6][6];
	int_t cacheQx0 = 0, cacheQz0 = 0;
	std::vector<std::uint8_t> carvingMask; // 16*16*128 bits, BitSet index x | z << 4 | y << 8

	// Noise columns are shared by neighbouring chunks (the 5x5 column grid of a
	// chunk overlaps its neighbours' by one row): a small direct-mapped cache
	// keeps them, so a column is sampled once instead of up to four times. The
	// values are the very same doubles, only not recomputed.
	struct ColumnCacheEntry
	{
		int_t x, z;
		bool valid;
		double values[CELLS_Y + 1];
	};
	static constexpr int_t COLUMN_CACHE_SIZE = 256;
	std::vector<ColumnCacheEntry> columnCache;

	double sampleAndClampNoise(int_t x, int_t y, int_t z) const;
	void fillNoiseColumn(double *column, int_t x, int_t z) const;
	const double *noiseColumn(int_t x, int_t z);
	void fillFromNoise(int_t cx, int_t cz, std::uint8_t *blocks);
	int_t cachedNoiseBiome(const Generator &gen, int_t qx, int_t qz) const;
	int_t cachedBiomeAt(const Generator &gen, int_t x, int_t y, int_t z) const;
	void buildSurface(const Generator &gen, int_t cx, int_t cz, std::uint8_t *blocks);
	void applyCarvers(long_t seed, int_t cx, int_t cz, std::uint8_t *blocks);
};

Generator::Impl::Impl(long_t seed)
	: carvingMask(16 * 16 * 128 / 8, 0)
	, columnCache(COLUMN_CACHE_SIZE)
{
	const std::vector<double> amps = {1.0, 1.0}; // DEFAULT_NOISE_PARAMETERS (-7, [1, 1])
	{
		WorldgenRandom r0(seed);
		temperatureNoise = new NormalNoise(r0, -7, amps);
		WorldgenRandom r1(JavaArithmetic::longAdd(seed, 1));
		humidityNoise = new NormalNoise(r1, -7, amps);
		WorldgenRandom r2(JavaArithmetic::longAdd(seed, 2));
		altitudeNoise = new NormalNoise(r2, -7, amps);
		WorldgenRandom r3(JavaArithmetic::longAdd(seed, 3));
		weirdnessNoise = new NormalNoise(r3, -7, amps);
	}
	zoomSeed = obfuscateSeed(seed);

	{
		// Constructor order of NoiseBasedChunkGenerator; the depth noise that
		// follows consumeCount(2620) is only read with randomDensityOffset.
		WorldgenRandom random(seed);
		minLimitNoise = new PerlinNoise(random, -15, 0);
		maxLimitNoise = new PerlinNoise(random, -15, 0);
		mainNoise = new PerlinNoise(random, -7, 0);
		surfaceNoise = new PerlinNoise(random, -3, 0);
	}

	{
		// fillNoiseColumn's biome blend. All five Nether biomes are depth 0.1F,
		// scale 0.2F (VanillaBiomes), so the 5x5 blend is the same for every
		// column; it is evaluated once here with Java's exact float steps.
		const float depth = 0.1f, scale = 0.2f;
		float sumScale = 0.0f, sumDepth = 0.0f, sumWeight = 0.0f;
		for (int_t dx = -2; dx <= 2; ++dx)
		{
			for (int_t dz = -2; dz <= 2; ++dz)
			{
				const float factor = depth > depth ? 0.5f : 1.0f;
				const float w = jfDiv(jfMul(factor, biomeWeight(dx, dz)), jfAdd(depth, 2.0f));
				sumScale = jfAdd(sumScale, jfMul(scale, w));
				sumDepth = jfAdd(sumDepth, jfMul(depth, w));
				sumWeight = jfAdd(sumWeight, w);
			}
		}
		const float avgDepth = jfDiv(sumDepth, sumWeight);
		const float avgScale = jfDiv(sumScale, sumWeight);
		const double d = static_cast<double>(jfSub(jfMul(avgDepth, 0.5f), 0.125f));
		const double s = static_cast<double>(jfAdd(jfMul(avgScale, 0.9f), 0.1f));
		depthOffset = d * 0.265625;
		depthScale = 96.0 / s;
	}

	{
		WorldgenRandom r(seed);
		netherDecoration = new PerlinNoise(r, -3, 0);
	}
	{
		WorldgenRandom r(seed);
		forestDecoration = new PerlinNoise(r, 0, 0);
	}
	// NetherCappedSurfaceBuilder.initNoise: floors seed+i, ceilings seed+floors+i,
	// patch seed+floors+ceilings; each a single octave -4 (patch: octave 0).
	for (int_t i = 0; i < 2; ++i)
	{
		WorldgenRandom r(JavaArithmetic::longAdd(seed, i));
		soulFloor[i] = new PerlinNoise(r, -4, -4);
	}
	for (int_t i = 0; i < 2; ++i)
	{
		WorldgenRandom r(JavaArithmetic::longAdd(seed, 2 + i));
		soulCeiling[i] = new PerlinNoise(r, -4, -4);
	}
	{
		WorldgenRandom r(JavaArithmetic::longAdd(seed, 4));
		soulPatch = new PerlinNoise(r, 0, 0);
	}
	for (int_t i = 0; i < 2; ++i)
	{
		WorldgenRandom r(JavaArithmetic::longAdd(seed, i));
		basaltFloor[i] = new PerlinNoise(r, -4, -4);
	}
	{
		WorldgenRandom r(JavaArithmetic::longAdd(seed, 2));
		basaltCeiling[0] = new PerlinNoise(r, -4, -4);
	}
	{
		WorldgenRandom r(JavaArithmetic::longAdd(seed, 3));
		basaltPatch = new PerlinNoise(r, 0, 0);
	}
}

Generator::Impl::~Impl()
{
	delete temperatureNoise;
	delete humidityNoise;
	delete altitudeNoise;
	delete weirdnessNoise;
	delete minLimitNoise;
	delete maxLimitNoise;
	delete mainNoise;
	delete surfaceNoise;
	delete netherDecoration;
	delete forestDecoration;
	delete soulFloor[0];
	delete soulFloor[1];
	delete soulCeiling[0];
	delete soulCeiling[1];
	delete soulPatch;
	delete basaltFloor[0];
	delete basaltFloor[1];
	delete basaltCeiling[0];
	delete basaltPatch;
}

// NoiseBasedChunkGenerator.sampleAndClampNoise. Same sums as Java, except that
// the main noise is evaluated first and a limit noise whose value the final
// clampedLerp discards is skipped: clampedLerp(min, max, t) returns min for
// t < 0 and max for t > 1 without reading the other one, so the result is
// bit-identical and the PS2 (soft-float doubles) saves 16 octaves there.
double Generator::Impl::sampleAndClampNoise(int_t x, int_t y, int_t z) const
{
	double mainSum = 0.0;
	double f = 1.0;
	for (int_t i = 0; i < 8; ++i)
	{
		const ImprovedNoise *n = mainNoise->getOctaveNoise(i);
		if (n != nullptr)
		{
			mainSum += n->noise(PerlinNoise::wrap(static_cast<double>(x) * XZ_MAIN_SCALE * f),
			                    PerlinNoise::wrap(static_cast<double>(y) * Y_MAIN_SCALE * f),
			                    PerlinNoise::wrap(static_cast<double>(z) * XZ_MAIN_SCALE * f),
			                    Y_MAIN_SCALE * f,
			                    static_cast<double>(y) * Y_MAIN_SCALE * f) / f;
		}
		f /= 2.0;
	}
	const double delta = (mainSum / 10.0 + 1.0) / 2.0;
	const bool needMin = !(delta > 1.0);
	const bool needMax = !(delta < 0.0);

	double minSum = 0.0;
	double maxSum = 0.0;
	f = 1.0;
	for (int_t i = 0; i < 16; ++i)
	{
		const double nx = PerlinNoise::wrap(static_cast<double>(x) * XZ_SCALE * f);
		const double ny = PerlinNoise::wrap(static_cast<double>(y) * Y_SCALE * f);
		const double nz = PerlinNoise::wrap(static_cast<double>(z) * XZ_SCALE * f);
		const double yScale = Y_SCALE * f;
		if (needMin)
		{
			const ImprovedNoise *n = minLimitNoise->getOctaveNoise(i);
			if (n != nullptr)
				minSum += n->noise(nx, ny, nz, yScale, static_cast<double>(y) * yScale) / f;
		}
		if (needMax)
		{
			const ImprovedNoise *n = maxLimitNoise->getOctaveNoise(i);
			if (n != nullptr)
				maxSum += n->noise(nx, ny, nz, yScale, static_cast<double>(y) * yScale) / f;
		}
		f /= 2.0;
	}
	return Mth::clampedLerp(minSum / 512.0, maxSum / 512.0, delta);
}

// NoiseBasedChunkGenerator.fillNoiseColumn (x, z in noise cells).
void Generator::Impl::fillNoiseColumn(double *column, int_t x, int_t z) const
{
	const double randomDensity = 0.0;
	for (int_t y = 0; y <= CELLS_Y; ++y)
	{
		// Where the top slide factor is <= 0 the slide returns its target
		// whatever the noise was (clampedLerp(target, v, 0) = target + 0 * ...),
		// so that sample (y = 16, one in 17) is not computed.
		const bool slidOut = TOP_SLIDE_SIZE > 0.0 &&
		                     (static_cast<double>(CELLS_Y - y) - TOP_SLIDE_OFFSET) / TOP_SLIDE_SIZE <= 0.0;
		double v = slidOut ? 0.0 : sampleAndClampNoise(x, y, z);
		const double yOffset = 1.0 - static_cast<double>(y) * 2.0 / static_cast<double>(CELLS_Y) + randomDensity;
		const double density = yOffset * DENSITY_FACTOR + DENSITY_OFFSET;
		const double d = (density + depthOffset) * depthScale;
		if (d > 0.0)
			v += d * 4.0;
		else
			v += d;

		if (TOP_SLIDE_SIZE > 0.0)
		{
			const double t = (static_cast<double>(CELLS_Y - y) - TOP_SLIDE_OFFSET) / TOP_SLIDE_SIZE;
			v = Mth::clampedLerp(TOP_SLIDE_TARGET, v, t);
		}
		if (BOTTOM_SLIDE_SIZE > 0.0)
		{
			const double t = (static_cast<double>(y) - BOTTOM_SLIDE_OFFSET) / BOTTOM_SLIDE_SIZE;
			v = Mth::clampedLerp(BOTTOM_SLIDE_TARGET, v, t);
		}
		column[y] = v;
	}
}

const double *Generator::Impl::noiseColumn(int_t x, int_t z)
{
	ColumnCacheEntry &e = columnCache[static_cast<std::size_t>(((x & 15) << 4) | (z & 15))];
	if (!e.valid || e.x != x || e.z != z)
	{
		fillNoiseColumn(e.values, x, z);
		e.x = x;
		e.z = z;
		e.valid = true;
	}
	return e.values;
}

namespace
{
// Interpolation fractions of NoiseBasedChunkGenerator.fillFromNoise
// ((double) i / cellSize), precomputed: same doubles, no per-block division.
const double FRACTION_Y[CHUNK_HEIGHT] = {0.0, 0.125, 0.25, 0.375, 0.5, 0.625, 0.75, 0.875};
const double FRACTION_XZ[CHUNK_WIDTH] = {0.0, 0.25, 0.5, 0.75};

// generateBaseState's "density > 0" for the interpolated value l, where Java
// computes d = clamp(l / 200, -1, 1); d = d / 2 - d * d * d / 24. For
// |d| <= 1 the cubic term is at most d / 24, so d keeps the sign of l; only a
// subnormal l could round to 0 on the way, and that case takes the full path.
inline bool isSolid(double l)
{
	if (l > 1.0e-300)
		return true;
	if (!(l > 0.0))
		return false;
	double d = Mth::clamp(l / 200.0, -1.0, 1.0);
	d = d / 2.0 - d * d * d / 24.0;
	return d > 0.0;
}
}

// NoiseBasedChunkGenerator.fillFromNoise without structures: in the 1.16.5
// Nether only the soul sand valley fossil is noise affecting, and it is not
// part of this port yet (see 166-INFORME).
//
// PS2 speed-ups, all exact: (1) cached noise columns (noiseColumn); (2) the
// fractions are tables; (3) the density transform collapses to a sign test
// (isSolid); (4) a cell whose 8 corners all have the same sign with margin is
// filled without interpolating: every value the three nested lerps produce is
// a convex mix of the corners with a rounding error below 2^-50 of the largest
// corner, so when the smallest corner is above 1e-9 of the largest (or the
// largest below -1e-9 of the smallest) no block of the cell can change sign.
void Generator::Impl::fillFromNoise(int_t cx, int_t cz, std::uint8_t *blocks)
{
	const double *columns[2][CELLS_Z + 1];
	for (int_t z = 0; z < CELLS_Z + 1; ++z)
		columns[0][z] = noiseColumn(cx * CELLS_X, cz * CELLS_Z + z);

	int_t cur = 0;
	for (int_t xc = 0; xc < CELLS_X; ++xc)
	{
		const int_t nxt = cur ^ 1;
		for (int_t z = 0; z < CELLS_Z + 1; ++z)
			columns[nxt][z] = noiseColumn(cx * CELLS_X + xc + 1, cz * CELLS_Z + z);

		for (int_t zc = 0; zc < CELLS_Z; ++zc)
		{
			for (int_t yc = CELLS_Y - 1; yc >= 0; --yc)
			{
				const double n000 = columns[cur][zc][yc];
				const double n001 = columns[cur][zc + 1][yc];
				const double n100 = columns[nxt][zc][yc];
				const double n101 = columns[nxt][zc + 1][yc];
				const double n010 = columns[cur][zc][yc + 1];
				const double n011 = columns[cur][zc + 1][yc + 1];
				const double n110 = columns[nxt][zc][yc + 1];
				const double n111 = columns[nxt][zc + 1][yc + 1];

				const double corners[8] = {n000, n001, n100, n101, n010, n011, n110, n111};
				double lo = corners[0], hi = corners[0];
				for (int_t i = 1; i < 8; ++i)
				{
					lo = corners[i] < lo ? corners[i] : lo;
					hi = corners[i] > hi ? corners[i] : hi;
				}
				const int_t uniform = lo > 0.0 && lo > hi * 1.0e-9 ? 1
				                    : (hi < 0.0 && hi < lo * 1.0e-9 ? -1 : 0);
				if (uniform != 0)
				{
					for (int_t yy = 0; yy < CHUNK_HEIGHT; ++yy)
					{
						const int_t y = yc * CHUNK_HEIGHT + yy;
						const std::uint8_t b = uniform > 0 ? NETHERRACK : (y < SEA_LEVEL ? LAVA : AIR);
						for (int_t xx = 0; xx < CHUNK_WIDTH; ++xx)
							for (int_t zz = 0; zz < CHUNK_WIDTH; ++zz)
								blocks[blockIndex(xc * CHUNK_WIDTH + xx, y, zc * CHUNK_WIDTH + zz)] = b;
					}
					continue;
				}

				for (int_t yy = CHUNK_HEIGHT - 1; yy >= 0; --yy)
				{
					const int_t y = yc * CHUNK_HEIGHT + yy;
					const double ty = FRACTION_Y[yy];
					const double x0z0 = Mth::lerp(ty, n000, n010);
					const double x1z0 = Mth::lerp(ty, n100, n110);
					const double x0z1 = Mth::lerp(ty, n001, n011);
					const double x1z1 = Mth::lerp(ty, n101, n111);
					const std::uint8_t empty = y < SEA_LEVEL ? LAVA : AIR;

					for (int_t xx = 0; xx < CHUNK_WIDTH; ++xx)
					{
						const int_t lx = xc * CHUNK_WIDTH + xx;
						const double tx = FRACTION_XZ[xx];
						const double z0 = Mth::lerp(tx, x0z0, x1z0);
						const double z1 = Mth::lerp(tx, x0z1, x1z1);

						for (int_t zz = 0; zz < CHUNK_WIDTH; ++zz)
						{
							const int_t lz = zc * CHUNK_WIDTH + zz;
							// generateBaseState
							blocks[blockIndex(lx, y, lz)] = isSolid(Mth::lerp(FRACTION_XZ[zz], z0, z1)) ? NETHERRACK : empty;
						}
					}
				}
			}
		}
		cur = nxt;
	}
}

int_t Generator::Impl::cachedNoiseBiome(const Generator &gen, int_t qx, int_t qz) const
{
	const int_t ix = qx - cacheQx0;
	const int_t iz = qz - cacheQz0;
	if (ix >= 0 && ix < 6 && iz >= 0 && iz < 6)
		return noiseBiomeCache[ix][iz];
	return gen.noiseBiome(qx, qz);
}

int_t Generator::Impl::cachedBiomeAt(const Generator &gen, int_t x, int_t y, int_t z) const
{
	int_t qx, qz;
	zoom(zoomSeed, x, y, z, qx, qz);
	return cachedNoiseBiome(gen, qx, qz);
}

namespace
{
inline std::uint8_t getBlock(const std::uint8_t *blocks, int_t x, int_t y, int_t z)
{
	// ProtoChunk: above the noise (y 128..255) is AIR, below 0 is VOID_AIR.
	if (y < 0 || y >= HEIGHT)
		return AIR;
	return blocks[blockIndex(x, y, z)];
}

inline void setBlock(std::uint8_t *blocks, int_t x, int_t y, int_t z, std::uint8_t b)
{
	if (y >= 0 && y < HEIGHT)
		blocks[blockIndex(x, y, z)] = b;
}

// SurfaceBuilderBaseConfiguration (top, under, underwater).
struct SurfaceConfig
{
	std::uint8_t top, under, underwater;
};
const SurfaceConfig CONFIG_HELL = {NETHERRACK, NETHERRACK, NETHERRACK};
const SurfaceConfig CONFIG_CRIMSON_FOREST = {CRIMSON_NYLIUM, NETHERRACK, NETHER_WART_BLOCK};
const SurfaceConfig CONFIG_WARPED_FOREST = {WARPED_NYLIUM, NETHERRACK, WARPED_WART_BLOCK};

// From Mojang 1.16.5 NetherSurfaceBuilder.apply (nether_wastes).
void netherSurface(Random &random, std::uint8_t *blocks, const PerlinNoise &decoration,
                   int_t x, int_t z, double noise, const SurfaceConfig &config)
{
	const int_t seaLevel = SEA_LEVEL;
	const int_t lx = x & 15;
	const int_t lz = z & 15;
	const bool soulSand = decoration.getValue(static_cast<double>(x) * 0.03125, static_cast<double>(z) * 0.03125, 0.0) * 75.0 +
	                      random.nextDouble() > 0.0;
	const bool gravel = decoration.getValue(static_cast<double>(x) * 0.03125, 109.0, static_cast<double>(z) * 0.03125) * 75.0 +
	                    random.nextDouble() > 0.0;
	const int_t depth = JavaArithmetic::doubleToInt(noise / 3.0 + 3.0 + random.nextDouble() * 0.25);
	int_t run = -1;
	std::uint8_t top = config.top;
	std::uint8_t under = config.under;
	for (int_t y = 127; y >= 0; --y)
	{
		const std::uint8_t b = getBlock(blocks, lx, y, lz);
		if (b == AIR)
		{
			run = -1;
		}
		else if (b == NETHERRACK)
		{
			if (run == -1)
			{
				bool shallow = false;
				if (depth <= 0)
				{
					shallow = true;
					under = config.under;
				}
				else if (y >= seaLevel - 4 && y <= seaLevel + 1)
				{
					top = config.top;
					under = config.under;
					if (gravel)
					{
						top = GRAVEL;
						under = config.under;
					}
					if (soulSand)
					{
						top = SOUL_SAND;
						under = SOUL_SAND;
					}
				}
				if (y < seaLevel && shallow)
					top = LAVA;
				run = depth;
				setBlock(blocks, lx, y, lz, y >= seaLevel - 1 ? top : under);
			}
			else if (run > 0)
			{
				--run;
				setBlock(blocks, lx, y, lz, under);
			}
		}
	}
}

// From Mojang 1.16.5 NetherForestSurfaceBuilder.apply (crimson and warped forest).
void netherForestSurface(Random &random, std::uint8_t *blocks, const PerlinNoise &decoration,
                         int_t x, int_t z, double noise, const SurfaceConfig &config)
{
	const int_t seaLevel = SEA_LEVEL;
	const int_t lx = x & 15;
	const int_t lz = z & 15;
	const double d1 = decoration.getValue(static_cast<double>(x) * 0.1, static_cast<double>(seaLevel), static_cast<double>(z) * 0.1);
	const bool underTop = d1 > 0.15 + random.nextDouble() * 0.35;
	const double d2 = decoration.getValue(static_cast<double>(x) * 0.1, 109.0, static_cast<double>(z) * 0.1);
	const bool wartTop = d2 > 0.25 + random.nextDouble() * 0.9;
	const int_t depth = JavaArithmetic::doubleToInt(noise / 3.0 + 3.0 + random.nextDouble() * 0.25);
	int_t run = -1;
	std::uint8_t under = config.under;
	for (int_t y = 127; y >= 0; --y)
	{
		std::uint8_t top = config.top;
		const std::uint8_t b = getBlock(blocks, lx, y, lz);
		if (b == AIR)
		{
			run = -1;
		}
		else if (b == NETHERRACK)
		{
			if (run == -1)
			{
				bool shallow = false;
				if (depth <= 0)
				{
					shallow = true;
					under = config.under;
				}
				if (underTop)
					top = config.under;
				else if (wartTop)
					top = config.underwater;
				if (y < seaLevel && shallow)
					top = LAVA;
				run = depth;
				setBlock(blocks, lx, y, lz, y >= seaLevel - 1 ? top : under);
			}
			else if (run > 0)
			{
				--run;
				setBlock(blocks, lx, y, lz, under);
			}
		}
	}
}

// NetherCappedSurfaceBuilder: the block whose noise is largest; on a tie
// Stream.max keeps the earlier entry (ImmutableMap insertion order).
std::uint8_t pickCapped(PerlinNoise *const *noises, const std::uint8_t *states, int_t count, int_t x, int_t z)
{
	int_t best = 0;
	double bestValue = noises[0]->getValue(static_cast<double>(x), static_cast<double>(SEA_LEVEL), static_cast<double>(z));
	for (int_t i = 1; i < count; ++i)
	{
		const double v = noises[i]->getValue(static_cast<double>(x), static_cast<double>(SEA_LEVEL), static_cast<double>(z));
		if (javaDoubleCompare(bestValue, v) < 0)
		{
			best = i;
			bestValue = v;
		}
	}
	return states[best];
}

// From Mojang 1.16.5 NetherCappedSurfaceBuilder.apply (soul sand valley, basalt deltas).
void netherCappedSurface(Random &random, std::uint8_t *blocks, int_t x, int_t z, double noise,
                         PerlinNoise *const *floorNoises, const std::uint8_t *floorStates, int_t floorCount,
                         PerlinNoise *const *ceilingNoises, const std::uint8_t *ceilingStates, int_t ceilingCount,
                         const PerlinNoise &patchNoise, std::uint8_t patchState)
{
	const int_t seaLevel = SEA_LEVEL;
	const int_t patchLevel = seaLevel + 1;
	const int_t lx = x & 15;
	const int_t lz = z & 15;
	const int_t ceilingDepth = JavaArithmetic::doubleToInt(noise / 3.0 + 3.0 + random.nextDouble() * 0.25);
	const int_t floorDepth = JavaArithmetic::doubleToInt(noise / 3.0 + 3.0 + random.nextDouble() * 0.25);
	const bool patch = patchNoise.getValue(static_cast<double>(x) * 0.03125, 109.0, static_cast<double>(z) * 0.03125) * 75.0 +
	                   random.nextDouble() > 0.0;
	const std::uint8_t ceiling = pickCapped(ceilingNoises, ceilingStates, ceilingCount, x, z);
	const std::uint8_t floorBlock = pickCapped(floorNoises, floorStates, floorCount, x, z);
	std::uint8_t above = getBlock(blocks, lx, 128, lz);
	for (int_t y = 127; y >= 0; --y)
	{
		const std::uint8_t b = getBlock(blocks, lx, y, lz);
		if (above == NETHERRACK && (b == AIR || b == LAVA))
		{
			int_t py = y;
			for (int_t i = 0; i < ceilingDepth; ++i)
			{
				++py;
				if (getBlock(blocks, lx, py, lz) != NETHERRACK)
					break;
				setBlock(blocks, lx, py, lz, ceiling);
			}
		}
		if ((above == AIR || above == LAVA) && b == NETHERRACK)
		{
			int_t py = y;
			for (int_t i = 0; i < floorDepth && getBlock(blocks, lx, py, lz) == NETHERRACK; ++i)
			{
				if (patch && y >= patchLevel - 4 && y <= patchLevel + 1)
					setBlock(blocks, lx, py, lz, patchState);
				else
					setBlock(blocks, lx, py, lz, floorBlock);
				--py;
			}
		}
		above = b;
	}
}
}

// NoiseBasedChunkGenerator.buildSurfaceAndBedrock.
void Generator::Impl::buildSurface(const Generator &gen, int_t cx, int_t cz, std::uint8_t *blocks)
{
	static const std::uint8_t SOUL_STATES[2] = {SOUL_SAND, SOUL_SOIL};
	static const std::uint8_t BASALT_FLOOR_STATES[2] = {BASALT, BLACKSTONE};
	static const std::uint8_t BASALT_CEILING_STATES[1] = {BASALT};

	WorldgenRandom random;
	random.setBaseChunkSeed(cx, cz);
	const int_t minX = cx * 16;
	const int_t minZ = cz * 16;
	for (int_t lx = 0; lx < 16; ++lx)
	{
		for (int_t lz = 0; lz < 16; ++lz)
		{
			const int_t x = minX + lx;
			const int_t z = minZ + lz;
			// chunk.getHeight(WORLD_SURFACE_WG, x, z) + 1: ProtoChunk.getHeight is
			// the heightmap's first free y minus one, i.e. the highest non-air
			// block after NOISE (-1 for an empty column), so this is one above it.
			int_t topY = -1;
			for (int_t y = HEIGHT - 1; y >= 0; --y)
			{
				if (blocks[blockIndex(lx, y, lz)] != AIR)
				{
					topY = y;
					break;
				}
			}
			const int_t surfaceY = topY + 1;
			const double noise = surfaceNoise->getSurfaceNoiseValue(static_cast<double>(x) * 0.0625, static_cast<double>(z) * 0.0625,
			                                                        0.0625, static_cast<double>(lx) * 0.0625) * 15.0;
			switch (cachedBiomeAt(gen, x, surfaceY, z))
			{
			case SOUL_SAND_VALLEY:
				netherCappedSurface(random, blocks, x, z, noise, soulFloor, SOUL_STATES, 2,
				                    soulCeiling, SOUL_STATES, 2, *soulPatch, GRAVEL);
				break;
			case CRIMSON_FOREST:
				netherForestSurface(random, blocks, *forestDecoration, x, z, noise, CONFIG_CRIMSON_FOREST);
				break;
			case WARPED_FOREST:
				netherForestSurface(random, blocks, *forestDecoration, x, z, noise, CONFIG_WARPED_FOREST);
				break;
			case BASALT_DELTAS:
				netherCappedSurface(random, blocks, x, z, noise, basaltFloor, BASALT_FLOOR_STATES, 2,
				                    basaltCeiling, BASALT_CEILING_STATES, 1, *basaltPatch, GRAVEL);
				break;
			default:
				netherSurface(random, blocks, *netherDecoration, x, z, noise, CONFIG_HELL);
				break;
			}
		}
	}

	// setBedrock: roof at 127 - 0, floor at 0; BlockPos.betweenClosed walks x
	// fastest, so z is the outer loop here (the surface loop above is x outer).
	for (int_t lz = 0; lz < 16; ++lz)
	{
		for (int_t lx = 0; lx < 16; ++lx)
		{
			for (int_t i = 0; i < 5; ++i)
			{
				if (i <= random.nextInt(5))
					blocks[blockIndex(lx, HEIGHT - 1 - i, lz)] = BEDROCK;
			}
			for (int_t i = 4; i >= 0; --i)
			{
				if (i <= random.nextInt(5))
					blocks[blockIndex(lx, i, lz)] = BEDROCK;
			}
		}
	}
}

namespace
{
// From Mojang 1.16.5 NetherWorldCarver (CaveWorldCarver + WorldCarver), the
// carver of Carvers.NETHER_CAVE (probability 0.2), the only carver of every
// Nether biome. genHeight 128, getRange() 4.
class NetherCarver
{
public:
	NetherCarver(std::uint8_t *blocks, std::vector<std::uint8_t> &mask, int_t chunkX, int_t chunkZ)
		: blocks(blocks), mask(mask), chunkX(chunkX), chunkZ(chunkZ)
	{
	}

	void carve(Random &random, int_t startX, int_t startZ);

private:
	static constexpr int_t GEN_HEIGHT = 128;
	std::uint8_t *blocks;
	std::vector<std::uint8_t> &mask;
	int_t chunkX;
	int_t chunkZ;

	void genRoom(long_t seed, double x, double y, double z, float radius, double yScale);
	void genTunnel(long_t seed, double x, double y, double z, float thickness, float yaw, float pitch,
	               int_t branchIndex, int_t branchCount, double yScale);
	bool canReach(double x, double z, int_t branchIndex, int_t branchCount, float thickness) const;
	bool carveSphere(double x, double y, double z, double horizontalRadius, double verticalRadius);
	bool hasLiquid(int_t x0, int_t x1, int_t y0, int_t y1, int_t z0, int_t z1) const;
};

void NetherCarver::carve(Random &r, int_t startX, int_t startZ)
{
	const int_t maxLength = (4 * 2 - 1) * 16;
	const int_t a = r.nextInt(10) + 1;
	const int_t b = r.nextInt(a) + 1;
	const int_t caves = r.nextInt(b);
	for (int_t c = 0; c < caves; ++c)
	{
		const double x = static_cast<double>(startX * 16 + r.nextInt(16));
		const double y = static_cast<double>(r.nextInt(GEN_HEIGHT)); // NetherWorldCarver.getCaveY
		const double z = static_cast<double>(startZ * 16 + r.nextInt(16));
		int_t tunnels = 1;
		if (r.nextInt(4) == 0)
		{
			const float radius = jfAdd(1.0f, jfMul(r.nextFloat(), 6.0f));
			genRoom(r.nextLong(), x, y, z, radius, 0.5);
			tunnels += r.nextInt(4);
		}
		for (int_t t = 0; t < tunnels; ++t)
		{
			const float yaw = jfMul(r.nextFloat(), static_cast<float>(3.141592653589793 * 2.0));
			const float pitch = jfDiv(jfSub(r.nextFloat(), 0.5f), 4.0f);
			// NetherWorldCarver.getThickness: (nextFloat() * 2 + nextFloat()) * 2
			const float t1 = jfMul(r.nextFloat(), 2.0f);
			const float thickness = jfMul(jfAdd(t1, r.nextFloat()), 2.0f);
			const int_t length = maxLength - r.nextInt(maxLength / 4);
			genTunnel(r.nextLong(), x, y, z, thickness, yaw, pitch, 0, length, 5.0); // getYScale 5.0
		}
	}
}

void NetherCarver::genRoom(long_t, double x, double y, double z, float radius, double yScale)
{
	const double horizontal = 1.5 + static_cast<double>(jfMul(Mth::sin(static_cast<float>(3.141592653589793 / 2.0)), radius));
	const double vertical = horizontal * yScale;
	// CaveWorldCarver.genRoom really offsets x, not y.
	carveSphere(x + 1.0, y, z, horizontal, vertical);
}

void NetherCarver::genTunnel(long_t seed, double x, double y, double z, float thickness, float yaw, float pitch,
                             int_t branchIndex, int_t branchCount, double yScale)
{
	Random rr(seed);
	const int_t splitAt = rr.nextInt(branchCount / 2) + branchCount / 4;
	const bool steep = rr.nextInt(6) == 0;
	float yawChange = 0.0f;
	float pitchChange = 0.0f;
	const float pif = static_cast<float>(3.141592653589793);
	const float halfPif = static_cast<float>(3.141592653589793 / 2.0);

	for (int_t i = branchIndex; i < branchCount; ++i)
	{
		const float s = Mth::sin(jfDiv(jfMul(pif, jfFromInt(i)), jfFromInt(branchCount)));
		const double horizontal = 1.5 + static_cast<double>(jfMul(s, thickness));
		const double vertical = horizontal * yScale;
		const float cosPitch = Mth::cos(pitch);
		x += static_cast<double>(jfMul(Mth::cos(yaw), cosPitch));
		y += static_cast<double>(Mth::sin(pitch));
		z += static_cast<double>(jfMul(Mth::sin(yaw), cosPitch));
		pitch = jfMul(pitch, steep ? 0.92f : 0.7f);
		pitch = jfAdd(pitch, jfMul(pitchChange, 0.1f));
		yaw = jfAdd(yaw, jfMul(yawChange, 0.1f));
		pitchChange = jfMul(pitchChange, 0.9f);
		yawChange = jfMul(yawChange, 0.75f);
		{
			const float f1 = rr.nextFloat();
			const float f2 = rr.nextFloat();
			const float f3 = rr.nextFloat();
			pitchChange = jfAdd(pitchChange, jfMul(jfMul(jfSub(f1, f2), f3), 2.0f));
		}
		{
			const float f1 = rr.nextFloat();
			const float f2 = rr.nextFloat();
			const float f3 = rr.nextFloat();
			yawChange = jfAdd(yawChange, jfMul(jfMul(jfSub(f1, f2), f3), 4.0f));
		}

		if (i == splitAt && thickness > 1.0f)
		{
			{
				const long_t s1 = rr.nextLong();
				const float th = jfAdd(jfMul(rr.nextFloat(), 0.5f), 0.5f);
				genTunnel(s1, x, y, z, th, jfSub(yaw, halfPif), jfDiv(pitch, 3.0f), i, branchCount, 1.0);
			}
			{
				const long_t s2 = rr.nextLong();
				const float th = jfAdd(jfMul(rr.nextFloat(), 0.5f), 0.5f);
				genTunnel(s2, x, y, z, th, jfAdd(yaw, halfPif), jfDiv(pitch, 3.0f), i, branchCount, 1.0);
			}
			return;
		}

		if (rr.nextInt(4) != 0)
		{
			if (!canReach(x, z, i, branchCount, thickness))
				return;
			carveSphere(x, y, z, horizontal, vertical);
		}
	}
}

bool NetherCarver::canReach(double x, double z, int_t branchIndex, int_t branchCount, float thickness) const
{
	const double cx = static_cast<double>(chunkX * 16 + 8);
	const double cz = static_cast<double>(chunkZ * 16 + 8);
	const double dx = x - cx;
	const double dz = z - cz;
	const double remaining = static_cast<double>(branchCount - branchIndex);
	const double reach = static_cast<double>(jfAdd(jfAdd(thickness, 2.0f), 16.0f));
	return dx * dx + dz * dz - remaining * remaining <= reach * reach;
}

bool NetherCarver::hasLiquid(int_t x0, int_t x1, int_t y0, int_t y1, int_t z0, int_t z1) const
{
	// WorldCarver.hasWater with liquids = {LAVA, WATER}: interior columns only
	// check the layers just below and above the box, edge columns all of it.
	for (int_t x = x0; x < x1; ++x)
	{
		for (int_t z = z0; z < z1; ++z)
		{
			for (int_t y = y0 - 1; y <= y1 + 1; ++y)
			{
				if (getBlock(blocks, x, y, z) == LAVA)
					return true;
				const bool edge = x == x0 || x == x1 - 1 || z == z0 || z == z1 - 1;
				if (y != y1 + 1 && !edge)
					y = y1;
			}
		}
	}
	return false;
}

bool NetherCarver::carveSphere(double x, double y, double z, double hr, double vr)
{
	const double cx = static_cast<double>(chunkX * 16 + 8);
	const double cz = static_cast<double>(chunkZ * 16 + 8);
	if (x < cx - 16.0 - hr * 2.0 || z < cz - 16.0 - hr * 2.0 || x > cx + 16.0 + hr * 2.0 || z > cz + 16.0 + hr * 2.0)
		return false;
#ifdef NETHER1165_CARVE_LOG
	std::printf("S %.17g %.17g %.17g %.17g %.17g\n", x, y, z, hr, vr);
#endif

	const int_t x0 = std::max(Mth::floor(x - hr) - chunkX * 16 - 1, 0);
	const int_t x1 = std::min(Mth::floor(x + hr) - chunkX * 16 + 1, 16);
	const int_t y0 = std::max(Mth::floor(y - vr) - 1, 1);
	const int_t y1 = std::min(Mth::floor(y + vr) + 1, GEN_HEIGHT - 8);
	const int_t z0 = std::max(Mth::floor(z - hr) - chunkZ * 16 - 1, 0);
	const int_t z1 = std::min(Mth::floor(z + hr) - chunkZ * 16 + 1, 16);
	if (hasLiquid(x0, x1, y0, y1, z0, z1))
		return false;

	bool carved = false;
	for (int_t lx = x0; lx < x1; ++lx)
	{
		const int_t wx = lx + chunkX * 16;
		const double dx = (static_cast<double>(wx) + 0.5 - x) / hr;
		for (int_t lz = z0; lz < z1; ++lz)
		{
			const int_t wz = lz + chunkZ * 16;
			const double dz = (static_cast<double>(wz) + 0.5 - z) / hr;
			if (dx * dx + dz * dz >= 1.0)
				continue;
			for (int_t ly = y1; ly > y0; --ly)
			{
				const double dy = (static_cast<double>(ly) - 0.5 - y) / vr;
				// CaveWorldCarver.skip
				if (dy <= -0.7 || dx * dx + dy * dy + dz * dz >= 1.0)
					continue;
				// NetherWorldCarver.carveBlock
				const int_t bit = lx | lz << 4 | ly << 8;
				if ((mask[static_cast<std::size_t>(bit >> 3)] & (1u << (bit & 7))) != 0)
					continue;
				mask[static_cast<std::size_t>(bit >> 3)] |= static_cast<std::uint8_t>(1u << (bit & 7));
				const int_t idx = blockIndex(lx, ly, lz);
				if (isCarverReplaceable(blocks[idx]))
				{
					blocks[idx] = ly <= 31 ? LAVA : AIR;
					carved = true;
				}
			}
		}
	}
	return carved;
}
}

// ChunkGenerator.applyCarvers (Carving.AIR; the Nether has no LIQUID carvers).
void Generator::Impl::applyCarvers(long_t seed, int_t cx, int_t cz, std::uint8_t *blocks)
{
	std::fill(carvingMask.begin(), carvingMask.end(), static_cast<std::uint8_t>(0));
	NetherCarver carver(blocks, carvingMask, cx, cz);
	WorldgenRandom random;
	for (int_t sx = cx - 8; sx <= cx + 8; ++sx)
	{
		for (int_t sz = cz - 8; sz <= cz + 8; ++sz)
		{
			// Carver list index 0: seed + 0.
			random.setLargeFeatureSeed(seed, sx, sz);
			// CaveWorldCarver.isStartChunk: nextFloat() <= probability (0.2F)
			if (random.nextFloat() <= 0.2f)
				carver.carve(random, sx, sz);
		}
	}
}

// ---- Generator ---------------------------------------------------------------
Generator::Generator(long_t seed)
	: impl(new Impl(seed))
	, worldSeed(seed)
{
	// Build the shared Mth.SIN table here, on the thread that creates the world
	// (WorldProviderHell / ChunkProviderHell), so the chunk worker never races
	// on its lazy initialisation.
	Mth::sinIndex(0);
}

Generator::~Generator()
{
	delete impl;
}

int_t Generator::noiseBiome(int_t qx, int_t qz) const
{
	const double x = static_cast<double>(qx);
	const double z = static_cast<double>(qz);
	ClimateParameters p;
	p.temperature = static_cast<float>(impl->temperatureNoise->getValue(x, 0.0, z));
	p.humidity = static_cast<float>(impl->humidityNoise->getValue(x, 0.0, z));
	p.altitude = static_cast<float>(impl->altitudeNoise->getValue(x, 0.0, z));
	p.weirdness = static_cast<float>(impl->weirdnessNoise->getValue(x, 0.0, z));
	p.offset = 0.0f;
	// Stream.min(Comparator.comparing(fitness)): first minimum wins.
	int_t best = 0;
	float bestFitness = fitness(NETHER_PARAMETERS[0], p);
	for (int_t i = 1; i < BIOME_COUNT; ++i)
	{
		const float f = fitness(NETHER_PARAMETERS[i], p);
		if (javaFloatCompare(bestFitness, f) > 0)
		{
			best = i;
			bestFitness = f;
		}
	}
	return best;
}

int_t Generator::biomeAt(int_t x, int_t y, int_t z) const
{
	int_t qx, qz;
	zoom(impl->zoomSeed, x, y, z, qx, qz);
	return noiseBiome(qx, qz);
}

void Generator::generateChunk(int_t cx, int_t cz, std::uint8_t *blocks, std::uint8_t *biomes, bool carve)
{
	impl->cacheQx0 = cx * 4 - 1;
	impl->cacheQz0 = cz * 4 - 1;
	for (int_t i = 0; i < 6; ++i)
		for (int_t j = 0; j < 6; ++j)
			impl->noiseBiomeCache[i][j] = static_cast<std::uint8_t>(noiseBiome(impl->cacheQx0 + i, impl->cacheQz0 + j));

	impl->fillFromNoise(cx, cz, blocks);
	impl->buildSurface(*this, cx, cz, blocks);
	if (carve)
		impl->applyCarvers(worldSeed, cx, cz, blocks);

	if (biomes != nullptr)
	{
		for (int_t z = 0; z < 16; ++z)
			for (int_t x = 0; x < 16; ++x)
				biomes[z * 16 + x] = static_cast<std::uint8_t>(
					BIOME_ID_BASE + impl->cachedBiomeAt(*this, cx * 16 + x, BIOME_ARRAY_Y, cz * 16 + z));
	}
}

}
