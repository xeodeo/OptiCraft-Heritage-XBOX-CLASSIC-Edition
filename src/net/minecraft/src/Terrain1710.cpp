// Java 1.7.10 terrain (see Terrain1710.h). Every routine follows the decompiled source in
// mcp-diff/src1710 line by line, including its quirks (noted where they matter), because the same
// seed must give the same blocks. Checked against the jar with tools/gen1710 (terrain mode).
#include "Terrain1710.h"

#include "Biome1710.h"
#include "java/Random.h"
#include "java/StrictMathCompat.h"
#include "MathHelper.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace Terrain1710
{
namespace
{
// Block ids written by the 1.7.10 terrain pass (Blocks.java names).
constexpr int_t AIR = 0;
constexpr int_t STONE = 1;
constexpr int_t GRASS = 2;
constexpr int_t DIRT = 3;
constexpr int_t BEDROCK = 7;
constexpr int_t WATER = 9;      // Blocks.water (still)
constexpr int_t SAND = 12;
constexpr int_t GRAVEL = 13;
constexpr int_t SANDSTONE = 24;
constexpr int_t ICE = 79;
constexpr int_t STAINED_CLAY = 159;
constexpr int_t HARDENED_CLAY = 172;

// Rounds a float result to float. Java rounds every float operation; MSVC on the Xbox (x87,
// /arch:SSE) may keep a float expression at double precision until it is stored, and a cast to
// double of such an expression skips the float rounding entirely. The x86 twin showed cave edges
// moving by a block because of it, so every Java float step that feeds something else goes
// through here. The volatile store is what forces the rounding; it costs nothing measurable.
inline float rf(float v)
{
	volatile float t = v;
	return t;
}

inline long_t floorLong(double v) // MathHelper.floor_double_long
{
	const long_t i = static_cast<long_t>(v);
	return v < static_cast<double>(i) ? i - 1 : i;
}

inline int_t fastFloorSimplex(double v) // NoiseGeneratorSimplex.func_151607_a
{
	return v > 0.0 ? static_cast<int_t>(v) : static_cast<int_t>(v) - 1;
}

inline double denormalizeClamp(double a, double b, double t) // MathHelper.denormalizeClamp
{
	if (t < 0.0)
		return a;
	return t > 1.0 ? b : a + (b - a) * t;
}
}

// NoiseGeneratorImproved.java
class ImprovedNoise
{
public:
	explicit ImprovedNoise(Random &rand)
	{
		xCoord = rand.nextDouble() * 256.0;
		yCoord = rand.nextDouble() * 256.0;
		zCoord = rand.nextDouble() * 256.0;
		for (int_t i = 0; i < 256; ++i)
			perm[i] = i;
		for (int_t i = 0; i < 256; ++i)
		{
			const int_t j = rand.nextInt(256 - i) + i;
			const int_t t = perm[i];
			perm[i] = perm[j];
			perm[j] = t;
			perm[i + 256] = perm[i];
		}
	}

	void populate(double *out, double x0, double y0, double z0, int_t w, int_t h, int_t d,
		double sx, double sy, double sz, double amp) const
	{
		static const double GX[16] = {1, -1, 1, -1, 1, -1, 1, -1, 0, 0, 0, 0, 1, 0, -1, 0};
		static const double GY[16] = {1, 1, -1, -1, 0, 0, 0, 0, 1, -1, 1, -1, 1, -1, 1, -1};
		static const double GZ[16] = {0, 0, 0, 0, 1, 1, -1, -1, 1, 1, -1, -1, 0, 1, 0, -1};
		auto grad = [&](int_t hash, double x, double y, double z) {
			const int_t g = hash & 15;
			return GX[g] * x + GY[g] * y + GZ[g] * z;
		};
		auto grad2 = [&](int_t hash, double x, double z) { // func_76309_a
			const int_t g = hash & 15;
			return GX[g] * x + GZ[g] * z;
		};
		auto lerp = [](double t, double a, double b) { return a + t * (b - a); };
		const double inv = 1.0 / amp;

		if (h == 1)
		{
			int_t n = 0;
			for (int_t i = 0; i < w; ++i)
			{
				double x = x0 + static_cast<double>(i) * sx + xCoord;
				int_t xi = static_cast<int_t>(x);
				if (x < static_cast<double>(xi))
					--xi;
				const int_t X = xi & 0xFF;
				x -= static_cast<double>(xi);
				const double u = x * x * x * (x * (x * 6.0 - 15.0) + 10.0);
				for (int_t k = 0; k < d; ++k)
				{
					double z = z0 + static_cast<double>(k) * sz + zCoord;
					int_t zi = static_cast<int_t>(z);
					if (z < static_cast<double>(zi))
						--zi;
					const int_t Z = zi & 0xFF;
					z -= static_cast<double>(zi);
					const double v = z * z * z * (z * (z * 6.0 - 15.0) + 10.0);
					const int_t a = perm[X] + 0;
					const int_t aa = perm[a] + Z;
					const int_t b = perm[X + 1] + 0;
					const int_t ba = perm[b] + Z;
					const double l1 = lerp(u, grad2(perm[aa], x, z), grad(perm[ba], x - 1.0, 0.0, z));
					const double l2 = lerp(u, grad(perm[aa + 1], x, 0.0, z - 1.0), grad(perm[ba + 1], x - 1.0, 0.0, z - 1.0));
					out[n++] += lerp(v, l1, l2) * inv;
				}
			}
			return;
		}

		int_t n = 0;
		int_t lastY = -1;
		int_t aa = 0, ab = 0, ba = 0, bb = 0;
		double l1 = 0.0, l2 = 0.0, l3 = 0.0, l4 = 0.0;
		for (int_t i = 0; i < w; ++i)
		{
			double x = x0 + static_cast<double>(i) * sx + xCoord;
			int_t xi = static_cast<int_t>(x);
			if (x < static_cast<double>(xi))
				--xi;
			const int_t X = xi & 0xFF;
			x -= static_cast<double>(xi);
			const double u = x * x * x * (x * (x * 6.0 - 15.0) + 10.0);
			for (int_t k = 0; k < d; ++k)
			{
				double z = z0 + static_cast<double>(k) * sz + zCoord;
				int_t zi = static_cast<int_t>(z);
				if (z < static_cast<double>(zi))
					--zi;
				const int_t Z = zi & 0xFF;
				z -= static_cast<double>(zi);
				const double v = z * z * z * (z * (z * 6.0 - 15.0) + 10.0);
				for (int_t j = 0; j < h; ++j)
				{
					double y = y0 + static_cast<double>(j) * sy + yCoord;
					int_t yi = static_cast<int_t>(y);
					if (y < static_cast<double>(yi))
						--yi;
					const int_t Y = yi & 0xFF;
					y -= static_cast<double>(yi);
					const double t = y * y * y * (y * (y * 6.0 - 15.0) + 10.0);
					if (j == 0 || Y != lastY)
					{
						lastY = Y;
						const int_t a = perm[X] + Y;
						aa = perm[a] + Z;
						ab = perm[a + 1] + Z;
						const int_t b = perm[X + 1] + Y;
						ba = perm[b] + Z;
						bb = perm[b + 1] + Z;
						l1 = lerp(u, grad(perm[aa], x, y, z), grad(perm[ba], x - 1.0, y, z));
						l2 = lerp(u, grad(perm[ab], x, y - 1.0, z), grad(perm[bb], x - 1.0, y - 1.0, z));
						l3 = lerp(u, grad(perm[aa + 1], x, y, z - 1.0), grad(perm[ba + 1], x - 1.0, y, z - 1.0));
						l4 = lerp(u, grad(perm[ab + 1], x, y - 1.0, z - 1.0), grad(perm[bb + 1], x - 1.0, y - 1.0, z - 1.0));
					}
					const double m1 = lerp(t, l1, l2);
					const double m2 = lerp(t, l3, l4);
					out[n++] += lerp(v, m1, m2) * inv;
				}
			}
		}
	}

private:
	int_t perm[512];
	double xCoord, yCoord, zCoord;
};

// NoiseGeneratorSimplex.java
class SimplexNoise
{
public:
	explicit SimplexNoise(Random &rand)
	{
		xo = rand.nextDouble() * 256.0;
		yo = rand.nextDouble() * 256.0;
		zo = rand.nextDouble() * 256.0;
		for (int_t i = 0; i < 256; ++i)
			perm[i] = i;
		for (int_t i = 0; i < 256; ++i)
		{
			const int_t j = rand.nextInt(256 - i) + i;
			const int_t t = perm[i];
			perm[i] = perm[j];
			perm[j] = t;
			perm[i + 256] = perm[i];
		}
	}

	double sample(double x, double z) const // func_151605_a
	{
		const double sqrt3 = std::sqrt(3.0);
		const double f2 = 0.5 * (sqrt3 - 1.0);
		const double s = (x + z) * f2;
		const int_t i = fastFloorSimplex(x + s);
		const int_t j = fastFloorSimplex(z + s);
		const double g2 = (3.0 - sqrt3) / 6.0;
		const double t = static_cast<double>(i + j) * g2;
		const double x0 = x - (static_cast<double>(i) - t);
		const double z0 = z - (static_cast<double>(j) - t);
		return corners(i, j, x0, z0, g2);
	}

	void add(std::vector<double> &out, double x, double z, int_t w, int_t h, double sx, double sz, double amp) const // func_151606_a
	{
		const double sqrt3 = std::sqrt(3.0);
		const double f2 = 0.5 * (sqrt3 - 1.0);
		const double g2 = (3.0 - sqrt3) / 6.0;
		int_t n = 0;
		for (int_t k = 0; k < h; ++k)
		{
			const double zz = (z + static_cast<double>(k)) * sz + yo;
			for (int_t i = 0; i < w; ++i)
			{
				const double xx = (x + static_cast<double>(i)) * sx + xo;
				const double s = (xx + zz) * f2;
				const int_t ii = fastFloorSimplex(xx + s);
				const int_t jj = fastFloorSimplex(zz + s);
				const double t = static_cast<double>(ii + jj) * g2;
				const double x0 = xx - (static_cast<double>(ii) - t);
				const double z0 = zz - (static_cast<double>(jj) - t);
				out[n++] += corners(ii, jj, x0, z0, g2) * amp;
			}
		}
	}

private:
	// The three-corner sum shared by both Java methods, same operation order. Returns
	// 70.0 * (n0 + n1 + n2); add() multiplies by amp after, as Java does.
	double corners(int_t i, int_t j, double x0, double z0, double g2) const
	{
		static const int_t G[12][2] = {{1, 1}, {-1, 1}, {1, -1}, {-1, -1}, {1, 0}, {-1, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {0, 1}, {0, -1}};
		int_t i1, j1;
		if (x0 > z0) { i1 = 1; j1 = 0; }
		else { i1 = 0; j1 = 1; }
		const double x1 = x0 - static_cast<double>(i1) + g2;
		const double z1 = z0 - static_cast<double>(j1) + g2;
		const double x2 = x0 - 1.0 + 2.0 * g2;
		const double z2 = z0 - 1.0 + 2.0 * g2;
		const int_t ii = i & 0xFF;
		const int_t jj = j & 0xFF;
		const int_t gi0 = perm[ii + perm[jj]] % 12;
		const int_t gi1 = perm[ii + i1 + perm[jj + j1]] % 12;
		const int_t gi2 = perm[ii + 1 + perm[jj + 1]] % 12;
		// func_151604_a uses only the first two of the {x, y, z} gradient components.
		auto dot = [&](int_t g, double a, double b) { return static_cast<double>(G[g][0]) * a + static_cast<double>(G[g][1]) * b; };
		double n0, n1, n2;
		double t0 = 0.5 - x0 * x0 - z0 * z0;
		if (t0 < 0.0) n0 = 0.0;
		else { t0 *= t0; n0 = t0 * t0 * dot(gi0, x0, z0); }
		double t1 = 0.5 - x1 * x1 - z1 * z1;
		if (t1 < 0.0) n1 = 0.0;
		else { t1 *= t1; n1 = t1 * t1 * dot(gi1, x1, z1); }
		double t2 = 0.5 - x2 * x2 - z2 * z2;
		if (t2 < 0.0) n2 = 0.0;
		else { t2 *= t2; n2 = t2 * t2 * dot(gi2, x2, z2); }
		return 70.0 * (n0 + n1 + n2);
	}

	int_t perm[512];
	double xo, yo, zo;
};

Octaves::Octaves(Random &rand, int_t octaves)
{
	for (int_t i = 0; i < octaves; ++i)
		layers.push_back(new ImprovedNoise(rand));
}

Octaves::~Octaves()
{
	for (ImprovedNoise *n : layers)
		delete n;
}

// NoiseGeneratorOctaves.generateNoiseOctaves (3D).
void Octaves::generate(std::vector<double> &out, int_t x, int_t y, int_t z, int_t w, int_t h, int_t d,
	double sx, double sy, double sz) const
{
	const std::size_t size = static_cast<std::size_t>(w) * h * d;
	if (out.size() < size)
		out.resize(size);
	std::fill(out.begin(), out.end(), 0.0);
	double f = 1.0;
	for (ImprovedNoise *layer : layers)
	{
		double dx = static_cast<double>(x) * f * sx;
		const double dy = static_cast<double>(y) * f * sy;
		double dz = static_cast<double>(z) * f * sz;
		long_t ix = floorLong(dx);
		long_t iz = floorLong(dz);
		dx -= static_cast<double>(ix);
		dz -= static_cast<double>(iz);
		ix %= 16777216LL;
		iz %= 16777216LL;
		dx += static_cast<double>(ix);
		dz += static_cast<double>(iz);
		layer->populate(out.data(), dx, dy, dz, w, h, d, sx * f, sy * f, sz * f, f);
		f /= 2.0;
	}
}

void Octaves::generate2D(std::vector<double> &out, int_t x, int_t z, int_t w, int_t d, double sx, double sz) const
{
	generate(out, x, 10, z, w, 1, d, sx, 1.0, sz);
}

Perlin::Perlin(Random &rand, int_t octaves)
{
	for (int_t i = 0; i < octaves; ++i)
		layers.push_back(new SimplexNoise(rand));
}

Perlin::~Perlin()
{
	for (SimplexNoise *n : layers)
		delete n;
}

double Perlin::sample(double x, double z) const
{
	double sum = 0.0;
	double f = 1.0;
	for (SimplexNoise *layer : layers)
	{
		sum += layer->sample(x * f, z * f) / f;
		f /= 2.0;
	}
	return sum;
}

// NoiseGeneratorPerlin.func_151600_a: per octave, scale *= a and both frequency and amplitude
// divisor *= b. Java zeroes the array only when it is already big enough, else allocates it.
void Perlin::generate(std::vector<double> &out, double x, double z, int_t w, int_t h,
	double sx, double sz, double a, double b) const
{
	const std::size_t size = static_cast<std::size_t>(w) * h;
	if (out.size() >= size)
		std::fill(out.begin(), out.end(), 0.0);
	else
		out.assign(size, 0.0);
	double f21 = 1.0;
	double f18 = 1.0;
	for (SimplexNoise *layer : layers)
	{
		layer->add(out, x, z, w, h, sx * f18 * f21, sz * f18 * f21, 0.55 / f21);
		f18 *= a;
		f21 *= b;
	}
}

// ChunkProviderGenerate constructor: the noise generators in Java's order, all from one Random.
Generator::Generator(long_t seed)
	: worldSeed(seed), mesaBandNoise(nullptr), bryceNoise(nullptr), bryceHeight(nullptr)
{
	Random rand(seed);
	noiseMain1 = new Octaves(rand, 16);
	noiseMain2 = new Octaves(rand, 16);
	noiseSelect = new Octaves(rand, 8);
	stoneNoiseGen = new Perlin(rand, 4);
	noiseGen5 = new Octaves(rand, 10);
	noiseGen6 = new Octaves(rand, 16);
	mobSpawner = new Octaves(rand, 8);
	for (int_t i = -2; i <= 2; ++i)
		for (int_t j = -2; j <= 2; ++j)
		{
			// MathHelper.sqrt_float: (float)Math.sqrt((double)f).
			const float r = static_cast<float>(std::sqrt(static_cast<double>(rf(static_cast<float>(i * i + j * j) + 0.2f))));
			parabolicField[i + 2 + (j + 2) * 5] = 10.0f / r;
		}

	// BiomeGenMesa.func_150619_a(world seed): the clay bands.
	Random bandRand(seed);
	mesaBandNoise = new Perlin(bandRand, 1);
	std::memset(mesaBands, 16, sizeof(mesaBands));
	for (int_t i = 0; i < 64; ++i)
	{
		i += bandRand.nextInt(5) + 1;
		if (i < 64)
			mesaBands[i] = 1;
	}
	auto stripes = [&](int_t countBase, int_t lenBound, int_t lenBase, byte_t color) {
		const int_t count = bandRand.nextInt(4) + countBase;
		for (int_t n = 0; n < count; ++n)
		{
			const int_t len = bandRand.nextInt(lenBound) + lenBase;
			const int_t at = bandRand.nextInt(64);
			for (int_t k = 0; at + k < 64 && k < len; ++k)
				mesaBands[at + k] = color;
		}
	};
	stripes(2, 3, 1, 4);
	stripes(2, 3, 2, 12);
	stripes(2, 3, 1, 14);
	const int_t whites = bandRand.nextInt(3) + 3;
	int_t at = 0;
	for (int_t n = 0; n < whites; ++n)
	{
		at += bandRand.nextInt(16) + 4;
		for (int_t k = 0; at + k < 64 && k < 1; ++k)
		{
			mesaBands[at + k] = 0;
			if (at + k > 1 && bandRand.nextBoolean())
				mesaBands[at + k - 1] = 8;
			if (at + k < 63 && bandRand.nextBoolean())
				mesaBands[at + k + 1] = 8;
		}
	}

	// BiomeGenMesa.genTerrainBlocks seeds the Bryce noise with Random(field_150622_aD) *before*
	// storing the world seed in that field, so in a fresh game it is Random(0) for every seed
	// (a later world in the same Java session would get the previous world's seed). We use the
	// fresh-game value, which is also what a dedicated server gives.
	for (int_t id = 0; id < 256; ++id)
	{
		const Biome1710::Info *info = Biome1710::get(id);
		instanceTop[id] = info != nullptr ? info->topBlock : GRASS;
	}
	carveBiomes = nullptr;

	Random bryceRand(0);
	bryceNoise = new Perlin(bryceRand, 4);
	bryceHeight = new Perlin(bryceRand, 1);
}

Generator::~Generator()
{
	delete noiseMain1;
	delete noiseMain2;
	delete noiseSelect;
	delete stoneNoiseGen;
	delete noiseGen5;
	delete noiseGen6;
	delete mobSpawner;
	delete mesaBandNoise;
	delete bryceNoise;
	delete bryceHeight;
}

// ChunkProviderGenerate.func_147423_a (ChunkProviderGenerate.java:186-276) for y levels 0..16.
void Generator::densityField(int_t x, int_t z, const int_t *biomes)
{
	constexpr int_t LEVELS = 17; // Java 33
	noiseGen6->generate2D(depthNoise, x, z, 5, 5, 200.0, 200.0);
	noiseSelect->generate(selectNoise, x, 0, z, 5, LEVELS, 5, 8.555150000000001, 4.277575000000001, 8.555150000000001);
	noiseMain1->generate(main1Noise, x, 0, z, 5, LEVELS, 5, 684.412, 684.412, 684.412);
	noiseMain2->generate(main2Noise, x, 0, z, 5, LEVELS, 5, 684.412, 684.412, 684.412);
	if (field.size() < static_cast<std::size_t>(5 * 5 * LEVELS))
		field.resize(5 * 5 * LEVELS);

	int_t n3 = 0;
	int_t n2 = 0;
	for (int_t i = 0; i < 5; ++i)
		for (int_t k = 0; k < 5; ++k)
		{
			float variation = 0.0f;
			float root = 0.0f;
			float total = 0.0f;
			const Biome1710::Info *center = Biome1710::get(biomes[i + 2 + (k + 2) * 10]);
			for (int_t di = -2; di <= 2; ++di)
				for (int_t dk = -2; dk <= 2; ++dk)
				{
					const Biome1710::Info *b = Biome1710::get(biomes[i + di + 2 + (k + dk + 2) * 10]);
					const float minH = b->minHeight;
					const float maxH = b->maxHeight;
					float weight = rf(parabolicField[di + 2 + (dk + 2) * 5] / rf(minH + 2.0f));
					if (b->minHeight > center->minHeight)
						weight = rf(weight / 2.0f);
					variation = rf(variation + rf(maxH * weight));
					root = rf(root + rf(minH * weight));
					total = rf(total + weight);
				}
			variation = rf(variation / total);
			root = rf(root / total);
			variation = rf(rf(variation * 0.9f) + 0.1f);
			root = rf(rf(rf(root * 4.0f) - 1.0f) / 8.0f);
			double depth = depthNoise[n2] / 8000.0;
			if (depth < 0.0)
				depth = -depth * 0.3;
			depth = depth * 3.0 - 2.0;
			if (depth < 0.0)
			{
				depth /= 2.0;
				if (depth < -1.0)
					depth = -1.0;
				depth /= 1.4;
				depth /= 2.0;
			}
			else
			{
				if (depth > 1.0)
					depth = 1.0;
				depth /= 8.0;
			}
			++n2;
			double r = static_cast<double>(root);
			const double v = static_cast<double>(variation);
			r += depth * 0.2;
			r = r * 8.5 / 8.0;
			const double base = 8.5 + r * 4.0;
			for (int_t y = 0; y < LEVELS; ++y)
			{
				double falloff = (static_cast<double>(y) - base) * 12.0 * 128.0 / 256.0 / v;
				if (falloff < 0.0)
					falloff *= 4.0;
				const double a = main1Noise[n3] / 512.0;
				const double b = main2Noise[n3] / 512.0;
				const double t = (selectNoise[n3] / 10.0 + 1.0) / 2.0;
				// Java fades levels > 29 towards -10; they are above the 17 we compute.
				field[n3] = denormalizeClamp(a, b, t) - falloff;
				++n3;
			}
		}
}

// ChunkProviderGenerate.func_147424_a (ChunkProviderGenerate.java:76-139), 16 cells of 8 instead of 32.
void Generator::generateTerrain(int_t chunkX, int_t chunkZ, const int_t *biomes10x10, byte_t *blocks)
{
	constexpr int_t LEVELS = 17;
	constexpr int_t SEA = 63;
	densityField(chunkX * 4, chunkZ * 4, biomes10x10);
	for (int_t cx = 0; cx < 4; ++cx)
	{
		const int_t i0 = cx * 5;
		const int_t i1 = (cx + 1) * 5;
		for (int_t cz = 0; cz < 4; ++cz)
		{
			const int_t c00 = (i0 + cz) * LEVELS;
			const int_t c01 = (i0 + cz + 1) * LEVELS;
			const int_t c10 = (i1 + cz) * LEVELS;
			const int_t c11 = (i1 + cz + 1) * LEVELS;
			for (int_t cy = 0; cy < LEVELS - 1; ++cy)
			{
				const double step = 0.125;
				double d00 = field[c00 + cy];
				double d01 = field[c01 + cy];
				double d10 = field[c10 + cy];
				double d11 = field[c11 + cy];
				const double s00 = (field[c00 + cy + 1] - d00) * step;
				const double s01 = (field[c01 + cy + 1] - d01) * step;
				const double s10 = (field[c10 + cy + 1] - d10) * step;
				const double s11 = (field[c11 + cy + 1] - d11) * step;
				for (int_t sy = 0; sy < 8; ++sy)
				{
					const double hstep = 0.25;
					double left = d00;
					double right = d01;
					const double leftStep = (d10 - d00) * hstep;
					const double rightStep = (d11 - d01) * hstep;
					for (int_t sx = 0; sx < 4; ++sx)
					{
						int_t index = ((sx + cx * 4) << 11) | ((cz * 4) << 7) | (cy * 8 + sy);
						index -= HEIGHT;
						const double dstep = 0.25;
						const double dz = (right - left) * dstep;
						double density = left - dz;
						for (int_t szi = 0; szi < 4; ++szi)
						{
							index += HEIGHT;
							if ((density += dz) > 0.0)
								blocks[index] = static_cast<byte_t>(STONE);
							else if (cy * 8 + sy < SEA)
								blocks[index] = static_cast<byte_t>(WATER);
							else
								blocks[index] = static_cast<byte_t>(AIR);
						}
						left += leftStep;
						right += rightStep;
					}
					d00 += s00;
					d01 += s01;
					d10 += s10;
					d11 += s11;
				}
			}
		}
	}
}

// ChunkProviderGenerate.replaceBlocksForBiome (ChunkProviderGenerate.java:141-150). Java reads the
// biome and the stone noise as [var9 + var8 * 16] but passes world x = cx*16+var8, z = cz*16+var9,
// and genBiomeTerrain writes column (x = var9, z = var8): the transposes cancel for blocks and
// biome, and only the coordinates handed to the biome (temperature, Mesa noise) are swapped.
void Generator::replaceBlocksForBiome(int_t chunkX, int_t chunkZ, Random &rand, const int_t *biomes,
	byte_t *blocks, byte_t *metadata)
{
	stoneNoiseGen->generate(stoneNoise, static_cast<double>(chunkX * 16), static_cast<double>(chunkZ * 16),
		16, 16, 0.0625, 0.0625, 1.0);
	for (int_t a = 0; a < 16; ++a)
		for (int_t b = 0; b < 16; ++b)
		{
			int_t biome = biomes[b + a * 16];
			const double noise = stoneNoise[b + a * 16];
			const int_t x = chunkX * 16 + a;
			const int_t z = chunkZ * 16 + b;
			const Biome1710::Info *info = Biome1710::get(biome);
			const char *cls = info->instanceClass;

			if (std::strcmp(cls, "BiomeGenSavanna$Mutated") == 0)
			{
				// BiomeGenSavanna$Mutated.genTerrainBlocks
				int_t top = GRASS, topMeta = 0, filler = DIRT;
				if (noise > 1.75) { top = STONE; filler = STONE; }
				else if (noise > -0.5) { top = DIRT; topMeta = 1; }
				instanceTop[biome] = top;
				genBiomeTerrain(biome, rand, blocks, metadata, x, z, noise, top, topMeta, filler);
				continue;
			}
			// BiomeGenMutated.genTerrainBlocks hands over to the base biome object.
			if (info->base >= 0)
			{
				biome = info->base;
				info = Biome1710::get(biome);
				cls = info->instanceClass;
			}
			if (std::strcmp(cls, "BiomeGenMesa") == 0)
			{
				genMesaTerrain(biome, rand, blocks, metadata, x, z, noise);
				continue;
			}
			int_t top = info->topBlock, topMeta = info->topMeta, filler = info->fillerBlock;
			if (std::strcmp(cls, "BiomeGenHills") == 0)
			{
				// BiomeGenHills: field_150638_aH is 0 for Extreme Hills, 1 for the edge and the plus
				// (constructor flag), 2 for the M variants (mutateHills).
				const int_t mode = biome >= 128 ? 2 : (biome == Biome1710::EXTREME_HILLS ? 0 : 1);
				top = GRASS; topMeta = 0; filler = DIRT;
				if ((noise < -1.0 || noise > 2.0) && mode == 2) { top = GRAVEL; filler = GRAVEL; }
				else if (noise > 1.0 && mode != 1) { top = STONE; filler = STONE; }
				instanceTop[biome] = top;
			}
			else if (std::strcmp(cls, "BiomeGenTaiga") == 0)
			{
				// BiomeGenTaiga: field_150644_aH 1 (Mega Taiga) and 2 (Mega Spruce Taiga) get podzol.
				const bool mega = biome == Biome1710::MEGA_TAIGA || biome == Biome1710::MEGA_TAIGA_HILLS ||
					biome == 160 || biome == 161;
				if (mega)
				{
					top = GRASS; topMeta = 0; filler = DIRT;
					if (noise > 1.75) { top = DIRT; topMeta = 1; }
					else if (noise > -0.95) { top = DIRT; topMeta = 2; }
					instanceTop[Biome1710::chunkBiomeId(biome)] = top;
				}
			}
			// BiomeGenSwamp.genTerrainBlocks: its water patches never fire in 1.7.10 (the scan breaks
			// at the first null = air block at y 255), and the plant noise uses no Random: nothing to do.
			genBiomeTerrain(biome, rand, blocks, metadata, x, z, noise, top, topMeta, filler);
		}
}

// BiomeGenBase.genBiomeTerrain (BiomeGenBase.java:434-497).
void Generator::genBiomeTerrain(int_t biome, Random &rand, byte_t *blocks, byte_t *metadata, int_t x, int_t z,
	double noise, int_t topBlock, int_t topMetaValue, int_t fillerBlock)
{
	constexpr int_t SEA = 63;
	int_t top = topBlock;
	int_t topMeta = topMetaValue & 0xFF;
	int_t filler = fillerBlock;
	int_t run = -1;
	const int_t depth = static_cast<int_t>(noise / 3.0 + 3.0 + rand.nextDouble() * 0.25);
	const int_t lx = x & 15;
	const int_t lz = z & 15;
	// Java walks y 255..128 too: all air in the 128-high buffer, but each step draws the bedrock
	// nextInt(5), so draw them to keep the chunk Random in step.
	for (int_t y = 255; y >= HEIGHT; --y)
		rand.nextInt(5);
	for (int_t y = HEIGHT - 1; y >= 0; --y)
	{
		const int_t idx = (lz * 16 + lx) * HEIGHT + y;
		if (y <= 0 + rand.nextInt(5))
		{
			blocks[idx] = static_cast<byte_t>(BEDROCK);
			continue;
		}
		const int_t block = blocks[idx] & 0xFF; // ids above 127 are stored wrapped in the signed buffer
		if (block == AIR)
			run = -1;
		else if (block == STONE)
		{
			if (run == -1)
			{
				if (depth <= 0)
				{
					top = AIR;
					topMeta = 0;
					filler = STONE;
				}
				else if (y >= 59 && y <= 64)
				{
					top = topBlock;
					topMeta = topMetaValue & 0xFF;
					filler = fillerBlock;
				}
				if (y < SEA && top == AIR)
				{
					// getFloatTemperature(x, y, z) is the plain temperature at y <= 64.
					if (Biome1710::get(biome)->temperature < 0.15f)
					{
						top = ICE;
						topMeta = 0;
					}
					else
					{
						top = WATER;
						topMeta = 0;
					}
				}
				run = depth;
				if (y >= 62)
				{
					blocks[idx] = static_cast<byte_t>(top);
					metadata[idx] = static_cast<byte_t>(topMeta);
				}
				else if (y < 56 - depth)
				{
					top = AIR;
					filler = STONE;
					blocks[idx] = static_cast<byte_t>(GRAVEL);
				}
				else
					blocks[idx] = static_cast<byte_t>(filler);
			}
			else if (run > 0)
			{
				--run;
				blocks[idx] = static_cast<byte_t>(filler);
				if (run == 0 && filler == SAND)
				{
					run = rand.nextInt(4) + std::max(0, y - 63);
					filler = SANDSTONE;
				}
			}
		}
	}
}

// BiomeGenMesa.func_150618_d: Java samples the band noise at (x, x), not (x, z).
byte_t Generator::mesaBand(int_t x, int_t y, int_t) const
{
	const double v = mesaBandNoise->sample(static_cast<double>(x) * 1.0 / 512.0, static_cast<double>(x) * 1.0 / 512.0) * 2.0;
	const int_t shift = static_cast<int_t>(std::floor(v + 0.5)); // Math.round
	return mesaBands[(y + shift + 64) % 64];
}

// BiomeGenMesa.genTerrainBlocks.
void Generator::genMesaTerrain(int_t biome, Random &rand, byte_t *blocks, byte_t *metadata, int_t x, int_t z,
	double noise)
{
	// Constructor flags: field_150626_aH (Bryce) only on 165; field_150620_aI (trees, "F") on 38, 166.
	const bool bryce = biome == 165;
	const bool forest = biome == Biome1710::MESA_PLATEAU_F || biome == 166;
	const Biome1710::Info *info = Biome1710::get(biome);

	double spike = 0.0;
	if (bryce)
	{
		const int_t sx = (x & -16) + (z & 15);
		const int_t sz = (z & -16) + (x & 15);
		const double a = std::min(std::fabs(noise), bryceNoise->sample(static_cast<double>(sx) * 0.25, static_cast<double>(sz) * 0.25));
		if (a > 0.0)
		{
			const double scale = 0.001953125;
			const double h = std::fabs(bryceHeight->sample(static_cast<double>(sx) * scale, static_cast<double>(sz) * scale));
			spike = a * a * 2.5;
			const double cap = std::ceil(h * 50.0) + 14.0;
			if (spike > cap)
				spike = cap;
			spike += 64.0;
		}
	}

	const int_t lx = x & 15;
	const int_t lz = z & 15;
	int_t topState = STAINED_CLAY; // var14: only tested, never written
	int_t filler = info->fillerBlock;
	const int_t depth = static_cast<int_t>(noise / 3.0 + 3.0 + rand.nextDouble() * 0.25);
	const bool cosPositive = StrictMathCompat::cos(noise / 3.0 * 3.141592653589793) > 0.0;
	int_t run = -1;
	bool sandTop = false;
	const int_t spikeTop = static_cast<int_t>(spike);

	for (int_t y = 255; y >= 0; --y)
	{
		if (y >= HEIGHT)
		{
			// Air above the buffer; (int)spike <= 128, so the stone fill cannot reach here.
			rand.nextInt(5);
			run = -1;
			continue;
		}
		const int_t idx = (lz * 16 + lx) * HEIGHT + y;
		if ((blocks[idx] & 0xFF) == AIR && y < spikeTop)
			blocks[idx] = static_cast<byte_t>(STONE);
		if (y <= 0 + rand.nextInt(5))
		{
			blocks[idx] = static_cast<byte_t>(BEDROCK);
			continue;
		}
		const int_t block = blocks[idx] & 0xFF; // ids above 127 are stored wrapped in the signed buffer
		if (block == AIR)
			run = -1;
		else if (block == STONE)
		{
			if (run == -1)
			{
				sandTop = false;
				if (depth <= 0)
				{
					topState = AIR;
					filler = STONE;
				}
				else if (y >= 59 && y <= 64)
				{
					topState = STAINED_CLAY;
					filler = info->fillerBlock;
				}
				if (y < 63 && topState == AIR)
					topState = WATER;
				run = depth + std::max(0, y - 63);
				if (y >= 62)
				{
					if (forest && y > 86 + depth * 2)
					{
						if (cosPositive)
						{
							blocks[idx] = static_cast<byte_t>(DIRT);
							metadata[idx] = 1;
						}
						else
							blocks[idx] = static_cast<byte_t>(GRASS);
					}
					else if (y > 66 + depth)
					{
						byte_t color = 16;
						if (y < 64 || y > 127)
							color = 1;
						else if (!cosPositive)
							color = mesaBand(x, y, z);
						if (color < 16)
						{
							blocks[idx] = static_cast<byte_t>(STAINED_CLAY);
							metadata[idx] = color;
						}
						else
							blocks[idx] = static_cast<byte_t>(HARDENED_CLAY);
					}
					else
					{
						blocks[idx] = static_cast<byte_t>(info->topBlock);
						metadata[idx] = static_cast<byte_t>(info->topMeta);
						sandTop = true;
					}
				}
				else
				{
					blocks[idx] = static_cast<byte_t>(filler);
					if (filler == STAINED_CLAY)
						metadata[idx] = 1;
				}
			}
			else if (run > 0)
			{
				--run;
				if (sandTop)
				{
					blocks[idx] = static_cast<byte_t>(STAINED_CLAY);
					metadata[idx] = 1;
				}
				else
				{
					const byte_t color = mesaBand(x, y, z);
					if (color < 16)
					{
						blocks[idx] = static_cast<byte_t>(STAINED_CLAY);
						metadata[idx] = color;
					}
					else
						blocks[idx] = static_cast<byte_t>(HARDENED_CLAY);
				}
			}
		}
	}
	(void)topState;
}

// ---- Carvers: MapGenBase / MapGenCaves / MapGenRavine (1.7.10) ----------------------------------
// The buffer is 128 high where Java's is 256. Java clips the carving box at y 248; everything it
// would read at y >= 128 is air here (only the tall columns, already cut, have blocks there), so
// those reads count as air, but the scan bookkeeping that Java runs for them is kept so the
// water test looks at the same blocks.

namespace
{
inline int_t floorInt(double v) // MathHelper.floor_double
{
	const int_t i = static_cast<int_t>(v);
	return v < static_cast<double>(i) ? i - 1 : i;
}

inline long_t mulWrap(long_t a, long_t b) // Java long multiply (wraps)
{
	return static_cast<long_t>(static_cast<unsigned long long>(a) * static_cast<unsigned long long>(b));
}

constexpr float PI_F = 3.14159265358979323846f; // (float) Math.PI
}

void Generator::carve(int_t chunkX, int_t chunkZ, const int_t *biomes16x16, byte_t *blocks)
{
	int_t cursor = 0;
	carveRange(chunkX, chunkZ, biomes16x16, blocks, cursor, 0);
}

// MapGenBase.generate, once for MapGenCaves and once for MapGenRavine (provideChunk order), as one
// sweep of 2 x 17 x 17 source columns that can stop after any column: each column reseeds the
// Random from (column, world seed) alone, so slicing never changes a block.
bool Generator::carveRange(int_t chunkX, int_t chunkZ, const int_t *biomes16x16, byte_t *blocks,
	int_t &cursor, int_t budget)
{
	constexpr int_t RANGE = 8;
	constexpr int_t SIDE = RANGE * 2 + 1;
	constexpr int_t PER_PASS = SIDE * SIDE;
	carveBiomes = biomes16x16;
	Random rand(worldSeed);
	const long_t a = rand.nextLong();
	const long_t b = rand.nextLong();
	int_t done = 0;
	while (cursor < 2 * PER_PASS)
	{
		if (budget > 0 && done >= budget)
		{
			carveBiomes = nullptr;
			return false;
		}
		const int_t pass = cursor / PER_PASS;
		const int_t column = cursor % PER_PASS;
		// Java loops x outer, z inner.
		const int_t sx = chunkX - RANGE + column / SIDE;
		const int_t sz = chunkZ - RANGE + column % SIDE;
		rand.setSeed(mulWrap(static_cast<long_t>(sx), a) ^ mulWrap(static_cast<long_t>(sz), b) ^ worldSeed);
		if (pass == 0)
			caveSource(rand, sx, sz, chunkX, chunkZ, blocks);
		else
			ravineSource(rand, sx, sz, chunkX, chunkZ, blocks);
		++cursor;
		++done;
	}
	carveBiomes = nullptr;
	return true;
}

// MapGenCaves.func_151538_a. Java evaluates nested calls inside out and arguments left to
// right; every draw below is its own statement to keep that order in C++.
void Generator::caveSource(Random &rand, int_t srcX, int_t srcZ, int_t chunkX, int_t chunkZ, byte_t *blocks)
{
	const int_t r1 = rand.nextInt(15) + 1;
	const int_t r2 = rand.nextInt(r1) + 1;
	int_t count = rand.nextInt(r2);
	if (rand.nextInt(7) != 0)
		count = 0;
	for (int_t n = 0; n < count; ++n)
	{
		const double x = static_cast<double>(srcX * 16 + rand.nextInt(16));
		const int_t yb = rand.nextInt(120) + 8;
		const double y = static_cast<double>(rand.nextInt(yb));
		const double z = static_cast<double>(srcZ * 16 + rand.nextInt(16));
		int_t tunnels = 1;
		if (rand.nextInt(4) == 0)
		{
			// func_151542_a: a large room, width 1 + nextFloat * 6.
			const long_t seed = rand.nextLong();
			const float width = rf(1.0f + rf(rand.nextFloat() * 6.0f));
			caveNode(seed, chunkX, chunkZ, blocks, x, y, z, width, 0.0f, 0.0f, -1, -1, 0.5);
			tunnels += rand.nextInt(4);
		}
		for (int_t t = 0; t < tunnels; ++t)
		{
			const float yaw = rf(rf(rand.nextFloat() * PI_F) * 2.0f);
			const float pitch = rf(rf(rf(rand.nextFloat() - 0.5f) * 2.0f) / 8.0f);
			const float w1 = rf(rand.nextFloat() * 2.0f);
			float width = rf(w1 + rand.nextFloat());
			if (rand.nextInt(10) == 0)
			{
				const float f1 = rand.nextFloat();
				const float f2 = rand.nextFloat();
				width = rf(width * rf(rf(rf(f1 * f2) * 3.0f) + 1.0f));
			}
			const long_t seed = rand.nextLong();
			caveNode(seed, chunkX, chunkZ, blocks, x, y, z, width, yaw, pitch, 0, 0, 1.0);
		}
	}
}

// MapGenCaves.func_151541_a.
void Generator::caveNode(long_t seed, int_t chunkX, int_t chunkZ, byte_t *blocks, double x, double y, double z,
	float width, float yaw, float pitch, int_t step, int_t steps, double vscale)
{
	const double cx = static_cast<double>(chunkX * 16 + 8);
	const double cz = static_cast<double>(chunkZ * 16 + 8);
	float yawDelta = 0.0f;
	float pitchDelta = 0.0f;
	Random rand(seed);
	if (steps <= 0)
	{
		const int_t span = 8 * 16 - 16;
		steps = span - rand.nextInt(span / 4);
	}
	bool room = false;
	if (step == -1)
	{
		step = steps / 2;
		room = true;
	}
	const int_t branchAt = rand.nextInt(steps / 2) + steps / 4;
	for (const bool steep = rand.nextInt(6) == 0; step < steps; ++step)
	{
		const float angle = rf(rf(static_cast<float>(step) * PI_F) / static_cast<float>(steps));
		const double hr = 1.5 + static_cast<double>(rf(rf(MathHelper::sin(angle) * width) * 1.0f));
		const double vr = hr * vscale;
		const float pc = MathHelper::cos(pitch);
		const float ps = MathHelper::sin(pitch);
		x += static_cast<double>(rf(MathHelper::cos(yaw) * pc));
		y += static_cast<double>(ps);
		z += static_cast<double>(rf(MathHelper::sin(yaw) * pc));
		if (steep)
			pitch = rf(pitch * 0.92f);
		else
			pitch = rf(pitch * 0.7f);
		pitch = rf(pitch + rf(pitchDelta * 0.1f));
		yaw = rf(yaw + rf(yawDelta * 0.1f));
		pitchDelta = rf(pitchDelta * 0.9f);
		yawDelta = rf(yawDelta * 0.75f);
		{
			const float a = rand.nextFloat();
			const float b = rand.nextFloat();
			const float c = rand.nextFloat();
			pitchDelta = rf(pitchDelta + rf(rf(rf(a - b) * c) * 2.0f));
		}
		{
			const float a = rand.nextFloat();
			const float b = rand.nextFloat();
			const float c = rand.nextFloat();
			yawDelta = rf(yawDelta + rf(rf(rf(a - b) * c) * 4.0f));
		}
		if (!room && step == branchAt && width > 1.0f && steps > 0)
		{
			const long_t s1 = rand.nextLong();
			const float w1 = rf(rf(rand.nextFloat() * 0.5f) + 0.5f);
			caveNode(s1, chunkX, chunkZ, blocks, x, y, z, w1, rf(yaw - PI_F / 2.0f), rf(pitch / 3.0f), step, steps, 1.0);
			const long_t s2 = rand.nextLong();
			const float w2 = rf(rf(rand.nextFloat() * 0.5f) + 0.5f);
			caveNode(s2, chunkX, chunkZ, blocks, x, y, z, w2, rf(yaw + PI_F / 2.0f), rf(pitch / 3.0f), step, steps, 1.0);
			return;
		}
		if (room || rand.nextInt(4) != 0)
		{
			const double dx = x - cx;
			const double dz = z - cz;
			const double left = static_cast<double>(steps - step);
			const double reach = static_cast<double>(rf(rf(width + 2.0f) + 16.0f));
			if (dx * dx + dz * dz - left * left > reach * reach)
				return;
			if (!(x < cx - 16.0 - hr * 2.0) && !(z < cz - 16.0 - hr * 2.0) && !(x > cx + 16.0 + hr * 2.0) && !(z > cz + 16.0 + hr * 2.0))
			{
				const bool carved = carveStep(chunkX, chunkZ, blocks, x, y, z, hr, vr, false, nullptr);
				if (carved && room)
					break;
			}
		}
	}
}

// MapGenRavine.func_151538_a.
void Generator::ravineSource(Random &rand, int_t srcX, int_t srcZ, int_t chunkX, int_t chunkZ, byte_t *blocks)
{
	if (rand.nextInt(50) != 0)
		return;
	const double x = static_cast<double>(srcX * 16 + rand.nextInt(16));
	const int_t yb = rand.nextInt(40) + 8;
	const double y = static_cast<double>(rand.nextInt(yb) + 20);
	const double z = static_cast<double>(srcZ * 16 + rand.nextInt(16));
	const float yaw = rf(rf(rand.nextFloat() * PI_F) * 2.0f);
	const float pitch = rf(rf(rf(rand.nextFloat() - 0.5f) * 2.0f) / 8.0f);
	const float w1 = rf(rand.nextFloat() * 2.0f);
	const float width = rf(rf(w1 + rand.nextFloat()) * 2.0f);
	const long_t seed = rand.nextLong();
	ravineNode(seed, chunkX, chunkZ, blocks, x, y, z, width, yaw, pitch, 0, 0, 3.0);
}

// MapGenRavine.func_151540_a.
void Generator::ravineNode(long_t seed, int_t chunkX, int_t chunkZ, byte_t *blocks, double x, double y, double z,
	float width, float yaw, float pitch, int_t step, int_t steps, double vscale)
{
	Random rand(seed);
	const double cx = static_cast<double>(chunkX * 16 + 8);
	const double cz = static_cast<double>(chunkZ * 16 + 8);
	float yawDelta = 0.0f;
	float pitchDelta = 0.0f;
	if (steps <= 0)
	{
		const int_t span = 8 * 16 - 16;
		steps = span - rand.nextInt(span / 4);
	}
	bool room = false;
	if (step == -1)
	{
		step = steps / 2;
		room = true;
	}
	float wall[256]; // field_75046_d (1024 in Java, only 256 used)
	float f = 1.0f;
	for (int_t i = 0; i < 256; ++i)
	{
		if (i == 0 || rand.nextInt(3) == 0)
		{
			const float a = rand.nextFloat();
			const float b = rand.nextFloat();
			f = rf(1.0f + rf(rf(a * b) * 1.0f));
		}
		wall[i] = rf(f * f);
	}
	for (; step < steps; ++step)
	{
		const float angle = rf(rf(static_cast<float>(step) * PI_F) / static_cast<float>(steps));
		double hr = 1.5 + static_cast<double>(rf(rf(MathHelper::sin(angle) * width) * 1.0f));
		double vr = hr * vscale;
		hr *= static_cast<double>(rand.nextFloat()) * 0.25 + 0.75;
		vr *= static_cast<double>(rand.nextFloat()) * 0.25 + 0.75;
		const float pc = MathHelper::cos(pitch);
		const float ps = MathHelper::sin(pitch);
		x += static_cast<double>(rf(MathHelper::cos(yaw) * pc));
		y += static_cast<double>(ps);
		z += static_cast<double>(rf(MathHelper::sin(yaw) * pc));
		pitch = rf(pitch * 0.7f);
		pitch = rf(pitch + rf(pitchDelta * 0.05f));
		yaw = rf(yaw + rf(yawDelta * 0.05f));
		pitchDelta = rf(pitchDelta * 0.8f);
		yawDelta = rf(yawDelta * 0.5f);
		{
			const float a = rand.nextFloat();
			const float b = rand.nextFloat();
			const float c = rand.nextFloat();
			pitchDelta = rf(pitchDelta + rf(rf(rf(a - b) * c) * 2.0f));
		}
		{
			const float a = rand.nextFloat();
			const float b = rand.nextFloat();
			const float c = rand.nextFloat();
			yawDelta = rf(yawDelta + rf(rf(rf(a - b) * c) * 4.0f));
		}
		if (room || rand.nextInt(4) != 0)
		{
			const double dx = x - cx;
			const double dz = z - cz;
			const double left = static_cast<double>(steps - step);
			const double reach = static_cast<double>(rf(rf(width + 2.0f) + 16.0f));
			if (dx * dx + dz * dz - left * left > reach * reach)
				return;
			if (!(x < cx - 16.0 - hr * 2.0) && !(z < cz - 16.0 - hr * 2.0) && !(x > cx + 16.0 + hr * 2.0) && !(z > cz + 16.0 + hr * 2.0))
			{
				const bool carved = carveStep(chunkX, chunkZ, blocks, x, y, z, hr, vr, true, wall);
				if (carved && room)
					break;
			}
		}
	}
}

// The body both carvers share (MapGenCaves.java:110-175, MapGenRavine.java:105-170). Returns false
// when the box touches water and nothing was carved.
bool Generator::carveStep(int_t chunkX, int_t chunkZ, byte_t *blocks, double x, double y, double z, double hr, double vr,
	bool ravine, const float *wall)
{
	int_t x0 = floorInt(x - hr) - chunkX * 16 - 1;
	int_t x1 = floorInt(x + hr) - chunkX * 16 + 1;
	int_t y0 = floorInt(y - vr) - 1;
	int_t y1 = floorInt(y + vr) + 1;
	int_t z0 = floorInt(z - hr) - chunkZ * 16 - 1;
	int_t z1 = floorInt(z + hr) - chunkZ * 16 + 1;
	if (x0 < 0) x0 = 0;
	if (x1 > 16) x1 = 16;
	if (y0 < 1) y0 = 1;
	if (y1 > 248) y1 = 248;
	if (z0 < 0) z0 = 0;
	if (z1 > 16) z1 = 16;

	auto at = [&](int_t lx, int_t lz, int_t yy) -> int_t {
		return yy < HEIGHT ? (blocks[(lx * 16 + lz) * HEIGHT + yy] & 0xFF) : AIR;
	};

	bool water = false;
	for (int_t lx = x0; !water && lx < x1; ++lx)
		for (int_t lz = z0; !water && lz < z1; ++lz)
			for (int_t yy = y1 + 1; !water && yy >= y0 - 1; --yy)
			{
				if (yy >= 0 && yy < 256)
				{
					const int_t b = at(lx, lz, yy);
					if (b == 8 || b == WATER) // flowing_water, water
						water = true;
					// Interior columns: only the top and the bottom of the box are looked at.
					if (yy != y0 - 1 && lx != x0 && lx != x1 - 1 && lz != z0 && lz != z1 - 1)
						yy = y0;
				}
			}
	if (water)
		return false;

	for (int_t lx = x0; lx < x1; ++lx)
	{
		const double ex = (static_cast<double>(lx + chunkX * 16) + 0.5 - x) / hr;
		for (int_t lz = z0; lz < z1; ++lz)
		{
			const double ez = (static_cast<double>(lz + chunkZ * 16) + 0.5 - z) / hr;
			bool grass = false;
			if (ex * ex + ez * ez < 1.0)
			{
				// Java's index starts at y1 and steps down with the test height yy, so the block
				// changed is always the one at yy + 1 (vanilla off-by-one, kept).
				for (int_t yy = y1 - 1; yy >= y0; --yy)
				{
					const double ey = (static_cast<double>(yy) + 0.5 - y) / vr;
					const bool inside = ravine
						? (ex * ex + ez * ez) * static_cast<double>(wall[yy]) + ey * ey / 6.0 < 1.0
						: ey > -0.7 && ex * ex + ey * ey + ez * ez < 1.0;
					const int_t by = yy + 1;
					if (inside && by < HEIGHT)
					{
						const int_t idx = (lx * 16 + lz) * HEIGHT + by;
						const int_t b = blocks[idx] & 0xFF;
						if (b == GRASS)
							grass = true;
						if (b == STONE || b == DIRT || b == GRASS)
						{
							if (yy < 10)
								blocks[idx] = static_cast<byte_t>(ravine ? 10 : 11); // flowing_lava : lava
							else
							{
								blocks[idx] = static_cast<byte_t>(AIR);
								if (grass && (blocks[idx - 1] & 0xFF) == DIRT)
								{
									// world.getBiomeGenForCoords(x, z).topBlock, inside this chunk.
									const int_t biome = carveBiomes[lz * 16 + lx];
									blocks[idx - 1] = static_cast<byte_t>(instanceTop[Biome1710::chunkBiomeId(biome)]);
								}
							}
						}
					}
				}
			}
		}
	}
	return true;
}
}
