#pragma once

// From Mojang 1.16.5: the noise and RNG primitives the 1.16.5 Nether generator
// is built from (WorldgenRandom, ImprovedNoise, PerlinNoise, NormalNoise, the Mth
// helpers they use, BiomeManager.obfuscateSeed and LinearCongruentialGenerator).
//
// Self-contained on purpose: no World/Block/engine headers, so the same code is
// compiled into the consoles and into the host comparison tool in
// tools/nether1165, which checks it column by column against the real 1.16.5 jar.
//
// Determinism rules (the whole point is "same seed = same Nether as Java"):
//  - Java double arithmetic stays double everywhere, also on the PS2 (no double
//    FPU there: it is soft-float, slow but IEEE exact).
//  - Java float arithmetic goes through jf*() below: the operation is done in
//    double and rounded once to float. For + - * / that is exactly the correctly
//    rounded float result (53 >= 2*24+2), so it matches Java on every target,
//    including the PS2 FPU, which truncates instead of rounding and would not.
//  - These translation units are built with FP contraction off (CMakeLists).

#include "java/Random.h"
#include "java/Type.h"

#include <cstdint>
#include <vector>

// PS2 only (user decision 06-12): the gradient/lerp core of the noise and the
// terrain interpolation run in float. The EE has a single-precision FPU but no
// double one, so the exact double path cost ~1.4 s per chunk there. Coordinates
// (offset add, floor, fraction) stay double so far-away positions keep their
// precision; only the [0,1) math after that is float. The PS2 Nether is then
// "almost" the Java one (same biomes and shapes, a few borderline blocks
// differ), like the 1.5.2 Nether already was on PS2. Every other target, and
// the host comparison tool, keep the exact double path.
#ifndef NETHER1165_FLOAT_CORE
#  if defined(PS2_PLATFORM)
#    define NETHER1165_FLOAT_CORE 1
#  else
#    define NETHER1165_FLOAT_CORE 0
#  endif
#endif

namespace Nether1165
{

#if NETHER1165_FLOAT_CORE
typedef float nreal;
#else
typedef double nreal;
#endif

// One axis of an ImprovedNoise sample, computed once and reused: the integer
// cell, the fraction fed to the gradients (for Y: already minus the yFudge of
// ImprovedNoise.noise) and the smoothstep of the plain fraction.
struct NoiseAxis
{
	int_t i;
	nreal f;
	nreal s;
};

// ---- Java float arithmetic, exact on every target -------------------------
inline float jfAdd(float a, float b) { return static_cast<float>(static_cast<double>(a) + static_cast<double>(b)); }
inline float jfSub(float a, float b) { return static_cast<float>(static_cast<double>(a) - static_cast<double>(b)); }
inline float jfMul(float a, float b) { return static_cast<float>(static_cast<double>(a) * static_cast<double>(b)); }
inline float jfDiv(float a, float b) { return static_cast<float>(static_cast<double>(a) / static_cast<double>(b)); }
// (float)int, rounded to nearest like the JVM (the EE's cvt.s.w truncates).
inline float jfFromInt(int_t v) { return static_cast<float>(static_cast<double>(v)); }

// ---- net.minecraft.util.Mth ----------------------------------------------
namespace Mth
{
int_t floor(double v);
long_t lfloor(double v);
// Java (int) of a float: truncation, NaN -> 0, saturating.
int_t floatToInt(float v);
inline double lerp(double delta, double start, double end) { return start + delta * (end - start); }
inline double lerp2(double dx, double dy, double x0y0, double x1y0, double x0y1, double x1y1)
{
	return lerp(dy, lerp(dx, x0y0, x1y0), lerp(dx, x0y1, x1y1));
}
inline double lerp3(double dx, double dy, double dz,
                    double c000, double c100, double c010, double c110,
                    double c001, double c101, double c011, double c111)
{
	return lerp(dz, lerp2(dx, dy, c000, c100, c010, c110), lerp2(dx, dy, c001, c101, c011, c111));
}
inline double clampedLerp(double start, double end, double delta)
{
	if (delta < 0.0)
		return start;
	return delta > 1.0 ? end : lerp(delta, start, end);
}
inline double clamp(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline double smoothstep(double v) { return v * v * v * (v * (v * 6.0 - 15.0) + 10.0); }
// Mth.sin/cos: the 65536-entry float table, (float)Math.sin(i * PI * 2 / 65536).
float sin(float v);
float cos(float v);
// Mth.SIN[index & 65535] (the host tool checks it against the jar).
float sinIndex(int_t index);
}

// ---- java.util.Random + net.minecraft.world.level.levelgen.WorldgenRandom --
class WorldgenRandom : public Random
{
public:
	WorldgenRandom() : Random(0) {}
	explicit WorldgenRandom(long_t seed) : Random(seed) {}

	void consumeCount(int_t count);
	long_t setBaseChunkSeed(int_t chunkX, int_t chunkZ);
	long_t setDecorationSeed(long_t seed, int_t x, int_t z);
	long_t setFeatureSeed(long_t decorationSeed, int_t index, int_t step);
	long_t setLargeFeatureSeed(long_t seed, int_t chunkX, int_t chunkZ);
	long_t setLargeFeatureWithSalt(long_t seed, int_t x, int_t z, int_t salt);
};

// ---- net.minecraft.world.level.levelgen.synth.ImprovedNoise -----------------
class ImprovedNoise
{
public:
	explicit ImprovedNoise(Random &random);
	double noise(double x, double y, double z, double yScale, double yMax) const;

	// noise() split per axis: the same operations in the same order, so with
	// double nreal the result is bit-identical; callers that sample a grid
	// compute each X/Z axis once per column and each Y axis once per generator.
	NoiseAxis axisX(double x) const { return axis(x + xo); }
	NoiseAxis axisZ(double z) const { return axis(z + zo); }
	NoiseAxis axisY(double y, double yScale, double yMax) const;
	double noiseAxes(const NoiseAxis &ax, const NoiseAxis &ay, const NoiseAxis &az) const
	{
		return static_cast<double>(sampleAndLerp(ax.i, ay.i, az.i, ax.f, ay.f, az.f, ax.s, ay.s, az.s));
	}

	double xo;
	double yo;
	double zo;

private:
	static NoiseAxis axis(double p);
	nreal sampleAndLerp(int_t x, int_t y, int_t z, nreal fx, nreal fy, nreal fz,
	                    nreal sx, nreal sy, nreal sz) const;
	int_t p(int_t i) const { return perm[i & 0xFF]; }
	std::uint8_t perm[256];
};

// ---- net.minecraft.world.level.levelgen.synth.PerlinNoise -------------------
class PerlinNoise
{
public:
	// new PerlinNoise(random, IntStream.rangeClosed(first, last)) and
	// new PerlinNoise(random, ImmutableList.of(...)) for contiguous octaves.
	PerlinNoise(WorldgenRandom &random, int_t firstOctave, int_t lastOctave);
	// PerlinNoise.create(random, firstOctave, amplitudes) (NormalNoise).
	PerlinNoise(WorldgenRandom &random, int_t firstOctave, const std::vector<double> &amplitudes);
	~PerlinNoise();
	PerlinNoise(const PerlinNoise &) = delete;
	PerlinNoise &operator=(const PerlinNoise &) = delete;

	double getValue(double x, double y, double z) const { return getValue(x, y, z, 0.0, 0.0, false); }
	double getValue(double x, double y, double z, double yScale, double yMax, bool fixedY) const;
	// SurfaceNoise.getSurfaceNoiseValue
	double getSurfaceNoiseValue(double x, double y, double yScale, double yMax) const
	{
		return getValue(x, y, 0.0, yScale, yMax, false);
	}
	const ImprovedNoise *getOctaveNoise(int_t i) const
	{
		return levels[levels.size() - 1 - static_cast<std::size_t>(i)];
	}
	static double wrap(double v);

private:
	void init(WorldgenRandom &random, int_t firstOctave);
	std::vector<ImprovedNoise *> levels;
	std::vector<double> amplitudes;
	double lowestFreqInputFactor = 0.0;
	double lowestFreqValueFactor = 0.0;
};

// ---- net.minecraft.world.level.levelgen.synth.NormalNoise -------------------
class NormalNoise
{
public:
	NormalNoise(WorldgenRandom &random, int_t firstOctave, const std::vector<double> &amplitudes);
	double getValue(double x, double y, double z) const;

private:
	double valueFactor;
	PerlinNoise first;
	PerlinNoise second;
};

// BiomeManager.obfuscateSeed: Guava sha256().hashLong(seed).asLong().
long_t obfuscateSeed(long_t seed);
// net.minecraft.util.LinearCongruentialGenerator.next
inline long_t lcgNext(long_t value, long_t salt)
{
	const ulong_t v = static_cast<ulong_t>(value);
	const ulong_t r = v * (v * 6364136223846793005ULL + 1442695040888963407ULL) + static_cast<ulong_t>(salt);
	return static_cast<long_t>(r);
}

// Java Double.compare / Float.compare ordering (-0.0 < 0.0, NaN largest).
int_t javaDoubleCompare(double a, double b);
int_t javaFloatCompare(float a, float b);
}
