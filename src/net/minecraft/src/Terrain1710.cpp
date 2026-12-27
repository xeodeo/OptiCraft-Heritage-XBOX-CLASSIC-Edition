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
#include <cstdint>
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

// The 16 gradients of NoiseGeneratorImproved each have exactly two non-zero components, both +-1,
// so Java's GX*x + GY*y + GZ*z is the sum of two signed coordinates: multiplying by +-1 is exact
// and adding the +-0 of the third term changes nothing (at most the sign of a zero, which the sums
// that follow absorb). GradTable names those two entries of the coordinate table below for each of
// the 8 cell corners: two loads and one addition instead of three multiplies and two additions.
//   coordinate table: x, -x, x-1, -(x-1), then the same four for y and for z
namespace
{
struct GradTable
{
	unsigned char a[8][16]; // [corner: bit 0 = x+1, bit 1 = y+1, bit 2 = z+1][hash & 15]
	unsigned char b[8][16];
	GradTable()
	{
		static const signed char GX[16] = {1, -1, 1, -1, 1, -1, 1, -1, 0, 0, 0, 0, 1, 0, -1, 0};
		static const signed char GY[16] = {1, 1, -1, -1, 0, 0, 0, 0, 1, -1, 1, -1, 1, -1, 1, -1};
		static const signed char GZ[16] = {0, 0, 0, 0, 1, 1, -1, -1, 1, 1, -1, -1, 0, 1, 0, -1};
		for (int_t c = 0; c < 8; ++c)
			for (int_t g = 0; g < 16; ++g)
			{
				unsigned char term[3] = {0, 0, 0};
				int_t n = 0;
				if (GX[g] != 0) term[n++] = static_cast<unsigned char>(((c & 1) ? 2 : 0) + (GX[g] < 0 ? 1 : 0));
				if (GY[g] != 0) term[n++] = static_cast<unsigned char>(4 + ((c & 2) ? 2 : 0) + (GY[g] < 0 ? 1 : 0));
				if (GZ[g] != 0) term[n++] = static_cast<unsigned char>(8 + ((c & 4) ? 2 : 0) + (GZ[g] < 0 ? 1 : 0));
				a[c][g] = term[0];
				b[c][g] = term[1];
			}
	}
};
const GradTable GRADS;

inline void setCoord(double *slot, double v)
{
	slot[0] = v;
	slot[1] = -v;
	const double w = v - 1.0;
	slot[2] = w;
	slot[3] = -w;
}

inline double lerp(double t, double a, double b)
{
	return a + t * (b - a);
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
			perm[i] = static_cast<unsigned char>(i);
		for (int_t i = 0; i < 256; ++i)
		{
			const int_t j = rand.nextInt(256 - i) + i;
			const unsigned char t = perm[i];
			perm[i] = perm[j];
			perm[j] = t;
			perm[i + 256] = perm[i];
		}
	}

	// func_76308_a with height 1 (the 2D overload): adds the octave to out.
	void populate2D(double *out, double x0, double z0, int_t w, int_t d, double sx, double sz, double inv) const
	{
		Axis<MAX_SIDE> ax, az;
		ax.set(x0, sx, w, xCoord);
		az.set(z0, sz, d, zCoord);
		double at[12];
		at[4] = at[5] = at[6] = at[7] = 0.0; // Java passes y 0 to every corner here
		int_t n = 0;
		for (int_t i = 0; i < w; ++i)
		{
			setCoord(at, ax.frac[i]);
			const int_t a = perm[ax.cell[i]];
			const int_t b = perm[ax.cell[i] + 1];
			for (int_t k = 0; k < d; ++k)
			{
				setCoord(at + 8, az.frac[k]);
				const int_t aa = perm[a] + az.cell[k];
				const int_t ba = perm[b] + az.cell[k];
				const double l1 = lerp(ax.fade[i], grad(at, 0, perm[aa]), grad(at, 1, perm[ba]));
				const double l2 = lerp(ax.fade[i], grad(at, 4, perm[aa + 1]), grad(at, 5, perm[ba + 1]));
				out[n++] += lerp(az.fade[k], l1, l2) * inv;
			}
		}
	}

	// func_76308_a on the FIELD_SIDE x FIELD_LEVELS x FIELD_SIDE density grid, for the levels set
	// in need[column] only (bit y). Writes this octave's value to out (add false) or adds it.
	//
	// Same values as Java for every level written. Java computes the x, z and y terms again for
	// each sample; each depends on one axis only, so here they are computed once per axis. Java's
	// cache quirk is kept: the four x-lerped edges are computed at the first level of each run of
	// equal Y cells and reused, with that level's y, by the rest of the run.
	void populateField(double *out, bool add, const unsigned *need, double x0, double z0,
		double sx, double sy, double sz, double inv) const
	{
		Axis<FIELD_SIDE> ax, az;
		Axis<FIELD_LEVELS> ay;
		ax.set(x0, sx, FIELD_SIDE, xCoord);
		az.set(z0, sz, FIELD_SIDE, zCoord);
		ay.set(0.0, sy, FIELD_LEVELS, yCoord);
		int_t runStart[FIELD_LEVELS + 1];
		unsigned runMask[FIELD_LEVELS];
		int_t runs = 0;
		for (int_t y = 0; y < FIELD_LEVELS; ++y)
		{
			if (y == 0 || ay.cell[y] != ay.cell[y - 1])
			{
				runStart[runs] = y;
				runMask[runs++] = 0;
			}
			runMask[runs - 1] |= 1u << y;
		}
		runStart[runs] = FIELD_LEVELS;

		double at[12];
		for (int_t i = 0; i < FIELD_SIDE; ++i)
		{
			setCoord(at, ax.frac[i]);
			const double u = ax.fade[i];
			const unsigned char *pa = perm + perm[ax.cell[i]];
			const unsigned char *pb = perm + perm[ax.cell[i] + 1];
			for (int_t k = 0; k < FIELD_SIDE; ++k, out += FIELD_LEVELS)
			{
				const unsigned mask = need[i * FIELD_SIDE + k];
				if (mask == 0)
					continue;
				setCoord(at + 8, az.frac[k]);
				const double v = az.fade[k];
				const unsigned char *pz = perm + az.cell[k];
				for (int_t r = 0; r < runs; ++r)
				{
					if ((mask & runMask[r]) == 0)
						continue;
					const int_t first = runStart[r];
					setCoord(at + 4, ay.frac[first]);
					const int_t Y = ay.cell[first];
					const unsigned char *aa = pz + pa[Y];
					const unsigned char *ab = pz + pa[Y + 1];
					const unsigned char *ba = pz + pb[Y];
					const unsigned char *bb = pz + pb[Y + 1];
					const double l1 = lerp(u, grad(at, 0, aa[0]), grad(at, 1, ba[0]));
					const double d1 = lerp(u, grad(at, 2, ab[0]), grad(at, 3, bb[0])) - l1;
					const double l3 = lerp(u, grad(at, 4, aa[1]), grad(at, 5, ba[1]));
					const double d3 = lerp(u, grad(at, 6, ab[1]), grad(at, 7, bb[1])) - l3;
					for (int_t y = first; y < runStart[r + 1]; ++y)
					{
						if ((mask & (1u << y)) == 0)
							continue;
						const double t = ay.fade[y];
						const double m1 = l1 + t * d1;
						const double m2 = l3 + t * d3;
						const double value = (m1 + v * (m2 - m1)) * inv;
						if (add)
							out[y] += value;
						else
							out[y] = value;
					}
				}
			}
		}
	}

private:
	static constexpr int_t MAX_SIDE = 16;

	// Cell, fraction and fade curve of each sample along one axis.
	template <int_t N>
	struct Axis
	{
		int_t cell[N];
		double frac[N];
		double fade[N];
		void set(double origin, double step, int_t count, double offset)
		{
			for (int_t i = 0; i < count; ++i)
			{
				double p = origin + static_cast<double>(i) * step + offset;
				int_t c = static_cast<int_t>(p);
				if (p < static_cast<double>(c))
					--c;
				p -= static_cast<double>(c);
				cell[i] = c & 0xFF;
				frac[i] = p;
				fade[i] = p * p * p * (p * (p * 6.0 - 15.0) + 10.0);
			}
		}
	};

	static double grad(const double *at, int_t corner, int_t hash)
	{
		const int_t g = hash & 15;
		return at[GRADS.a[corner][g]] + at[GRADS.b[corner][g]];
	}

	unsigned char perm[512]; // Java int[]; as bytes the 40 octaves of a chunk fit in the L2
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
			perm[i] = static_cast<unsigned char>(i);
		for (int_t i = 0; i < 256; ++i)
		{
			const int_t j = rand.nextInt(256 - i) + i;
			const unsigned char t = perm[i];
			perm[i] = perm[j];
			perm[j] = t;
			perm[i + 256] = perm[i];
		}
		for (int_t i = 0; i < 512; ++i)
			gradOf[i] = static_cast<unsigned char>(perm[i] % 12);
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
		const int_t gi0 = gradOf[ii + perm[jj]];
		const int_t gi1 = gradOf[ii + i1 + perm[jj + j1]];
		const int_t gi2 = gradOf[ii + 1 + perm[jj + 1]];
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

	unsigned char perm[512];
	unsigned char gradOf[512]; // perm % 12, the division Java does per corner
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

// NoiseGeneratorOctaves.generateNoiseOctaves: where the octave of frequency f starts on one axis.
double Octaves::octaveOrigin(int_t at, double f, double scale)
{
	double d = static_cast<double>(at) * f * scale;
	long_t i = floorLong(d);
	d -= static_cast<double>(i);
	i %= 16777216LL;
	return d + static_cast<double>(i);
}

void Octaves::generate2D(std::vector<double> &out, int_t x, int_t z, int_t w, int_t d, double sx, double sz) const
{
	const std::size_t size = static_cast<std::size_t>(w) * d;
	if (out.size() < size)
		out.resize(size);
	std::fill(out.begin(), out.end(), 0.0);
	double f = 1.0;
	for (const ImprovedNoise *layer : layers)
	{
		layer->populate2D(out.data(), octaveOrigin(x, f, sx), octaveOrigin(z, f, sz), w, d, sx * f, sz * f, 1.0 / f);
		f /= 2.0;
	}
}

void Octaves::generateFieldOctave(int_t octave, double *out, bool add, const unsigned *need, int_t x, int_t z,
	double sxz, double sy) const
{
	const double inv = static_cast<double>(1 << octave);
	const double f = 1.0 / inv; // a power of two: exactly what Java gets by halving per octave
	layers[static_cast<std::size_t>(octave)]->populateField(out, add, need, octaveOrigin(x, f, sxz),
		octaveOrigin(z, f, sxz), sxz * f, sy * f, sxz * f, inv);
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
		const char *cls = info != nullptr ? info->instanceClass : "";
		surfaceKind[id] = std::strcmp(cls, "BiomeGenSavanna$Mutated") == 0 ? SURFACE_SAVANNA_M
			: std::strcmp(cls, "BiomeGenMesa") == 0 ? SURFACE_MESA
			: std::strcmp(cls, "BiomeGenHills") == 0 ? SURFACE_HILLS
			: std::strcmp(cls, "BiomeGenTaiga") == 0 ? SURFACE_TAIGA : SURFACE_PLAIN;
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
//
// Only the sign of the interpolated density reaches the world (stone or not), so most of the 40
// octaves of most samples never matter. Java's density is blend(main1, main2) - falloff and every
// octave is bounded, so a sample whose sign the remaining octaves cannot change is settled. A cell
// with its 8 corners settled to the same sign is filled whole; the samples of every other cell get
// all their octaves, added in Java's order, and come out bit for bit as Java's.
void Generator::densityField(int_t x, int_t z, const int_t *biomes)
{
	constexpr int_t LEVELS = FIELD_LEVELS; // Java 33
	constexpr int_t COLUMNS = FIELD_SIDE * FIELD_SIDE;
	constexpr int_t HIGH_OCTAVES = 16 - LOW_OCTAVES;
	constexpr double MAIN_SCALE = 684.412;
	// One octave is within +-2: it is a weighted mean (fade curves, 0..1) of gradients +-a +-b with
	// |a|, |b| <= 1, and the reused edges only change which y in 0..1 the gradient sees. Octave o is
	// multiplied by 2^o and the sum divided by 512, so octaves 0..n-1 together stay within
	// 2 * (2^n - 1) / 512. SLACK covers the rounding here and in the block interpolation; doubles
	// of this size lose about 1e-12, many orders of magnitude less.
	constexpr double SLACK = 0.0625;
	constexpr double BOUND_ALL = 2.0 * 65535.0 / 512.0 + SLACK;
	constexpr double BOUND_LOW = 2.0 * ((1 << LOW_OCTAVES) - 1) / 512.0 + SLACK;

	noiseGen6->generate2D(depthNoise, x, z, 5, 5, 200.0, 200.0);
	double falloffs[FIELD_SAMPLES];
	signed char sign[FIELD_SAMPLES]; // +1 stone, -1 not stone, 0 not settled yet
	unsigned need[COLUMNS];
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
				// Java: * 12.0 * 128.0 / 256.0 / v; the two powers of two are exact, hence * 0.5.
				double falloff = (static_cast<double>(y) - base) * 12.0 * 0.5 / v;
				if (falloff < 0.0)
					falloff *= 4.0;
				falloffs[n3] = falloff;
				sign[n3] = falloff < -BOUND_ALL ? 1 : falloff > BOUND_ALL ? -1 : 0;
				++n3;
			}
		}
	unsettledCells(sign, need);

	// The high octaves carry almost all of the amplitude and are the cheap ones (few Y cells).
	// They are kept one by one because Java adds octave 0 first and the order of a sum matters.
	for (int_t o = 0; o < HIGH_OCTAVES; ++o)
	{
		noiseMain1->generateFieldOctave(LOW_OCTAVES + o, high1[o], false, need, x, z, MAIN_SCALE, MAIN_SCALE);
		noiseMain2->generateFieldOctave(LOW_OCTAVES + o, high2[o], false, need, x, z, MAIN_SCALE, MAIN_SCALE);
	}
	for (int_t c = 0; c < COLUMNS; ++c)
		for (int_t y = 0; y < LEVELS; ++y)
		{
			const int_t n = c * LEVELS + y;
			if (sign[n] != 0 || (need[c] & (1u << y)) == 0)
				continue;
			double a = 0.0, b = 0.0;
			for (int_t o = 0; o < HIGH_OCTAVES; ++o)
			{
				a += high1[o][n];
				b += high2[o][n];
			}
			a *= 0.001953125;
			b *= 0.001953125;
			// denormalizeClamp never leaves the interval between its two ends.
			if ((a < b ? a : b) - BOUND_LOW > falloffs[n])
				sign[n] = 1;
			else if ((a < b ? b : a) + BOUND_LOW < falloffs[n])
				sign[n] = -1;
		}
	unsettledCells(sign, need);

	for (int_t o = 0; o < 8; ++o)
		noiseSelect->generateFieldOctave(o, selectNoise, o != 0, need, x, z, 8.555150000000001, 4.277575000000001);
	// denormalizeClamp returns one end alone when the selector is outside 0..1: such a sample does
	// not need the other noise at all.
	unsigned need1[COLUMNS], need2[COLUMNS];
	for (int_t c = 0; c < COLUMNS; ++c)
	{
		need1[c] = need2[c] = 0;
		for (int_t y = 0; y < LEVELS; ++y)
		{
			const unsigned bit = 1u << y;
			if ((need[c] & bit) == 0)
				continue;
			double &t = selectNoise[c * LEVELS + y];
			t = (t / 10.0 + 1.0) * 0.5; // Java / 2.0
			if (!(t > 1.0))
				need1[c] |= bit;
			if (!(t < 0.0))
				need2[c] |= bit;
		}
	}
	for (int_t o = 0; o < LOW_OCTAVES; ++o)
	{
		noiseMain1->generateFieldOctave(o, main1Noise, o != 0, need1, x, z, MAIN_SCALE, MAIN_SCALE);
		noiseMain2->generateFieldOctave(o, main2Noise, o != 0, need2, x, z, MAIN_SCALE, MAIN_SCALE);
	}
	for (int_t c = 0; c < COLUMNS; ++c)
		for (int_t y = 0; y < LEVELS; ++y)
		{
			const unsigned bit = 1u << y;
			if ((need[c] & bit) == 0)
				continue;
			const int_t n = c * LEVELS + y;
			double a = 0.0, b = 0.0;
			if (need1[c] & bit)
			{
				a = main1Noise[n];
				for (int_t o = 0; o < HIGH_OCTAVES; ++o)
					a += high1[o][n];
				a *= 0.001953125; // Java / 512.0
			}
			if (need2[c] & bit)
			{
				b = main2Noise[n];
				for (int_t o = 0; o < HIGH_OCTAVES; ++o)
					b += high2[o][n];
				b *= 0.001953125;
			}
			// Java fades levels > 29 towards -10; they are above the 17 we compute.
			field[n] = denormalizeClamp(a, b, selectNoise[n]) - falloffs[n];
		}
}

// Marks in cellSign the cells whose 8 corners are settled to the same sign (0 for the rest), and
// in need the levels of each column that touch a cell of the rest.
void Generator::unsettledCells(const signed char *sign, unsigned *need)
{
	std::fill(need, need + FIELD_SIDE * FIELD_SIDE, 0u);
	for (int_t cx = 0; cx < FIELD_SIDE - 1; ++cx)
		for (int_t cz = 0; cz < FIELD_SIDE - 1; ++cz)
		{
			const int_t c = cx * FIELD_SIDE + cz;
			const signed char *s00 = sign + c * FIELD_LEVELS;
			const signed char *s01 = s00 + FIELD_LEVELS;
			const signed char *s10 = s00 + FIELD_SIDE * FIELD_LEVELS;
			const signed char *s11 = s10 + FIELD_LEVELS;
			signed char *cells = cellSign[cx * (FIELD_SIDE - 1) + cz];
			unsigned levels = 0;
			for (int_t y = 0; y < FIELD_LEVELS - 1; ++y)
			{
				const signed char s = s00[y];
				if (s != 0 && s01[y] == s && s10[y] == s && s11[y] == s &&
					s00[y + 1] == s && s01[y + 1] == s && s10[y + 1] == s && s11[y + 1] == s)
					cells[y] = s;
				else
				{
					cells[y] = 0;
					levels |= 3u << y;
				}
			}
			need[c] |= levels;
			need[c + 1] |= levels;
			need[c + FIELD_SIDE] |= levels;
			need[c + FIELD_SIDE + 1] |= levels;
		}
}

// ChunkProviderGenerate.func_147424_a (ChunkProviderGenerate.java:76-139), 16 cells of 8 instead of 32.
void Generator::generateTerrain(int_t chunkX, int_t chunkZ, const int_t *biomes10x10, byte_t *blocks)
{
	constexpr int_t LEVELS = FIELD_LEVELS;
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
				const signed char settled = cellSign[cx * (FIELD_SIDE - 1) + cz][cy];
				if (settled != 0)
				{
					// 8 corners on one side of zero: so is everything interpolated between them.
					for (int_t bx = cx * 4; bx < cx * 4 + 4; ++bx)
						for (int_t bz = cz * 4; bz < cz * 4 + 4; ++bz)
						{
							byte_t *cell = blocks + ((bx << 11) | (bz << 7) | (cy * 8));
							for (int_t sy = 0; sy < 8; ++sy)
								cell[sy] = static_cast<byte_t>(settled > 0 ? STONE : cy * 8 + sy < SEA ? WATER : AIR);
						}
					continue;
				}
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
			if (surfaceKind[biome] == SURFACE_SAVANNA_M)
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
			}
			if (surfaceKind[biome] == SURFACE_MESA)
			{
				genMesaTerrain(biome, rand, blocks, metadata, x, z, noise);
				continue;
			}
			int_t top = info->topBlock, topMeta = info->topMeta, filler = info->fillerBlock;
			if (surfaceKind[biome] == SURFACE_HILLS)
			{
				// BiomeGenHills: field_150638_aH is 0 for Extreme Hills, 1 for the edge and the plus
				// (constructor flag), 2 for the M variants (mutateHills).
				const int_t mode = biome >= 128 ? 2 : (biome == Biome1710::EXTREME_HILLS ? 0 : 1);
				top = GRASS; topMeta = 0; filler = DIRT;
				if ((noise < -1.0 || noise > 2.0) && mode == 2) { top = GRAVEL; filler = GRAVEL; }
				else if (noise > 1.0 && mode != 1) { top = STONE; filler = STONE; }
				instanceTop[biome] = top;
			}
			else if (surfaceKind[biome] == SURFACE_TAIGA)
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
	// Java draws the bedrock nextInt(5) at every y from 255 down, but the result can only matter
	// at y <= 4 (it is at most 4). Above that the draws are counted in owed and made together,
	// before the next draw whose value is used, so the chunk Random stays in step.
	int_t owed = 256 - HEIGHT;
	for (int_t y = HEIGHT - 1; y >= 0; --y)
	{
		const int_t idx = (lz * 16 + lx) * HEIGHT + y;
		if (y > 4)
			++owed;
		else
		{
			rand.skipNextInt5(owed);
			owed = 0;
			if (y <= 0 + rand.nextInt(5))
			{
				blocks[idx] = static_cast<byte_t>(BEDROCK);
				continue;
			}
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
					rand.skipNextInt5(owed);
					owed = 0;
					run = rand.nextInt(4) + std::max(0, y - 63);
					filler = SANDSTONE;
				}
			}
		}
	}
}

// BiomeGenMesa.func_150618_d: Java samples the band noise at (x, x), not (x, z).
int_t Generator::mesaBandShift(int_t x) const
{
	const double v = mesaBandNoise->sample(static_cast<double>(x) * 1.0 / 512.0, static_cast<double>(x) * 1.0 / 512.0) * 2.0;
	return static_cast<int_t>(std::floor(v + 0.5)); // Math.round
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

	// The noise that shifts the bands only depends on x: one sample for the column, if any block
	// of it needs a band.
	bool haveShift = false;
	int_t shift = 0;
	auto band = [&](int_t y) -> byte_t {
		if (!haveShift)
		{
			shift = mesaBandShift(x);
			haveShift = true;
		}
		return mesaBands[(y + shift + 64) % 64];
	};

	// Air above the buffer; (int)spike <= 128, so the stone fill cannot reach there. The bedrock
	// draws are owed as in genBiomeTerrain.
	int_t owed = 256 - HEIGHT;
	for (int_t y = HEIGHT - 1; y >= 0; --y)
	{
		const int_t idx = (lz * 16 + lx) * HEIGHT + y;
		if ((blocks[idx] & 0xFF) == AIR && y < spikeTop)
			blocks[idx] = static_cast<byte_t>(STONE);
		if (y > 4)
			++owed;
		else
		{
			rand.skipNextInt5(owed);
			owed = 0;
			if (y <= 0 + rand.nextInt(5))
			{
				blocks[idx] = static_cast<byte_t>(BEDROCK);
				continue;
			}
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
							color = band(y);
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
					const byte_t color = band(y);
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

template <typename Path>
inline void growPath(Path &path, double x, double z)
{
	path.minX = std::min(path.minX, x);
	path.maxX = std::max(path.maxX, x);
	path.minZ = std::min(path.minZ, z);
	path.maxZ = std::max(path.maxZ, z);
}

// False when a carving step at (dx, dz) from the chunk centre is too far to touch the chunk for any
// half width up to 1.5 + width, the most the sine below can give: the exact test after it would
// reject the step too, so its sine and division can be skipped.
inline bool stepMayTouch(double dx, double dz, float width)
{
	const double reach = 16.0 + 2.0 * (1.5 + static_cast<double>(width)) + 0.125;
	return dx <= reach && dx >= -reach && dz <= reach && dz >= -reach;
}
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

// Whether the tunnel can change the chunk. walk(path) runs the whole tunnel without carving and
// grows path to every position it takes; it is only called when the box is not in the cache.
template <typename Walk>
bool Generator::tunnelReaches(int_t srcX, int_t srcZ, short ordinal, int_t chunkX, int_t chunkZ, float width, Walk walk)
{
	const std::uint32_t mixed = (static_cast<std::uint32_t>(srcX) * 0x9E3779B1u ^ static_cast<std::uint32_t>(srcZ) * 0x85EBCA6Bu)
		+ static_cast<std::uint32_t>(ordinal) * 0xC2B2AE35u;
	TunnelReach *set = reachCache[(mixed >> 16) & (REACH_SETS - 1)];
	TunnelReach *entry = nullptr;
	for (int_t way = 0; way < 2; ++way)
	{
		if (set[way].ordinal == ordinal && set[way].srcX == srcX && set[way].srcZ == srcZ)
			entry = &set[way];
	}
	const int_t cornerX = srcX * 16;
	const int_t cornerZ = srcZ * 16;
	if (entry == nullptr)
	{
		TunnelPath path = {1e30, -1e30, 1e30, -1e30};
		walk(&path);
		// A step only carves within 16 + 2 * half width of the chunk centre, and the half width is
		// at most 1.5 + width (branches are narrower than their tunnel). The extra 2 covers the
		// truncations to short and the rounding.
		const double margin = 16.0 + 2.0 * (1.5 + static_cast<double>(width)) + 2.0;
		set[1] = set[0];
		entry = &set[0];
		entry->srcX = srcX;
		entry->srcZ = srcZ;
		entry->ordinal = ordinal;
		entry->minX = static_cast<short>(path.minX - margin - static_cast<double>(cornerX));
		entry->maxX = static_cast<short>(path.maxX + margin - static_cast<double>(cornerX));
		entry->minZ = static_cast<short>(path.minZ - margin - static_cast<double>(cornerZ));
		entry->maxZ = static_cast<short>(path.maxZ + margin - static_cast<double>(cornerZ));
	}
	const int_t cx = chunkX * 16 + 8 - cornerX;
	const int_t cz = chunkZ * 16 + 8 - cornerZ;
	return cx >= entry->minX && cx <= entry->maxX && cz >= entry->minZ && cz <= entry->maxZ;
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
	short ordinal = 0;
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
			const auto walk = [&](TunnelPath *path) {
				caveNode(seed, chunkX, chunkZ, blocks, x, y, z, width, 0.0f, 0.0f, -1, -1, 0.5, path);
			};
			if (tunnelReaches(srcX, srcZ, ordinal++, chunkX, chunkZ, width, walk))
				walk(nullptr);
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
			const auto walk = [&](TunnelPath *path) {
				caveNode(seed, chunkX, chunkZ, blocks, x, y, z, width, yaw, pitch, 0, 0, 1.0, path);
			};
			if (tunnelReaches(srcX, srcZ, ordinal++, chunkX, chunkZ, width, walk))
				walk(nullptr);
		}
	}
}

// MapGenCaves.func_151541_a.
void Generator::caveNode(long_t seed, int_t chunkX, int_t chunkZ, byte_t *blocks, double x, double y, double z,
	float width, float yaw, float pitch, int_t step, int_t steps, double vscale, TunnelPath *path)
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
		const float pc = MathHelper::cos(pitch);
		const float ps = MathHelper::sin(pitch);
		x += static_cast<double>(rf(MathHelper::cos(yaw) * pc));
		y += static_cast<double>(ps);
		z += static_cast<double>(rf(MathHelper::sin(yaw) * pc));
		if (path != nullptr)
			growPath(*path, x, z);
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
			caveNode(s1, chunkX, chunkZ, blocks, x, y, z, w1, rf(yaw - PI_F / 2.0f), rf(pitch / 3.0f), step, steps, 1.0, path);
			const long_t s2 = rand.nextLong();
			const float w2 = rf(rf(rand.nextFloat() * 0.5f) + 0.5f);
			caveNode(s2, chunkX, chunkZ, blocks, x, y, z, w2, rf(yaw + PI_F / 2.0f), rf(pitch / 3.0f), step, steps, 1.0, path);
			return;
		}
		if ((room || rand.nextInt(4) != 0) && path == nullptr)
		{
			const double dx = x - cx;
			const double dz = z - cz;
			const double left = static_cast<double>(steps - step);
			const double reach = static_cast<double>(rf(rf(width + 2.0f) + 16.0f));
			if (dx * dx + dz * dz - left * left > reach * reach)
				return;
			if (!stepMayTouch(dx, dz, width))
				continue;
			const float angle = rf(rf(static_cast<float>(step) * PI_F) / static_cast<float>(steps));
			const double hr = 1.5 + static_cast<double>(rf(rf(MathHelper::sin(angle) * width) * 1.0f));
			const double vr = hr * vscale;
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
	const auto walk = [&](TunnelPath *path) {
		ravineNode(seed, chunkX, chunkZ, blocks, x, y, z, width, yaw, pitch, 0, 0, 3.0, path);
	};
	if (tunnelReaches(srcX, srcZ, RAVINE_ORDINAL, chunkX, chunkZ, width, walk))
		walk(nullptr);
}

// MapGenRavine.func_151540_a.
void Generator::ravineNode(long_t seed, int_t chunkX, int_t chunkZ, byte_t *blocks, double x, double y, double z,
	float width, float yaw, float pitch, int_t step, int_t steps, double vscale, TunnelPath *path)
{
	const double cx = static_cast<double>(chunkX * 16 + 8);
	const double cz = static_cast<double>(chunkZ * 16 + 8);
	Random rand(seed);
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
		const float hrScale = rand.nextFloat();
		const float vrScale = rand.nextFloat();
		const float pc = MathHelper::cos(pitch);
		const float ps = MathHelper::sin(pitch);
		x += static_cast<double>(rf(MathHelper::cos(yaw) * pc));
		y += static_cast<double>(ps);
		z += static_cast<double>(rf(MathHelper::sin(yaw) * pc));
		if (path != nullptr)
			growPath(*path, x, z);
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
		if ((room || rand.nextInt(4) != 0) && path == nullptr)
		{
			const double dx = x - cx;
			const double dz = z - cz;
			const double left = static_cast<double>(steps - step);
			const double reach = static_cast<double>(rf(rf(width + 2.0f) + 16.0f));
			if (dx * dx + dz * dz - left * left > reach * reach)
				return;
			if (!stepMayTouch(dx, dz, width))
				continue;
			const float angle = rf(rf(static_cast<float>(step) * PI_F) / static_cast<float>(steps));
			double hr = 1.5 + static_cast<double>(rf(rf(MathHelper::sin(angle) * width) * 1.0f));
			double vr = hr * vscale;
			hr *= static_cast<double>(hrScale) * 0.25 + 0.75;
			vr *= static_cast<double>(vrScale) * 0.25 + 0.75;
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

	// The height term is the same for every column. Levels whose block is above the buffer change
	// nothing, so the scan starts below them.
	const int_t yTop = std::min(y1 - 1, HEIGHT - 2);
	double level[HEIGHT];
	for (int_t yy = y0; yy <= yTop; ++yy)
	{
		const double ey = (static_cast<double>(yy) + 0.5 - y) / vr;
		// Caves need ey > -0.7 too; no sum with 1.0 in it is below 1.0, so that marks the rest.
		level[yy] = ravine ? ey * ey / 6.0 : ey > -0.7 ? ey * ey : 1.0;
	}

	// So is the z term for every row: a double division is 38 cycles on the Pentium III.
	double rowZ[16];
	for (int_t lz = z0; lz < z1; ++lz)
	{
		const double ez = (static_cast<double>(lz + chunkZ * 16) + 0.5 - z) / hr;
		rowZ[lz] = ez * ez;
	}

	for (int_t lx = x0; lx < x1; ++lx)
	{
		const double ex = (static_cast<double>(lx + chunkX * 16) + 0.5 - x) / hr;
		const double exx = ex * ex;
		for (int_t lz = z0; lz < z1; ++lz)
		{
			const double ezz = rowZ[lz];
			bool grass = false;
			if (exx + ezz < 1.0)
			{
				// Java's index starts at y1 and steps down with the test height yy, so the block
				// changed is always the one at yy + 1 (vanilla off-by-one, kept).
				for (int_t yy = yTop; yy >= y0; --yy)
				{
					const bool inside = ravine
						? (exx + ezz) * static_cast<double>(wall[yy]) + level[yy] < 1.0
						: exx + level[yy] + ezz < 1.0;
					const int_t by = yy + 1;
					if (inside)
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
