#include "Nether1165Noise.h"

#include "java/Arithmetic.h"
#include "java/Math.h"

#include <cmath>
#include <cstring>
#include <limits>

namespace Nether1165
{

// ---- Mth ------------------------------------------------------------------
namespace Mth
{
int_t floor(double v)
{
	const int_t i = JavaArithmetic::doubleToInt(v);
	return v < static_cast<double>(i) ? i - 1 : i;
}

long_t lfloor(double v)
{
	const long_t i = JavaArithmetic::doubleToLong(v);
	return v < static_cast<double>(i) ? i - 1 : i;
}

int_t floatToInt(float v)
{
	// Through double so the comparisons and the truncation never touch the
	// EE FPU (no NaN/denormal handling there); same result as Java's (int)f.
	return JavaArithmetic::doubleToInt(static_cast<double>(v));
}

namespace
{
// Mth.SIN: (float)Math.sin((double)i * Math.PI * 2.0 / 65536.0). Our own table
// on purpose: the PS2 build shrinks MathHelper's to 64 entries. Only the first
// quarter is stored (64 KB instead of 256 KB): checked against the 1.16.5 jar,
// the float table is exactly symmetric (SIN[32768 - i] == SIN[i] and
// SIN[32768 + i] == -SIN[i]) except SIN[32768], which is 1.2246469E-16F
// (sin of the double nearest to PI), not 0.
const float *quarterSinTable()
{
	static float *table = nullptr;
	if (table == nullptr)
	{
		float *t = new float[16385];
		for (int_t i = 0; i <= 16384; ++i)
			t[i] = static_cast<float>(JavaMath::sin(static_cast<double>(i) * 3.141592653589793 * 2.0 / 65536.0));
		table = t;
	}
	return table;
}

float sinAt(int_t index)
{
	const float *q = quarterSinTable();
	if (index <= 16384)
		return q[index];
	if (index < 32768)
		return q[32768 - index];
	if (index == 32768)
		return static_cast<float>(JavaMath::sin(3.141592653589793));
	const int_t m = index - 32768;
	return -(m <= 16384 ? q[m] : q[32768 - m]);
}
}

float sinIndex(int_t index)
{
	return sinAt(index & 65535);
}

float sin(float v)
{
	return sinAt(floatToInt(jfMul(v, 10430.378f)) & 65535);
}

float cos(float v)
{
	return sinAt(floatToInt(jfAdd(jfMul(v, 10430.378f), 16384.0f)) & 65535);
}
}

// ---- WorldgenRandom ---------------------------------------------------------
void WorldgenRandom::consumeCount(int_t count)
{
	for (int_t i = 0; i < count; ++i)
		next(1);
}

long_t WorldgenRandom::setBaseChunkSeed(int_t chunkX, int_t chunkZ)
{
	const ulong_t s = static_cast<ulong_t>(static_cast<long_t>(chunkX)) * 341873128712ULL +
	                  static_cast<ulong_t>(static_cast<long_t>(chunkZ)) * 132897987541ULL;
	const long_t seed = static_cast<long_t>(s);
	setSeed(seed);
	return seed;
}

long_t WorldgenRandom::setDecorationSeed(long_t seed, int_t x, int_t z)
{
	setSeed(seed);
	const ulong_t a = static_cast<ulong_t>(nextLong()) | 1ULL;
	const ulong_t b = static_cast<ulong_t>(nextLong()) | 1ULL;
	const ulong_t s = (static_cast<ulong_t>(static_cast<long_t>(x)) * a +
	                   static_cast<ulong_t>(static_cast<long_t>(z)) * b) ^ static_cast<ulong_t>(seed);
	setSeed(static_cast<long_t>(s));
	return static_cast<long_t>(s);
}

long_t WorldgenRandom::setFeatureSeed(long_t decorationSeed, int_t index, int_t step)
{
	const ulong_t s = static_cast<ulong_t>(decorationSeed) + static_cast<ulong_t>(static_cast<long_t>(index)) +
	                  static_cast<ulong_t>(static_cast<long_t>(JavaArithmetic::intMul(10000, step)));
	setSeed(static_cast<long_t>(s));
	return static_cast<long_t>(s);
}

long_t WorldgenRandom::setLargeFeatureSeed(long_t seed, int_t chunkX, int_t chunkZ)
{
	setSeed(seed);
	const ulong_t a = static_cast<ulong_t>(nextLong());
	const ulong_t b = static_cast<ulong_t>(nextLong());
	const ulong_t s = (static_cast<ulong_t>(static_cast<long_t>(chunkX)) * a) ^
	                  (static_cast<ulong_t>(static_cast<long_t>(chunkZ)) * b) ^ static_cast<ulong_t>(seed);
	setSeed(static_cast<long_t>(s));
	return static_cast<long_t>(s);
}

long_t WorldgenRandom::setLargeFeatureWithSalt(long_t seed, int_t x, int_t z, int_t salt)
{
	const ulong_t s = static_cast<ulong_t>(static_cast<long_t>(x)) * 341873128712ULL +
	                  static_cast<ulong_t>(static_cast<long_t>(z)) * 132897987541ULL +
	                  static_cast<ulong_t>(seed) + static_cast<ulong_t>(static_cast<long_t>(salt));
	setSeed(static_cast<long_t>(s));
	return static_cast<long_t>(s);
}

// ---- ImprovedNoise ----------------------------------------------------------
namespace
{
const int_t GRADIENT[16][3] = {
	{1, 1, 0}, {-1, 1, 0}, {1, -1, 0}, {-1, -1, 0},
	{1, 0, 1}, {-1, 0, 1}, {1, 0, -1}, {-1, 0, -1},
	{0, 1, 1}, {0, -1, 1}, {0, 1, -1}, {0, -1, -1},
	{1, 1, 0}, {0, -1, 1}, {-1, 1, 0}, {0, -1, -1},
};

// SimplexNoise.dot(GRADIENT[hash & 15], x, y, z). Java evaluates
// (g0 * x + g1 * y) + g2 * z with g in {-1, 0, 1}: the products are exact and
// the zero term adds nothing, so the value is a single add/sub of the two
// non-zero terms (bit-identical except possibly the sign of a zero result,
// which no later step can see). Saves 4 soft-float ops per corner on the PS2.
inline nreal gradDot(int_t hash, nreal x, nreal y, nreal z)
{
	switch (hash & 15)
	{
	case 0: case 12: return x + y;
	case 1: case 14: return y - x;
	case 2: return x - y;
	case 3: return -x - y;
	case 4: return x + z;
	case 5: return z - x;
	case 6: return x - z;
	case 7: return -x - z;
	case 8: return y + z;
	case 9: case 13: return z - y;
	case 10: return y - z;
	default: return -y - z; // 11, 15
	}
}
}

ImprovedNoise::ImprovedNoise(Random &random)
{
	xo = random.nextDouble() * 256.0;
	yo = random.nextDouble() * 256.0;
	zo = random.nextDouble() * 256.0;
	for (int_t i = 0; i < 256; ++i)
		perm[i] = static_cast<std::uint8_t>(i);
	for (int_t i = 0; i < 256; ++i)
	{
		const int_t j = random.nextInt(256 - i);
		const std::uint8_t t = perm[i];
		perm[i] = perm[i + j];
		perm[i + j] = t;
	}
}

double ImprovedNoise::noise(double x, double y, double z, double yScale, double yMax) const
{
	return noiseAxes(axisX(x), axisY(y, yScale, yMax), axisZ(z));
}

NoiseAxis ImprovedNoise::axis(double p)
{
	NoiseAxis a;
	a.i = Mth::floor(p);
	const double f = p - static_cast<double>(a.i);
	a.f = static_cast<nreal>(f);
	a.s = static_cast<nreal>(Mth::smoothstep(f));
	return a;
}

NoiseAxis ImprovedNoise::axisY(double y, double yScale, double yMax) const
{
	const double py = y + yo;
	NoiseAxis a;
	a.i = Mth::floor(py);
	const double fy = py - static_cast<double>(a.i);
	a.s = static_cast<nreal>(Mth::smoothstep(fy));
	double yFudge;
	if (yScale != 0.0)
	{
		const double m = yMax < fy ? yMax : fy; // Math.min (no NaN/-0 cases reach here)
		yFudge = static_cast<double>(Mth::floor(m / yScale)) * yScale;
	}
	else
	{
		yFudge = 0.0;
	}
	a.f = static_cast<nreal>(fy - yFudge);
	return a;
}

namespace
{
// Mth.lerp in nreal: double on every target but the PS2 (see NETHER1165_FLOAT_CORE).
inline nreal lerpN(nreal delta, nreal start, nreal end) { return start + delta * (end - start); }
}

nreal ImprovedNoise::sampleAndLerp(int_t x, int_t y, int_t z, nreal fx, nreal fy, nreal fz,
                                   nreal sx, nreal sy, nreal sz) const
{
	const nreal one = static_cast<nreal>(1);
	const int_t a = p(x) + y;
	const int_t aa = p(a) + z;
	const int_t ab = p(a + 1) + z;
	const int_t b = p(x + 1) + y;
	const int_t ba = p(b) + z;
	const int_t bb = p(b + 1) + z;
	const nreal g000 = gradDot(p(aa), fx, fy, fz);
	const nreal g100 = gradDot(p(ba), fx - one, fy, fz);
	const nreal g010 = gradDot(p(ab), fx, fy - one, fz);
	const nreal g110 = gradDot(p(bb), fx - one, fy - one, fz);
	const nreal g001 = gradDot(p(aa + 1), fx, fy, fz - one);
	const nreal g101 = gradDot(p(ba + 1), fx - one, fy, fz - one);
	const nreal g011 = gradDot(p(ab + 1), fx, fy - one, fz - one);
	const nreal g111 = gradDot(p(bb + 1), fx - one, fy - one, fz - one);
	// Mth.lerp3, same nesting.
	return lerpN(sz,
	             lerpN(sy, lerpN(sx, g000, g100), lerpN(sx, g010, g110)),
	             lerpN(sy, lerpN(sx, g001, g101), lerpN(sx, g011, g111)));
}

// ---- PerlinNoise ------------------------------------------------------------
PerlinNoise::PerlinNoise(WorldgenRandom &random, int_t firstOctave, int_t lastOctave)
{
	// makeAmplitudes(IntRBTreeSet of [first..last]): one 1.0 per octave.
	const int_t total = -firstOctave + lastOctave + 1;
	amplitudes.assign(static_cast<std::size_t>(total), 0.0);
	for (int_t o = firstOctave; o <= lastOctave; ++o)
		amplitudes[static_cast<std::size_t>(o - firstOctave)] = 1.0;
	init(random, firstOctave);
}

PerlinNoise::PerlinNoise(WorldgenRandom &random, int_t firstOctave, const std::vector<double> &amps)
	: amplitudes(amps)
{
	init(random, firstOctave);
}

PerlinNoise::~PerlinNoise()
{
	for (ImprovedNoise *n : levels)
		delete n;
}

void PerlinNoise::init(WorldgenRandom &random, int_t firstOctave)
{
	ImprovedNoise *base = new ImprovedNoise(random);
	const int_t size = static_cast<int_t>(amplitudes.size());
	const int_t zeroIndex = -firstOctave;
	levels.assign(static_cast<std::size_t>(size), nullptr);
	bool baseUsed = false;
	if (zeroIndex >= 0 && zeroIndex < size && amplitudes[static_cast<std::size_t>(zeroIndex)] != 0.0)
	{
		levels[static_cast<std::size_t>(zeroIndex)] = base;
		baseUsed = true;
	}

	for (int_t i = zeroIndex - 1; i >= 0; --i)
	{
		if (i < size && amplitudes[static_cast<std::size_t>(i)] != 0.0)
			levels[static_cast<std::size_t>(i)] = new ImprovedNoise(random);
		else
			random.consumeCount(262);
	}

	if (zeroIndex < size - 1)
	{
		const long_t s = JavaArithmetic::doubleToLong(
			base->noise(0.0, 0.0, 0.0, 0.0, 0.0) * static_cast<double>(9.223372E18f));
		WorldgenRandom positive(s);
		for (int_t i = zeroIndex + 1; i < size; ++i)
		{
			if (i >= 0 && amplitudes[static_cast<std::size_t>(i)] != 0.0)
				levels[static_cast<std::size_t>(i)] = new ImprovedNoise(positive);
			else
				positive.consumeCount(262);
		}
	}

	if (!baseUsed)
		delete base;

	// Math.pow(2, n) is exact in Java; ldexp is exact everywhere (newlib's pow
	// on the PS2 goes through exp/log).
	lowestFreqInputFactor = std::ldexp(1.0, -zeroIndex);
	lowestFreqValueFactor = std::ldexp(1.0, size - 1) / (std::ldexp(1.0, size) - 1.0);
}

double PerlinNoise::wrap(double v)
{
	// |v| < 2^24 * 0.95: floor(v / 2^25 + 0.5) is 0 and Java returns v - 0.0,
	// which is v. Skips three soft-float ops per coordinate on the PS2.
	if (v > -1.6e7 && v < 1.6e7)
		return v;
	return v - static_cast<double>(Mth::lfloor(v / 3.3554432E7 + 0.5)) * 3.3554432E7;
}

double PerlinNoise::getValue(double x, double y, double z, double yScale, double yMax, bool fixedY) const
{
	double total = 0.0;
	double inputFactor = lowestFreqInputFactor;
	double valueFactor = lowestFreqValueFactor;
	for (std::size_t i = 0; i < levels.size(); ++i)
	{
		const ImprovedNoise *n = levels[i];
		if (n != nullptr)
		{
			total += amplitudes[i] *
			         n->noise(wrap(x * inputFactor), fixedY ? -n->yo : wrap(y * inputFactor), wrap(z * inputFactor),
			                  yScale * inputFactor, yMax * inputFactor) *
			         valueFactor;
		}
		inputFactor *= 2.0;
		valueFactor /= 2.0;
	}
	return total;
}

// ---- NormalNoise ------------------------------------------------------------
namespace
{
double normalValueFactor(const std::vector<double> &amps)
{
	int_t lo = std::numeric_limits<int_t>::max();
	int_t hi = std::numeric_limits<int_t>::min();
	for (std::size_t i = 0; i < amps.size(); ++i)
	{
		if (amps[i] != 0.0)
		{
			lo = static_cast<int_t>(i) < lo ? static_cast<int_t>(i) : lo;
			hi = static_cast<int_t>(i) > hi ? static_cast<int_t>(i) : hi;
		}
	}
	// expectedDeviation(hi - lo) = 0.1 * (1 + 1 / (n + 1))
	const double dev = 0.1 * (1.0 + 1.0 / static_cast<double>(hi - lo + 1));
	return 0.16666666666666666 / dev;
}
}

NormalNoise::NormalNoise(WorldgenRandom &random, int_t firstOctave, const std::vector<double> &amps)
	: valueFactor(normalValueFactor(amps))
	, first(random, firstOctave, amps)
	, second(random, firstOctave, amps)
{
}

double NormalNoise::getValue(double x, double y, double z) const
{
	const double x2 = x * 1.0181268882175227;
	const double y2 = y * 1.0181268882175227;
	const double z2 = z * 1.0181268882175227;
	return (first.getValue(x, y, z) + second.getValue(x2, y2, z2)) * valueFactor;
}

// ---- BiomeManager.obfuscateSeed (SHA-256) -----------------------------------
namespace
{
inline std::uint32_t rotr(std::uint32_t v, int n) { return (v >> n) | (v << (32 - n)); }
}

long_t obfuscateSeed(long_t seed)
{
	static const std::uint32_t K[64] = {
		0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
		0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
		0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
		0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
		0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
		0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
		0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
		0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
	};
	// One 64-byte block: 8 message bytes (Guava putLong = little endian), 0x80,
	// zero padding, 64-bit big-endian bit length (64).
	std::uint8_t block[64];
	std::memset(block, 0, sizeof(block));
	const ulong_t bits = static_cast<ulong_t>(seed);
	for (int i = 0; i < 8; ++i)
		block[i] = static_cast<std::uint8_t>(bits >> (8 * i));
	block[8] = 0x80;
	block[63] = 64;

	std::uint32_t w[64];
	for (int i = 0; i < 16; ++i)
		w[i] = (static_cast<std::uint32_t>(block[i * 4]) << 24) | (static_cast<std::uint32_t>(block[i * 4 + 1]) << 16) |
		       (static_cast<std::uint32_t>(block[i * 4 + 2]) << 8) | static_cast<std::uint32_t>(block[i * 4 + 3]);
	for (int i = 16; i < 64; ++i)
	{
		const std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
		const std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
		w[i] = w[i - 16] + s0 + w[i - 7] + s1;
	}
	std::uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
	std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
	for (int i = 0; i < 64; ++i)
	{
		const std::uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
		const std::uint32_t ch = (e & f) ^ (~e & g);
		const std::uint32_t t1 = hh + S1 + ch + K[i] + w[i];
		const std::uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
		const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
		const std::uint32_t t2 = S0 + maj;
		hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
	}
	h[0] += a; h[1] += b;
	// HashCode.asLong(): the first 8 digest bytes, little endian.
	std::uint8_t digest[8];
	for (int i = 0; i < 2; ++i)
		for (int j = 0; j < 4; ++j)
			digest[i * 4 + j] = static_cast<std::uint8_t>(h[i] >> (24 - 8 * j));
	ulong_t out = 0;
	for (int i = 7; i >= 0; --i)
		out = (out << 8) | digest[i];
	return static_cast<long_t>(out);
}

int_t javaDoubleCompare(double a, double b)
{
	if (a < b)
		return -1;
	if (a > b)
		return 1;
	ulong_t ba, bb;
	if (std::isnan(a)) a = std::numeric_limits<double>::quiet_NaN();
	if (std::isnan(b)) b = std::numeric_limits<double>::quiet_NaN();
	std::memcpy(&ba, &a, sizeof(ba));
	std::memcpy(&bb, &b, sizeof(bb));
	const long_t la = static_cast<long_t>(ba);
	const long_t lb = static_cast<long_t>(bb);
	return la == lb ? 0 : (la < lb ? -1 : 1);
}

int_t javaFloatCompare(float a, float b)
{
	return javaDoubleCompare(static_cast<double>(a), static_cast<double>(b));
}
}
