#include "Nether1165Features.h"

#include "java/StrictMathCompat.h"

#include <climits>
#include <cstring>

// From Mojang 1.16.5. See Nether1165Features.h. Built with FP contraction off
// and /fp:strict like the rest of Nether1165 (CMakeLists, cmake/xbox.cmake):
// float math goes through jf*() so it rounds like Java on every target.

namespace Nether1165
{
namespace
{

// ---- Block properties (read from the jar: NetherDecorDump props) ----------
enum : std::uint8_t
{
	F_REPLACEABLE = 1,  // Material.isReplaceable()
	F_PLANT = 2,        // Material.PLANT
	F_SOLID = 4,        // BlockState.isSolidRender
	F_STURDY_UP = 8,    // isFaceSturdy(UP)
	F_MOTION = 16,      // Heightmap.Types.MOTION_BLOCKING
};

std::uint8_t blockFlags(std::uint8_t b)
{
	const std::uint8_t full = F_SOLID | F_STURDY_UP | F_MOTION;
	switch (b)
	{
	case AIR: return F_REPLACEABLE;
	case LAVA: return F_REPLACEABLE | F_MOTION;
	case WATER: return F_REPLACEABLE | F_MOTION;
	case FIRE:
	case SOUL_FIRE:
	case CRIMSON_ROOTS:
	case WARPED_ROOTS:
	case NETHER_SPROUTS: return F_REPLACEABLE;
	case BROWN_MUSHROOM:
	case RED_MUSHROOM:
	case CRIMSON_FUNGUS:
	case WARPED_FUNGUS:
	case WEEPING_VINES:
	case WEEPING_VINES_PLANT:
	case TWISTING_VINES:
	case TWISTING_VINES_PLANT:
	case NETHER_WART: return F_PLANT;
	case NETHER_BRICK_FENCE:
	case NETHER_BRICK_STAIRS:
	case CHEST:
	case OTHER_NONSOLID: return F_MOTION;
	case SPAWNER: return F_STURDY_UP | F_MOTION;
	default: return full; // netherrack, bedrock, sands, stones, nylium, wart blocks, ores, stems...
	}
}

inline bool isNylium(std::uint8_t b) { return b == CRIMSON_NYLIUM || b == WARPED_NYLIUM; }

// ---- net.minecraft.util.Mth / Java helpers --------------------------------
inline int_t mthNextInt(Random &r, int_t a, int_t b) { return a >= b ? a : r.nextInt(b - a + 1) + a; }
inline int_t mthAbs(int_t v) { return v < 0 ? -v : v; }

int_t mthCeil(float v)
{
	const int_t i = Mth::floatToInt(v);
	return v > jfFromInt(i) ? i + 1 : i;
}

// java.lang.Math.round(float), bit for bit (JDK 8+).
int_t javaRound(float a)
{
	std::uint32_t bits;
	std::memcpy(&bits, &a, sizeof bits);
	const int_t biasedExp = static_cast<int_t>((bits & 0x7F800000u) >> 23);
	const int_t shift = (24 - 2 + 127) - biasedExp;
	if ((shift & -32) == 0)
	{
		int_t r = static_cast<int_t>((bits & 0x007FFFFFu) | 0x00800000u);
		if (static_cast<std::int32_t>(bits) < 0)
			r = -r;
		return ((r >> shift) + 1) >> 1;
	}
	return Mth::floatToInt(a);
}

// UniformInt.sample
inline int_t uniform(Random &r, int_t base, int_t spread) { return spread == 0 ? base : base + r.nextInt(spread + 1); }

const float PI_F = 3.14159265358979323846f; // (float)Math.PI

// Direction.values(): DOWN, UP, NORTH, SOUTH, WEST, EAST.
const int_t DIR_X[6] = {0, 0, 0, 0, -1, 1};
const int_t DIR_Y[6] = {-1, 1, 0, 0, 0, 0};
const int_t DIR_Z[6] = {0, 0, -1, 1, 0, 0};
enum { DOWN = 0, UP = 1 };

// ---- BlockPos.withinManhattan ----------------------------------------------
class Manhattan
{
public:
	Manhattan(int_t cx, int_t cy, int_t cz, int_t rx, int_t ry, int_t rz)
		: cx(cx), cy(cy), cz(cz), rx(rx), ry(ry), rz(rz), maxDepth(rx + ry + rz) {}

	bool next(int_t &ox, int_t &oy, int_t &oz)
	{
		if (zMirror)
		{
			zMirror = false;
			pz = cz - (pz - cz);
			ox = px; oy = py; oz = pz;
			return true;
		}
		for (bool found = false; !found; ++y)
		{
			if (y > maxY)
			{
				++x;
				if (x > maxX)
				{
					++depth;
					if (depth > maxDepth)
						return false;
					maxX = rx < depth ? rx : depth;
					x = -maxX;
				}
				const int_t d = depth - mthAbs(x);
				maxY = ry < d ? ry : d;
				y = -maxY;
			}
			const int_t z = depth - mthAbs(x) - mthAbs(y);
			if (z <= rz)
			{
				zMirror = z != 0;
				px = cx + x; py = cy + y; pz = cz + z;
				found = true;
			}
		}
		ox = px; oy = py; oz = pz;
		return true;
	}

private:
	int_t cx, cy, cz, rx, ry, rz, maxDepth;
	int_t depth = 0, maxX = 0, maxY = 0, x = 0, y = 0;
	bool zMirror = false;
	int_t px = 0, py = 0, pz = 0;
};

inline int_t distManhattan(int_t ax, int_t ay, int_t az, int_t bx, int_t by, int_t bz)
{
	return mthAbs(ax - bx) + mthAbs(ay - by) + mthAbs(az - bz);
}

// ---- The level as the features see it --------------------------------------
struct Level
{
	DecorationLevel &d;

	std::uint8_t get(int_t x, int_t y, int_t z) const
	{
		// Outside 0..255 is VOID_AIR (isAir).
		if (y < 0 || y >= 256)
			return AIR;
		return d.getBlock(x, y, z);
	}
	void set(int_t x, int_t y, int_t z, std::uint8_t b, int_t age = 0) const
	{
		if (y >= 0 && y < 256)
			d.setBlock(x, y, z, b, age);
	}
	bool empty(int_t x, int_t y, int_t z) const { return get(x, y, z) == AIR; }
	bool has(int_t x, int_t y, int_t z, std::uint8_t f) const { return (blockFlags(get(x, y, z)) & f) != 0; }

	// Heightmap.Types.MOTION_BLOCKING (blocksMotion or has a fluid).
	int_t motionBlockingHeight(int_t x, int_t z) const
	{
		for (int_t y = 255; y >= 0; --y)
			if ((blockFlags(get(x, y, z)) & F_MOTION) != 0)
				return y + 1;
		return 0;
	}

	// BlockState.canSurvive of the plants the features place. Light is 0
	// during FEATURES (the Nether has no sky light and nothing is lit yet),
	// so MushroomBlock's "brightness < 13" always holds. FireBlock would also
	// survive next to a flammable block; nothing in the generated Nether is.
	bool canSurvive(std::uint8_t plant, int_t x, int_t y, int_t z) const
	{
		const std::uint8_t below = get(x, y - 1, z);
		switch (plant)
		{
		case FIRE: return (blockFlags(below) & F_STURDY_UP) != 0;
		case SOUL_FIRE: return below == SOUL_SAND || below == SOUL_SOIL;
		case BROWN_MUSHROOM:
		case RED_MUSHROOM: return isNylium(below) || (blockFlags(below) & F_SOLID) != 0;
		case CRIMSON_ROOTS:
		case WARPED_ROOTS:
		case NETHER_SPROUTS:
		case CRIMSON_FUNGUS:
		case WARPED_FUNGUS: return isNylium(below) || below == SOUL_SOIL;
		default: return true;
		}
	}
};

// ---- Features ------------------------------------------------------------------

// SpringFeature
struct SpringConfig
{
	bool requiresBlockBelow;
	int_t rockCount;
	int_t holeCount;
	bool deltaBlocks; // valid = {netherrack} or the SPRING_DELTA set
};

bool springValid(const SpringConfig &c, std::uint8_t b)
{
	if (b == NETHERRACK)
		return true;
	return c.deltaBlocks && (b == SOUL_SAND || b == GRAVEL || b == MAGMA_BLOCK || b == BLACKSTONE);
}

void spring(const Level &L, int_t x, int_t y, int_t z, const SpringConfig &c)
{
	if (!springValid(c, L.get(x, y + 1, z)))
		return;
	if (c.requiresBlockBelow && !springValid(c, L.get(x, y - 1, z)))
		return;
	const std::uint8_t here = L.get(x, y, z);
	if (here != AIR && !springValid(c, here))
		return;
	int_t rock = 0;
	rock += springValid(c, L.get(x - 1, y, z));
	rock += springValid(c, L.get(x + 1, y, z));
	rock += springValid(c, L.get(x, y, z - 1));
	rock += springValid(c, L.get(x, y, z + 1));
	rock += springValid(c, L.get(x, y - 1, z));
	int_t hole = 0;
	hole += L.empty(x - 1, y, z);
	hole += L.empty(x + 1, y, z);
	hole += L.empty(x, y, z - 1);
	hole += L.empty(x, y, z + 1);
	hole += L.empty(x, y - 1, z);
	if (rock == c.rockCount && hole == c.holeCount)
		L.set(x, y, z, LAVA, 1); // age 1 = "+ scheduleTick": the game places flowing lava
}

// RandomPatchFeature with GrassConfigurationBuilder defaults (spread 7/3/7,
// canReplace false, no blacklist, noProjection, SimpleBlockPlacer).
void randomPatch(const Level &L, Random &r, int_t x, int_t y, int_t z, std::uint8_t block, int_t tries,
                 int_t whitelist /* -1 = any */)
{
	for (int_t i = 0; i < tries; ++i)
	{
		const int_t a = r.nextInt(8);
		const int_t dx = a - r.nextInt(8);
		const int_t b = r.nextInt(4);
		const int_t dy = b - r.nextInt(4);
		const int_t c = r.nextInt(8);
		const int_t dz = c - r.nextInt(8);
		const int_t px = x + dx, py = y + dy, pz = z + dz;
		if (L.empty(px, py, pz) && L.canSurvive(block, px, py, pz) &&
		    (whitelist < 0 || L.get(px, py - 1, pz) == whitelist))
			L.set(px, py, pz, block);
	}
}

// GlowstoneFeature
void glowstoneBlob(const Level &L, Random &r, int_t x, int_t y, int_t z)
{
	if (!L.empty(x, y, z))
		return;
	const std::uint8_t above = L.get(x, y + 1, z);
	if (above != NETHERRACK && above != BASALT && above != BLACKSTONE)
		return;
	L.set(x, y, z, GLOWSTONE);
	for (int_t i = 0; i < 1500; ++i)
	{
		const int_t a = r.nextInt(8);
		const int_t dx = a - r.nextInt(8);
		const int_t dy = -r.nextInt(12);
		const int_t c = r.nextInt(8);
		const int_t dz = c - r.nextInt(8);
		const int_t px = x + dx, py = y + dy, pz = z + dz;
		if (!L.empty(px, py, pz))
			continue;
		int_t n = 0;
		for (int_t d = 0; d < 6; ++d)
		{
			if (L.get(px + DIR_X[d], py + DIR_Y[d], pz + DIR_Z[d]) == GLOWSTONE)
				++n;
			if (n > 1)
				break;
		}
		if (n == 1)
			L.set(px, py, pz, GLOWSTONE);
	}
}

// OreFeature. target: BlockMatchTest(netherrack) for every Nether ore here.
void ore(const Level &L, Random &r, std::vector<std::uint8_t> &bits, int_t x, int_t y, int_t z, int_t size,
         std::uint8_t state)
{
	const float angle = jfMul(r.nextFloat(), PI_F);
	const float spread = jfDiv(jfFromInt(size), 8.0f);
	const int_t pad = mthCeil(jfDiv(jfAdd(jfMul(jfDiv(jfFromInt(size), 16.0f), 2.0f), 1.0f), 2.0f));
	const double s = StrictMathCompat::sin(static_cast<double>(angle));
	const double c = StrictMathCompat::cos(static_cast<double>(angle));
	const double x0 = static_cast<double>(x) + s * static_cast<double>(spread);
	const double x1 = static_cast<double>(x) - s * static_cast<double>(spread);
	const double z0 = static_cast<double>(z) + c * static_cast<double>(spread);
	const double z1 = static_cast<double>(z) - c * static_cast<double>(spread);
	const double y0 = static_cast<double>(y + r.nextInt(3) - 2);
	const double y1 = static_cast<double>(y + r.nextInt(3) - 2);
	const int_t minX = x - mthCeil(spread) - pad;
	const int_t minY = y - 2 - pad;
	const int_t minZ = z - mthCeil(spread) - pad;
	const int_t width = 2 * (mthCeil(spread) + pad);
	const int_t height = 2 * (2 + pad);
	// OreFeature.place only goes on if some column of the box reaches minY in
	// OCEAN_FLOOR_WG; the Nether's bedrock roof (y 127) always does.

	// doPlace
	bits.assign(static_cast<std::size_t>(width * height * width), 0);
	double blobs[64 * 4];
	for (int_t i = 0; i < size; ++i)
	{
		const float t = jfDiv(jfFromInt(i), jfFromInt(size));
		const double bx = Mth::lerp(static_cast<double>(t), x0, x1);
		const double by = Mth::lerp(static_cast<double>(t), y0, y1);
		const double bz = Mth::lerp(static_cast<double>(t), z0, z1);
		const double rr = r.nextDouble() * static_cast<double>(size) / 16.0;
		const double radius = (static_cast<double>(jfAdd(Mth::sin(jfMul(PI_F, t)), 1.0f)) * rr + 1.0) / 2.0;
		blobs[i * 4 + 0] = bx;
		blobs[i * 4 + 1] = by;
		blobs[i * 4 + 2] = bz;
		blobs[i * 4 + 3] = radius;
	}
	for (int_t i = 0; i < size - 1; ++i)
	{
		if (blobs[i * 4 + 3] <= 0.0)
			continue;
		for (int_t j = i + 1; j < size; ++j)
		{
			if (blobs[j * 4 + 3] <= 0.0)
				continue;
			const double dx = blobs[i * 4 + 0] - blobs[j * 4 + 0];
			const double dy = blobs[i * 4 + 1] - blobs[j * 4 + 1];
			const double dz = blobs[i * 4 + 2] - blobs[j * 4 + 2];
			const double dr = blobs[i * 4 + 3] - blobs[j * 4 + 3];
			if (dr * dr > dx * dx + dy * dy + dz * dz)
			{
				if (dr > 0.0)
					blobs[j * 4 + 3] = -1.0;
				else
					blobs[i * 4 + 3] = -1.0;
			}
		}
	}
	for (int_t i = 0; i < size; ++i)
	{
		const double radius = blobs[i * 4 + 3];
		if (radius < 0.0)
			continue;
		const double bx = blobs[i * 4 + 0];
		const double by = blobs[i * 4 + 1];
		const double bz = blobs[i * 4 + 2];
		int_t ax = Mth::floor(bx - radius); if (ax < minX) ax = minX;
		int_t ay = Mth::floor(by - radius); if (ay < minY) ay = minY;
		int_t az = Mth::floor(bz - radius); if (az < minZ) az = minZ;
		int_t ex = Mth::floor(bx + radius); if (ex < ax) ex = ax;
		int_t ey = Mth::floor(by + radius); if (ey < ay) ey = ay;
		int_t ez = Mth::floor(bz + radius); if (ez < az) ez = az;
		for (int_t px = ax; px <= ex; ++px)
		{
			const double fx = (static_cast<double>(px) + 0.5 - bx) / radius;
			if (!(fx * fx < 1.0))
				continue;
			for (int_t py = ay; py <= ey; ++py)
			{
				const double fy = (static_cast<double>(py) + 0.5 - by) / radius;
				if (!(fx * fx + fy * fy < 1.0))
					continue;
				for (int_t pz = az; pz <= ez; ++pz)
				{
					const double fz = (static_cast<double>(pz) + 0.5 - bz) / radius;
					if (!(fx * fx + fy * fy + fz * fz < 1.0))
						continue;
					// java.util.BitSet grows on demand; so does this.
					const std::size_t index = static_cast<std::size_t>(
						px - minX + (py - minY) * width + (pz - minZ) * width * height);
					if (index >= bits.size())
						bits.resize(index + 1, 0);
					if (bits[index])
						continue;
					bits[index] = 1;
					if (L.get(px, py, pz) == NETHERRACK)
						L.set(px, py, pz, state);
				}
			}
		}
	}
}

// NoSurfaceOreFeature, target TagMatchTest(base_stone_nether).
void noSurfaceOre(const Level &L, Random &r, int_t x, int_t y, int_t z, int_t size, std::uint8_t state)
{
	const int_t n = r.nextInt(size + 1);
	for (int_t i = 0; i < n; ++i)
	{
		const float spread = jfFromInt(i < 7 ? i : 7);
		int_t o[3];
		for (int_t a = 0; a < 3; ++a)
		{
			const float f1 = r.nextFloat();
			const float f2 = r.nextFloat();
			o[a] = javaRound(jfMul(jfSub(f1, f2), spread));
		}
		const int_t px = x + o[0], py = y + o[1], pz = z + o[2];
		const std::uint8_t b = L.get(px, py, pz);
		if (b != NETHERRACK && b != BASALT && b != BLACKSTONE)
			continue;
		bool facingAir = false;
		for (int_t d = 0; d < 6 && !facingAir; ++d)
			facingAir = L.empty(px + DIR_X[d], py + DIR_Y[d], pz + DIR_Z[d]);
		if (!facingAir)
			L.set(px, py, pz, state);
	}
}

// BasaltPillarFeature
bool basaltHangOff(const Level &L, Random &r, int_t x, int_t y, int_t z)
{
	if (r.nextInt(10) != 0)
	{
		L.set(x, y, z, BASALT);
		return true;
	}
	return false;
}

void basaltPillar(const Level &L, Random &r, int_t x, int_t y, int_t z)
{
	if (!L.empty(x, y, z) || L.empty(x, y + 1, z))
		return;
	int_t cy = y;
	bool north = true, south = true, west = true, east = true;
	while (L.empty(x, cy, z))
	{
		if (cy < 0 || cy >= 256)
			return;
		L.set(x, cy, z, BASALT);
		north = north && basaltHangOff(L, r, x, cy, z - 1);
		south = south && basaltHangOff(L, r, x, cy, z + 1);
		west = west && basaltHangOff(L, r, x - 1, cy, z);
		east = east && basaltHangOff(L, r, x + 1, cy, z);
		--cy;
	}
	++cy;
	if (r.nextBoolean()) L.set(x, cy, z - 1, BASALT);
	if (r.nextBoolean()) L.set(x, cy, z + 1, BASALT);
	if (r.nextBoolean()) L.set(x - 1, cy, z, BASALT);
	if (r.nextBoolean()) L.set(x + 1, cy, z, BASALT);
	--cy;
	for (int_t dx = -3; dx < 4; ++dx)
	{
		for (int_t dz = -3; dz < 4; ++dz)
		{
			const int_t w = mthAbs(dx) * mthAbs(dz);
			if (r.nextInt(10) >= 10 - w)
				continue;
			const int_t px = x + dx, pz = z + dz;
			int_t py = cy;
			int_t left = 3;
			while (L.empty(px, py - 1, pz))
			{
				--py;
				if (--left <= 0)
					break;
			}
			if (!L.empty(px, py - 1, pz))
				L.set(px, py, pz, BASALT);
		}
	}
}

// DeltaFeature (contents lava, rim magma, size UniformInt(3, 4), rim UniformInt(0, 2)).
bool deltaCannotReplace(std::uint8_t b)
{
	return b == BEDROCK || b == NETHER_BRICKS || b == NETHER_BRICK_FENCE || b == NETHER_BRICK_STAIRS ||
	       b == NETHER_WART || b == CHEST || b == SPAWNER;
}

bool deltaIsClear(const Level &L, int_t x, int_t y, int_t z)
{
	const std::uint8_t b = L.get(x, y, z);
	if (b == LAVA || deltaCannotReplace(b))
		return false;
	for (int_t d = 0; d < 6; ++d)
	{
		const bool air = L.empty(x + DIR_X[d], y + DIR_Y[d], z + DIR_Z[d]);
		if ((air && d != UP) || (!air && d == UP))
			return false;
	}
	return true;
}

void delta(const Level &L, Random &r, int_t x, int_t y, int_t z)
{
	const bool withRim = r.nextDouble() < 0.9;
	const int_t rimX = withRim ? uniform(r, 0, 2) : 0;
	const int_t rimZ = withRim ? uniform(r, 0, 2) : 0;
	const bool rim = withRim && rimX != 0 && rimZ != 0;
	const int_t sizeX = uniform(r, 3, 4);
	const int_t sizeZ = uniform(r, 3, 4);
	const int_t maxSize = sizeX > sizeZ ? sizeX : sizeZ;
	Manhattan it(x, y, z, sizeX, 0, sizeZ);
	int_t px, py, pz;
	while (it.next(px, py, pz))
	{
		if (distManhattan(px, py, pz, x, y, z) > maxSize)
			break;
		if (!deltaIsClear(L, px, py, pz))
			continue;
		if (rim)
			L.set(px, py, pz, MAGMA_BLOCK);
		if (deltaIsClear(L, px + rimX, py, pz + rimZ))
			L.set(px + rimX, py, pz + rimZ, LAVA);
	}
}

// ReplaceBlobsFeature (target netherrack).
void replaceBlobs(const Level &L, Random &r, int_t x, int_t y, int_t z, std::uint8_t replace)
{
	int_t ty = y < 1 ? 1 : (y > 255 ? 255 : y);
	for (;; --ty)
	{
		if (ty <= 1)
			return;
		if (L.get(x, ty, z) == NETHERRACK)
			break;
	}
	const int_t radius = uniform(r, 3, 4);
	Manhattan it(x, ty, z, radius, radius, radius);
	int_t px, py, pz;
	while (it.next(px, py, pz))
	{
		if (distManhattan(px, py, pz, x, ty, z) > radius)
			break;
		if (L.get(px, py, pz) == NETHERRACK)
			L.set(px, py, pz, replace);
	}
}

// BasaltColumnsFeature
bool columnsCannotPlaceOn(std::uint8_t b)
{
	return b == LAVA || b == BEDROCK || b == MAGMA_BLOCK || b == SOUL_SAND || b == NETHER_BRICKS ||
	       b == NETHER_BRICK_FENCE || b == NETHER_BRICK_STAIRS || b == NETHER_WART || b == CHEST || b == SPAWNER;
}

inline bool airOrLavaOcean(const Level &L, int_t x, int_t y, int_t z)
{
	const std::uint8_t b = L.get(x, y, z);
	return b == AIR || (b == LAVA && y <= SEA_LEVEL);
}

bool columnsCanPlaceAt(const Level &L, int_t x, int_t y, int_t z)
{
	if (!airOrLavaOcean(L, x, y, z))
		return false;
	const std::uint8_t below = L.get(x, y - 1, z);
	return below != AIR && !columnsCannotPlaceOn(below);
}

bool basaltColumn(const Level &L, int_t ox, int_t oy, int_t oz, int_t height, int_t reach)
{
	bool placed = false;
	// BlockPos.betweenClosed: x fastest, then y (one layer), then z.
	for (int_t qz = oz - reach; qz <= oz + reach; ++qz)
	{
		for (int_t qx = ox - reach; qx <= ox + reach; ++qx)
		{
			const int_t dist = distManhattan(qx, oy, qz, ox, oy, oz);
			int_t sy = oy;
			bool found = false;
			int_t left = dist;
			if (airOrLavaOcean(L, qx, oy, qz))
			{
				// findSurface
				while (sy > 1 && left > 0)
				{
					--left;
					if (columnsCanPlaceAt(L, qx, sy, qz)) { found = true; break; }
					--sy;
				}
			}
			else
			{
				// findAir
				while (sy < 256 && left > 0)
				{
					--left;
					const std::uint8_t b = L.get(qx, sy, qz);
					if (columnsCannotPlaceOn(b))
						break;
					if (b == AIR) { found = true; break; }
					++sy;
				}
			}
			if (!found)
				continue;
			for (int_t n = height - dist / 2; n >= 0; --n)
			{
				if (airOrLavaOcean(L, qx, sy, qz))
				{
					L.set(qx, sy, qz, BASALT);
					++sy;
					placed = true;
				}
				else
				{
					if (L.get(qx, sy, qz) != BASALT)
						break;
					++sy;
				}
			}
		}
	}
	return placed;
}

void basaltColumns(const Level &L, Random &r, int_t x, int_t y, int_t z, int_t reachBase, int_t reachSpread,
                   int_t heightBase, int_t heightSpread)
{
	if (!columnsCanPlaceAt(L, x, y, z))
		return;
	const int_t height = uniform(r, heightBase, heightSpread);
	const bool small = r.nextFloat() < 0.9f;
	const int_t spread = height < (small ? 5 : 8) ? height : (small ? 5 : 8);
	const int_t count = small ? 50 : 15;
	const int_t w = 2 * spread + 1;
	// BlockPos.randomBetweenClosed: one position per step, x, y, z draws.
	for (int_t i = 0; i < count; ++i)
	{
		const int_t px = x - spread + r.nextInt(w);
		const int_t py = y + r.nextInt(1);
		const int_t pz = z - spread + r.nextInt(w);
		const int_t h = height - distManhattan(px, py, pz, x, y, z);
		if (h >= 0)
		{
			const int_t reach = uniform(r, reachBase, reachSpread);
			basaltColumn(L, px, py, pz, h, reach);
		}
	}
}

// WeepingVinesFeature.placeWeepingVinesColumn (also used by HugeFungus).
void weepingVinesColumn(const Level &L, Random &r, int_t x, int_t y, int_t z, int_t length, int_t minAge, int_t maxAge)
{
	for (int_t i = 0; i <= length; ++i)
	{
		if (L.empty(x, y, z))
		{
			if (i == length || !L.empty(x, y - 1, z))
			{
				L.set(x, y, z, WEEPING_VINES, mthNextInt(r, minAge, maxAge));
				break;
			}
			L.set(x, y, z, WEEPING_VINES_PLANT);
		}
		--y;
	}
}

inline bool roofBlock(std::uint8_t b) { return b == NETHERRACK || b == NETHER_WART_BLOCK; }

void weepingVines(const Level &L, Random &r, int_t x, int_t y, int_t z)
{
	if (!L.empty(x, y, z) || !roofBlock(L.get(x, y + 1, z)))
		return;
	// placeRoofNetherWart
	L.set(x, y, z, NETHER_WART_BLOCK);
	for (int_t i = 0; i < 200; ++i)
	{
		const int_t a = r.nextInt(6);
		const int_t dx = a - r.nextInt(6);
		const int_t b = r.nextInt(2);
		const int_t dy = b - r.nextInt(5);
		const int_t c = r.nextInt(6);
		const int_t dz = c - r.nextInt(6);
		const int_t px = x + dx, py = y + dy, pz = z + dz;
		if (!L.empty(px, py, pz))
			continue;
		int_t n = 0;
		for (int_t d = 0; d < 6; ++d)
		{
			if (roofBlock(L.get(px + DIR_X[d], py + DIR_Y[d], pz + DIR_Z[d])))
				++n;
			if (n > 1)
				break;
		}
		if (n == 1)
			L.set(px, py, pz, NETHER_WART_BLOCK);
	}
	// placeRoofWeepingVines
	for (int_t i = 0; i < 100; ++i)
	{
		const int_t a = r.nextInt(8);
		const int_t dx = a - r.nextInt(8);
		const int_t b = r.nextInt(2);
		const int_t dy = b - r.nextInt(7);
		const int_t c = r.nextInt(8);
		const int_t dz = c - r.nextInt(8);
		const int_t px = x + dx, py = y + dy, pz = z + dz;
		if (!L.empty(px, py, pz) || !roofBlock(L.get(px, py + 1, pz)))
			continue;
		int_t length = mthNextInt(r, 1, 8);
		if (r.nextInt(6) == 0)
			length *= 2;
		if (r.nextInt(5) == 0)
			length = 1;
		weepingVinesColumn(L, r, px, py, pz, length, 17, 25);
	}
}

// TwistingVinesFeature (spreadWidth 8, spreadHeight 4, maxHeight 8).
bool twistingInvalid(const Level &L, int_t x, int_t y, int_t z)
{
	if (!L.empty(x, y, z))
		return true;
	const std::uint8_t below = L.get(x, y - 1, z);
	return below != NETHERRACK && below != WARPED_NYLIUM && below != WARPED_WART_BLOCK;
}

void twistingVines(const Level &L, Random &r, int_t x, int_t y, int_t z)
{
	if (twistingInvalid(L, x, y, z))
		return;
	for (int_t i = 0; i < 8 * 8; ++i)
	{
		const int_t dx = mthNextInt(r, -8, 8);
		const int_t dy = mthNextInt(r, -4, 4);
		const int_t dz = mthNextInt(r, -8, 8);
		const int_t px = x + dx, pz = z + dz;
		int_t py = y + dy;
		// findFirstAirBlockAboveGround
		bool ground = true;
		do
		{
			--py;
			if (py < 0 || py >= 256) { ground = false; break; }
		} while (L.empty(px, py, pz));
		if (!ground)
			continue;
		++py;
		if (twistingInvalid(L, px, py, pz))
			continue;
		int_t length = mthNextInt(r, 1, 8);
		if (r.nextInt(6) == 0)
			length *= 2;
		if (r.nextInt(5) == 0)
			length = 1;
		// placeWeepingVinesColumn (twisting: grows up)
		for (int_t k = 1; k <= length; ++k)
		{
			if (L.empty(px, py, pz))
			{
				if (k == length || !L.empty(px, py + 1, pz))
				{
					L.set(px, py, pz, TWISTING_VINES, mthNextInt(r, 17, 25));
					break;
				}
				L.set(px, py, pz, TWISTING_VINES_PLANT);
			}
			++py;
		}
	}
}

// WeightedList.getOne: shuffle (one nextFloat per entry, in the current
// order) and stable sort by -pow(f, 1/weight), then take the first.
std::uint8_t weightedGetOne(Decorator::WeightedProvider &p, Random &r)
{
	for (int_t k = 0; k < p.count; ++k)
	{
		const int_t e = p.order[k];
		const double f = static_cast<double>(r.nextFloat());
		const double exponent = static_cast<double>(jfDiv(1.0f, jfFromInt(p.weight[e])));
		p.randWeight[e] = -StrictMathCompat::pow(f, exponent);
	}
	// List.sort is stable (TimSort / binary insertion for short lists).
	for (int_t i = 1; i < p.count; ++i)
	{
		const std::uint8_t e = p.order[i];
		int_t j = i - 1;
		while (j >= 0 && javaDoubleCompare(p.randWeight[p.order[j]], p.randWeight[e]) > 0)
		{
			p.order[j + 1] = p.order[j];
			--j;
		}
		p.order[j + 1] = e;
	}
	return p.block[p.order[0]];
}

// NetherForestVegetationFeature (spreadWidth 8, spreadHeight 4).
void netherForestVegetation(const Level &L, Random &r, int_t x, int_t y, int_t z, Decorator::WeightedProvider *weighted,
                            std::uint8_t simple)
{
	if (!isNylium(L.get(x, y - 1, z)))
		return;
	if (!(y >= 1 && y + 1 < 256))
		return;
	for (int_t i = 0; i < 8 * 8; ++i)
	{
		const int_t a = r.nextInt(8);
		const int_t dx = a - r.nextInt(8);
		const int_t b = r.nextInt(4);
		const int_t dy = b - r.nextInt(4);
		const int_t c = r.nextInt(8);
		const int_t dz = c - r.nextInt(8);
		const int_t px = x + dx, py = y + dy, pz = z + dz;
		const std::uint8_t state = weighted != nullptr ? weightedGetOne(*weighted, r) : simple;
		if (L.empty(px, py, pz) && py > 0 && L.canSurvive(state, px, py, pz))
			L.set(px, py, pz, state);
	}
}

// HugeFungusFeature, not planted (worldgen) configs.
struct FungusConfig
{
	std::uint8_t base, stem, hat, decor;
};
const FungusConfig CRIMSON_FUNGUS_CONFIG = {CRIMSON_NYLIUM, CRIMSON_STEM, NETHER_WART_BLOCK, SHROOMLIGHT};
const FungusConfig WARPED_FUNGUS_CONFIG = {WARPED_NYLIUM, WARPED_STEM, WARPED_WART_BLOCK, SHROOMLIGHT};

inline bool fungusReplaceable(const Level &L, int_t x, int_t y, int_t z, bool plants)
{
	const std::uint8_t f = blockFlags(L.get(x, y, z));
	return (f & F_REPLACEABLE) != 0 || (plants && (f & F_PLANT) != 0);
}

void fungusVines(const Level &L, Random &r, int_t x, int_t y, int_t z)
{
	// tryPlaceWeepingVines
	if (!L.empty(x, y - 1, z))
		return;
	int_t length = mthNextInt(r, 1, 5);
	if (r.nextInt(7) == 0)
		length *= 2;
	weepingVinesColumn(L, r, x, y - 1, z, length, 23, 25);
}

void fungusHatBlock(const Level &L, Random &r, const FungusConfig &c, int_t x, int_t y, int_t z,
                    float decorChance, float hatChance, float vineChance)
{
	if (r.nextFloat() < decorChance)
	{
		L.set(x, y, z, c.decor);
	}
	else if (r.nextFloat() < hatChance)
	{
		L.set(x, y, z, c.hat);
		if (r.nextFloat() < vineChance)
			fungusVines(L, r, x, y, z);
	}
}

void fungusHatDropBlock(const Level &L, Random &r, int_t x, int_t y, int_t z, std::uint8_t hat, bool wart)
{
	if (L.get(x, y - 1, z) == hat)
	{
		L.set(x, y, z, hat);
	}
	else if (static_cast<double>(r.nextFloat()) < 0.15)
	{
		L.set(x, y, z, hat);
		if (wart && r.nextInt(11) == 0)
			fungusVines(L, r, x, y, z);
	}
}

void hugeFungus(const Level &L, Random &r, int_t x, int_t y, int_t z, const FungusConfig &c)
{
	if (L.get(x, y - 1, z) != c.base)
		return;
	int_t height = mthNextInt(r, 4, 13);
	if (r.nextInt(12) == 0)
		height *= 2;
	if (y + height + 1 >= HEIGHT) // ChunkGenerator.getGenDepth() = 128
		return;
	const bool huge = r.nextFloat() < 0.06f;
	L.set(x, y, z, AIR);

	// placeStem
	const int_t sr = huge ? 1 : 0;
	for (int_t dx = -sr; dx <= sr; ++dx)
	{
		for (int_t dz = -sr; dz <= sr; ++dz)
		{
			const bool corner = huge && mthAbs(dx) == sr && mthAbs(dz) == sr;
			for (int_t dy = 0; dy < height; ++dy)
			{
				const int_t px = x + dx, py = y + dy, pz = z + dz;
				if (!fungusReplaceable(L, px, py, pz, true))
					continue;
				if (corner)
				{
					if (r.nextFloat() < 0.1f)
						L.set(px, py, pz, c.stem);
				}
				else
				{
					L.set(px, py, pz, c.stem);
				}
			}
		}
	}

	// placeHat
	const bool wart = c.hat == NETHER_WART_BLOCK;
	int_t hatHeight = r.nextInt(1 + height / 3) + 5;
	if (hatHeight > height)
		hatHeight = height;
	const int_t hatStart = height - hatHeight;
	for (int_t dy = hatStart; dy <= height; ++dy)
	{
		int_t radius = dy < height - r.nextInt(3) ? 2 : 1;
		if (hatHeight > 8 && dy < hatStart + 4)
			radius = 3;
		if (huge)
			++radius;
		for (int_t dx = -radius; dx <= radius; ++dx)
		{
			for (int_t dz = -radius; dz <= radius; ++dz)
			{
				const bool edgeX = dx == -radius || dx == radius;
				const bool edgeZ = dz == -radius || dz == radius;
				const bool inside = !edgeX && !edgeZ && dy != height;
				const bool corner = edgeX && edgeZ;
				const bool low = dy < hatStart + 3;
				const int_t px = x + dx, py = y + dy, pz = z + dz;
				if (!fungusReplaceable(L, px, py, pz, false))
					continue;
				if (low)
				{
					if (!inside)
						fungusHatDropBlock(L, r, px, py, pz, c.hat, wart);
				}
				else if (inside)
				{
					fungusHatBlock(L, r, c, px, py, pz, 0.1f, 0.2f, wart ? 0.1f : 0.0f);
				}
				else if (corner)
				{
					fungusHatBlock(L, r, c, px, py, pz, 0.01f, 0.7f, wart ? 0.083f : 0.0f);
				}
				else
				{
					fungusHatBlock(L, r, c, px, py, pz, 5.0E-4f, 0.98f, wart ? 0.07f : 0.0f);
				}
			}
		}
	}
}

// ---- Decorators ----------------------------------------------------------------

// CountMultiLayerDecorator: every position of every layer first, then the features.
using Pos = Decorator::Pos;

inline bool multiLayerEmpty(std::uint8_t b) { return b == AIR || b == WATER || b == LAVA; }

int_t findOnGroundY(const Level &L, int_t x, int_t top, int_t z, int_t layer)
{
	int_t count = 0;
	std::uint8_t above = L.get(x, top, z);
	for (int_t y = top; y >= 1; --y)
	{
		const std::uint8_t b = L.get(x, y - 1, z);
		if (!multiLayerEmpty(b) && multiLayerEmpty(above) && b != BEDROCK)
		{
			if (count == layer)
				return y;
			++count;
		}
		above = b;
	}
	return INT_MAX;
}

void countMultiLayer(const Level &L, Random &r, int_t x0, int_t z0, int_t count, std::vector<Pos> &out)
{
	out.clear();
	int_t layer = 0;
	bool found;
	do
	{
		found = false;
		for (int_t i = 0; i < count; ++i)
		{
			const int_t x = r.nextInt(16) + x0;
			const int_t z = r.nextInt(16) + z0;
			const int_t top = L.motionBlockingHeight(x, z);
			const int_t y = findOnGroundY(L, x, top, z, layer);
			if (y != INT_MAX)
			{
				out.push_back(Pos{x, y, z});
				found = true;
			}
		}
		++layer;
	} while (found);
}

// The configured features of the five Nether biomes.
enum Feature
{
	SPRING_OPEN, SPRING_CLOSED, SPRING_CLOSED_DOUBLE, SPRING_DELTA, SPRING_LAVA, SPRING_LAVA_DOUBLE,
	PATCH_FIRE, PATCH_SOUL_FIRE, PATCH_CRIMSON_ROOTS,
	GLOWSTONE_EXTRA, GLOWSTONE_F,
	BROWN_MUSHROOM_NETHER, RED_MUSHROOM_NETHER, BROWN_MUSHROOM_NORMAL, RED_MUSHROOM_NORMAL,
	ORE_MAGMA, ORE_SOUL_SAND, ORE_GRAVEL_NETHER, ORE_BLACKSTONE, ORE_GOLD_NETHER, ORE_QUARTZ_NETHER,
	ORE_GOLD_DELTAS, ORE_QUARTZ_DELTAS, ORE_DEBRIS_LARGE, ORE_DEBRIS_SMALL,
	BASALT_PILLAR, DELTA, SMALL_BASALT_COLUMNS, LARGE_BASALT_COLUMNS, BASALT_BLOBS, BLACKSTONE_BLOBS,
	WEEPING_VINES_F, TWISTING_VINES_F, CRIMSON_FUNGI, WARPED_FUNGI,
	CRIMSON_FOREST_VEGETATION, WARPED_FOREST_VEGETATION, NETHER_SPROUTS_F,
	FEATURE_END
};

// Biome.generate order: per GenerationStep.Decoration, the structures of
// that step (registry wide) take the first feature-seed indices.
const int_t STEP_COUNT = 10;
const int_t STRUCTURES_IN_STEP[STEP_COUNT] = {0, 0, 0, 2, 13, 1, 0, 2, 0, 0};

struct StepFeatures
{
	int_t step;
	Feature list[20];
};

// VanillaBiomes (checked with NetherDecorDump list).
const StepFeatures NETHER_WASTES_FEATURES[] = {
	{7, {SPRING_OPEN, PATCH_FIRE, PATCH_SOUL_FIRE, GLOWSTONE_EXTRA, GLOWSTONE_F, BROWN_MUSHROOM_NETHER,
	     RED_MUSHROOM_NETHER, ORE_MAGMA, SPRING_CLOSED, ORE_GRAVEL_NETHER, ORE_BLACKSTONE, ORE_GOLD_NETHER,
	     ORE_QUARTZ_NETHER, ORE_DEBRIS_LARGE, ORE_DEBRIS_SMALL, FEATURE_END}},
	{8, {SPRING_LAVA, BROWN_MUSHROOM_NORMAL, RED_MUSHROOM_NORMAL, FEATURE_END}},
	{-1, {FEATURE_END}},
};
const StepFeatures SOUL_SAND_VALLEY_FEATURES[] = {
	{2, {BASALT_PILLAR, FEATURE_END}},
	{7, {SPRING_OPEN, GLOWSTONE_EXTRA, GLOWSTONE_F, PATCH_CRIMSON_ROOTS, PATCH_FIRE, PATCH_SOUL_FIRE, ORE_MAGMA,
	     SPRING_CLOSED, ORE_SOUL_SAND, ORE_GRAVEL_NETHER, ORE_BLACKSTONE, ORE_GOLD_NETHER, ORE_QUARTZ_NETHER,
	     ORE_DEBRIS_LARGE, ORE_DEBRIS_SMALL, FEATURE_END}},
	{8, {SPRING_LAVA, FEATURE_END}},
	{-1, {FEATURE_END}},
};
const StepFeatures CRIMSON_FOREST_FEATURES[] = {
	{7, {SPRING_OPEN, PATCH_FIRE, GLOWSTONE_EXTRA, GLOWSTONE_F, ORE_MAGMA, SPRING_CLOSED, ORE_GRAVEL_NETHER,
	     ORE_BLACKSTONE, ORE_GOLD_NETHER, ORE_QUARTZ_NETHER, ORE_DEBRIS_LARGE, ORE_DEBRIS_SMALL, FEATURE_END}},
	{8, {SPRING_LAVA, BROWN_MUSHROOM_NORMAL, RED_MUSHROOM_NORMAL, WEEPING_VINES_F, CRIMSON_FUNGI,
	     CRIMSON_FOREST_VEGETATION, FEATURE_END}},
	{-1, {FEATURE_END}},
};
const StepFeatures WARPED_FOREST_FEATURES[] = {
	{7, {SPRING_OPEN, PATCH_FIRE, PATCH_SOUL_FIRE, GLOWSTONE_EXTRA, GLOWSTONE_F, ORE_MAGMA, SPRING_CLOSED,
	     ORE_GRAVEL_NETHER, ORE_BLACKSTONE, ORE_GOLD_NETHER, ORE_QUARTZ_NETHER, ORE_DEBRIS_LARGE, ORE_DEBRIS_SMALL,
	     FEATURE_END}},
	{8, {SPRING_LAVA, BROWN_MUSHROOM_NORMAL, RED_MUSHROOM_NORMAL, WARPED_FUNGI, WARPED_FOREST_VEGETATION,
	     NETHER_SPROUTS_F, TWISTING_VINES_F, FEATURE_END}},
	{-1, {FEATURE_END}},
};
const StepFeatures BASALT_DELTAS_FEATURES[] = {
	{4, {DELTA, SMALL_BASALT_COLUMNS, LARGE_BASALT_COLUMNS, FEATURE_END}},
	{7, {BASALT_BLOBS, BLACKSTONE_BLOBS, SPRING_DELTA, PATCH_FIRE, PATCH_SOUL_FIRE, GLOWSTONE_EXTRA, GLOWSTONE_F,
	     BROWN_MUSHROOM_NETHER, RED_MUSHROOM_NETHER, ORE_MAGMA, SPRING_CLOSED_DOUBLE, ORE_GOLD_DELTAS,
	     ORE_QUARTZ_DELTAS, ORE_DEBRIS_LARGE, ORE_DEBRIS_SMALL, FEATURE_END}},
	{8, {SPRING_LAVA_DOUBLE, FEATURE_END}},
	{-1, {FEATURE_END}},
};

const SpringConfig SPRING_OPEN_CONFIG = {false, 4, 1, false};
const SpringConfig SPRING_CLOSED_CONFIG = {false, 5, 0, false};
const SpringConfig SPRING_DELTA_CONFIG = {true, 4, 1, true};

const StepFeatures *stepsForBiome(int_t biome)
{
	switch (biome)
	{
	case SOUL_SAND_VALLEY: return SOUL_SAND_VALLEY_FEATURES;
	case CRIMSON_FOREST: return CRIMSON_FOREST_FEATURES;
	case WARPED_FOREST: return WARPED_FOREST_FEATURES;
	case BASALT_DELTAS: return BASALT_DELTAS_FEATURES;
	default: return NETHER_WASTES_FEATURES;
	}
}

void advanceTaskCursor(Decorator::Task &task, const StepFeatures *allSteps)
{
	while (!task.done)
	{
		const StepFeatures &sf = allSteps[task.stepIdx];
		if (sf.step < 0)
		{
			task.done = true;
			return;
		}
		const Feature feat = sf.list[task.featureIdx];
		if (feat == FEATURE_END)
		{
			++task.stepIdx;
			task.featureIdx = 0;
			continue;
		}
		// SPRING_LAVA / SPRING_LAVA_DOUBLE only accept stone/granite/diorite/andesite
		// (never present in the Nether) and each uses its own setFeatureSeed, so skip.
		if (feat == SPRING_LAVA || feat == SPRING_LAVA_DOUBLE)
		{
			++task.featureIdx;
			continue;
		}
		return;
	}
}

} // namespace

Decorator::Decorator(const Generator &generator)
	: generator(generator)
{
	// Features.Configs.CRIMSON_FOREST_CONFIG / WARPED_FOREST_CONFIG
	crimsonForest = WeightedProvider{3, {CRIMSON_ROOTS, CRIMSON_FUNGUS, WARPED_FUNGUS, 0}, {87, 11, 1, 0},
	                                 {0, 1, 2, 3}, {0.0, 0.0, 0.0, 0.0}};
	warpedForest = WeightedProvider{4, {WARPED_ROOTS, CRIMSON_ROOTS, WARPED_FUNGUS, CRIMSON_FUNGUS}, {85, 1, 13, 1},
	                                {0, 1, 2, 3}, {0.0, 0.0, 0.0, 0.0}};
}

void Decorator::decorate(DecorationLevel &level, int_t cx, int_t cz)
{
	const Level L{level};
	const int_t x0 = cx * 16;
	const int_t z0 = cz * 16;
	const int_t biome = generator.noiseBiome((cx << 2) + 2, (cz << 2) + 2);
	const StepFeatures *steps = NETHER_WASTES_FEATURES;
	switch (biome)
	{
	case SOUL_SAND_VALLEY: steps = SOUL_SAND_VALLEY_FEATURES; break;
	case CRIMSON_FOREST: steps = CRIMSON_FOREST_FEATURES; break;
	case WARPED_FOREST: steps = WARPED_FOREST_FEATURES; break;
	case BASALT_DELTAS: steps = BASALT_DELTAS_FEATURES; break;
	default: break;
	}

	WorldgenRandom r;
	const long_t decorationSeed = r.setDecorationSeed(generator.seed(), x0, z0);
	std::vector<Pos> positions;

	for (; steps->step >= 0; ++steps)
	{
		int_t index = STRUCTURES_IN_STEP[steps->step];
		for (const Feature *f = steps->list; *f != FEATURE_END; ++f, ++index)
		{
			r.setFeatureSeed(decorationSeed, index, steps->step);
			switch (*f)
			{
			case SPRING_OPEN:
			case SPRING_DELTA:
				// RANGE_4_8_ROOFED, squared, count 8 / 16
				for (int_t i = 0, n = *f == SPRING_OPEN ? 8 : 16; i < n; ++i)
				{
					const int_t x = r.nextInt(16) + x0;
					const int_t z = r.nextInt(16) + z0;
					const int_t y = r.nextInt(128 - 8) + 4;
					spring(L, x, y, z, *f == SPRING_OPEN ? SPRING_OPEN_CONFIG : SPRING_DELTA_CONFIG);
				}
				break;
			case SPRING_CLOSED:
			case SPRING_CLOSED_DOUBLE:
				// RANGE_10_20_ROOFED, squared, count 16 / 32
				for (int_t i = 0, n = *f == SPRING_CLOSED ? 16 : 32; i < n; ++i)
				{
					const int_t x = r.nextInt(16) + x0;
					const int_t z = r.nextInt(16) + z0;
					const int_t y = r.nextInt(128 - 20) + 10;
					spring(L, x, y, z, SPRING_CLOSED_CONFIG);
				}
				break;
			case SPRING_LAVA:
			case SPRING_LAVA_DOUBLE:
				// LAVA_SPRING_CONFIG only accepts stone/granite/diorite/andesite,
				// which the Nether never has: it places nothing, and its random
				// is its own (setFeatureSeed), so it is skipped.
				break;
			case PATCH_FIRE:
			case PATCH_SOUL_FIRE:
			{
				// FireDecorator (count 10): the bound is drawn again every loop.
				positions.clear();
				for (int_t i = 0;; ++i)
				{
					const int_t a = r.nextInt(10);
					if (!(i < r.nextInt(a + 1) + 1))
						break;
					const int_t x = r.nextInt(16) + x0;
					const int_t z = r.nextInt(16) + z0;
					const int_t y = r.nextInt(120) + 4;
					positions.push_back(Pos{x, y, z});
				}
				for (const Pos &p : positions)
				{
					if (*f == PATCH_FIRE)
						randomPatch(L, r, p.x, p.y, p.z, FIRE, 64, NETHERRACK);
					else
						randomPatch(L, r, p.x, p.y, p.z, SOUL_FIRE, 64, SOUL_SOIL);
				}
				break;
			}
			case PATCH_CRIMSON_ROOTS:
			{
				const int_t y = r.nextInt(128);
				randomPatch(L, r, x0, y, z0, CRIMSON_ROOTS, 64, -1);
				break;
			}
			case GLOWSTONE_EXTRA:
			{
				// GlowstoneDecorator (count 10): lazy positions.
				const int_t a = r.nextInt(10);
				const int_t n = r.nextInt(a + 1);
				for (int_t i = 0; i < n; ++i)
				{
					const int_t x = r.nextInt(16) + x0;
					const int_t z = r.nextInt(16) + z0;
					const int_t y = r.nextInt(120) + 4;
					glowstoneBlob(L, r, x, y, z);
				}
				break;
			}
			case GLOWSTONE_F:
				for (int_t i = 0; i < 10; ++i)
				{
					const int_t x = r.nextInt(16) + x0;
					const int_t z = r.nextInt(16) + z0;
					const int_t y = r.nextInt(128);
					glowstoneBlob(L, r, x, y, z);
				}
				break;
			case BROWN_MUSHROOM_NETHER:
			case RED_MUSHROOM_NETHER:
				// patch .range(128).chance(2): at the chunk corner.
				if (r.nextFloat() < jfDiv(1.0f, 2.0f))
				{
					const int_t y = r.nextInt(128);
					randomPatch(L, r, x0, y, z0, *f == BROWN_MUSHROOM_NETHER ? BROWN_MUSHROOM : RED_MUSHROOM, 64, -1);
				}
				break;
			case BROWN_MUSHROOM_NORMAL:
			case RED_MUSHROOM_NORMAL:
				// patch .decorated(HEIGHTMAP_DOUBLE_SQUARE).chance(4 / 8)
				if (r.nextFloat() < jfDiv(1.0f, *f == BROWN_MUSHROOM_NORMAL ? 4.0f : 8.0f))
				{
					const int_t x = r.nextInt(16) + x0;
					const int_t z = r.nextInt(16) + z0;
					const int_t h = L.motionBlockingHeight(x, z);
					if (h != 0)
					{
						const int_t y = r.nextInt(h * 2);
						randomPatch(L, r, x, y, z, *f == BROWN_MUSHROOM_NORMAL ? BROWN_MUSHROOM : RED_MUSHROOM, 64, -1);
					}
				}
				break;
			case ORE_MAGMA:
				for (int_t i = 0; i < 4; ++i)
				{
					const int_t x = r.nextInt(16) + x0;
					const int_t z = r.nextInt(16) + z0;
					const int_t y = SEA_LEVEL - 5 + r.nextInt(10); // MagmaDecorator
					ore(L, r, oreBits, x, y, z, 33, MAGMA_BLOCK);
				}
				break;
			case ORE_SOUL_SAND:
			case ORE_GRAVEL_NETHER:
			case ORE_BLACKSTONE:
			case ORE_GOLD_NETHER:
			case ORE_QUARTZ_NETHER:
			case ORE_GOLD_DELTAS:
			case ORE_QUARTZ_DELTAS:
			{
				// RangeDecoratorConfiguration(bottom, top, max): y = nextInt(max - top) + bottom.
				int_t count, bottom, top, max, size;
				std::uint8_t state;
				switch (*f)
				{
				case ORE_SOUL_SAND: count = 12; bottom = 0; top = 0; max = 32; size = 12; state = SOUL_SAND; break;
				case ORE_GRAVEL_NETHER: count = 2; bottom = 5; top = 0; max = 37; size = 33; state = GRAVEL; break;
				case ORE_BLACKSTONE: count = 2; bottom = 5; top = 10; max = 37; size = 33; state = BLACKSTONE; break;
				case ORE_GOLD_NETHER: count = 10; bottom = 10; top = 20; max = 128; size = 10; state = NETHER_GOLD_ORE; break;
				case ORE_QUARTZ_NETHER: count = 16; bottom = 10; top = 20; max = 128; size = 14; state = NETHER_QUARTZ_ORE; break;
				case ORE_GOLD_DELTAS: count = 20; bottom = 10; top = 20; max = 128; size = 10; state = NETHER_GOLD_ORE; break;
				default: count = 32; bottom = 10; top = 20; max = 128; size = 14; state = NETHER_QUARTZ_ORE; break;
				}
				for (int_t i = 0; i < count; ++i)
				{
					const int_t x = r.nextInt(16) + x0;
					const int_t z = r.nextInt(16) + z0;
					const int_t y = r.nextInt(max - top) + bottom;
					ore(L, r, oreBits, x, y, z, size, state);
				}
				break;
			}
			case ORE_DEBRIS_LARGE:
			{
				// DEPTH_AVERAGE(baseline 16, spread 8), squared
				const int_t x = r.nextInt(16) + x0;
				const int_t z = r.nextInt(16) + z0;
				const int_t a = r.nextInt(8);
				const int_t y = a + r.nextInt(8) - 8 + 16;
				noSurfaceOre(L, r, x, y, z, 3, ANCIENT_DEBRIS);
				break;
			}
			case ORE_DEBRIS_SMALL:
			{
				// RANGE(8, 16, 128), squared
				const int_t x = r.nextInt(16) + x0;
				const int_t z = r.nextInt(16) + z0;
				const int_t y = r.nextInt(128 - 16) + 8;
				noSurfaceOre(L, r, x, y, z, 2, ANCIENT_DEBRIS);
				break;
			}
			case BASALT_PILLAR:
			case BASALT_BLOBS:
			case BLACKSTONE_BLOBS:
			case WEEPING_VINES_F:
			case TWISTING_VINES_F:
			{
				// .range(128).squared().count(n)
				const int_t n = *f == BASALT_BLOBS ? 75 : (*f == BLACKSTONE_BLOBS ? 25 : 10);
				for (int_t i = 0; i < n; ++i)
				{
					const int_t x = r.nextInt(16) + x0;
					const int_t z = r.nextInt(16) + z0;
					const int_t y = r.nextInt(128);
					switch (*f)
					{
					case BASALT_PILLAR: basaltPillar(L, r, x, y, z); break;
					case BASALT_BLOBS: replaceBlobs(L, r, x, y, z, BASALT); break;
					case BLACKSTONE_BLOBS: replaceBlobs(L, r, x, y, z, BLACKSTONE); break;
					case WEEPING_VINES_F: weepingVines(L, r, x, y, z); break;
					default: twistingVines(L, r, x, y, z); break;
					}
				}
				break;
			}
			case DELTA:
			case SMALL_BASALT_COLUMNS:
			case LARGE_BASALT_COLUMNS:
			case CRIMSON_FUNGI:
			case WARPED_FUNGI:
			case CRIMSON_FOREST_VEGETATION:
			case WARPED_FOREST_VEGETATION:
			case NETHER_SPROUTS_F:
			{
				int_t count;
				switch (*f)
				{
				case DELTA: count = 40; break;
				case SMALL_BASALT_COLUMNS: count = 4; break;
				case LARGE_BASALT_COLUMNS: count = 2; break;
				case CRIMSON_FUNGI:
				case WARPED_FUNGI: count = 8; break;
				case CRIMSON_FOREST_VEGETATION: count = 6; break;
				case WARPED_FOREST_VEGETATION: count = 5; break;
				default: count = 4; break;
				}
				countMultiLayer(L, r, x0, z0, count, positions);
				for (const Pos &p : positions)
				{
					switch (*f)
					{
					case DELTA: delta(L, r, p.x, p.y, p.z); break;
					case SMALL_BASALT_COLUMNS: basaltColumns(L, r, p.x, p.y, p.z, 1, 0, 1, 3); break;
					case LARGE_BASALT_COLUMNS: basaltColumns(L, r, p.x, p.y, p.z, 2, 1, 5, 5); break;
					case CRIMSON_FUNGI: hugeFungus(L, r, p.x, p.y, p.z, CRIMSON_FUNGUS_CONFIG); break;
					case WARPED_FUNGI: hugeFungus(L, r, p.x, p.y, p.z, WARPED_FUNGUS_CONFIG); break;
					case CRIMSON_FOREST_VEGETATION: netherForestVegetation(L, r, p.x, p.y, p.z, &crimsonForest, 0); break;
					case WARPED_FOREST_VEGETATION: netherForestVegetation(L, r, p.x, p.y, p.z, &warpedForest, 0); break;
					default: netherForestVegetation(L, r, p.x, p.y, p.z, nullptr, NETHER_SPROUTS); break;
					}
				}
				break;
			}
			default:
				break;
			}
		}
	}
}

void Decorator::beginDecorate(Task &task, int_t cx, int_t cz) const
{
	task.cx = cx;
	task.cz = cz;
	task.biome = generator.noiseBiome((cx << 2) + 2, (cz << 2) + 2);
	task.decorationSeed = task.r.setDecorationSeed(generator.seed(), cx * 16, cz * 16);
	task.stepIdx = 0;
	task.featureIdx = 0;
	task.subActive = false;
	task.gatheringPositions = false;
	task.mlFound = false;
	task.mlLayer = 0;
	task.subCursor = 0;
	task.subTotal = 0;
	task.positions.clear();
	task.done = false;
	advanceTaskCursor(task, stepsForBiome(task.biome));
}

bool Decorator::advanceDecorate(Task &task, DecorationLevel &level)
{
	if (task.done)
		return true;

	const StepFeatures *allSteps = stepsForBiome(task.biome);
	if (!task.subActive)
	{
		advanceTaskCursor(task, allSteps);
		if (task.done)
			return true;
	}

	const Level L{level};
	const int_t x0 = task.cx * 16;
	const int_t z0 = task.cz * 16;
	const StepFeatures &sf = allSteps[task.stepIdx];
	const Feature feat = sf.list[task.featureIdx];
	WorldgenRandom &r = task.r;

	if (!task.subActive)
	{
		const int_t index = STRUCTURES_IN_STEP[sf.step] + task.featureIdx;
		r.setFeatureSeed(task.decorationSeed, index, sf.step);
	}

	bool featureFinished = true;
	switch (feat)
	{
	case SPRING_OPEN:
	case SPRING_DELTA:
		for (int_t i = 0, n = feat == SPRING_OPEN ? 8 : 16; i < n; ++i)
		{
			const int_t x = r.nextInt(16) + x0;
			const int_t z = r.nextInt(16) + z0;
			const int_t y = r.nextInt(128 - 8) + 4;
			spring(L, x, y, z, feat == SPRING_OPEN ? SPRING_OPEN_CONFIG : SPRING_DELTA_CONFIG);
		}
		break;
	case SPRING_CLOSED:
	case SPRING_CLOSED_DOUBLE:
		for (int_t i = 0, n = feat == SPRING_CLOSED ? 16 : 32; i < n; ++i)
		{
			const int_t x = r.nextInt(16) + x0;
			const int_t z = r.nextInt(16) + z0;
			const int_t y = r.nextInt(128 - 20) + 10;
			spring(L, x, y, z, SPRING_CLOSED_CONFIG);
		}
		break;
	case PATCH_FIRE:
	case PATCH_SOUL_FIRE:
	{
		if (!task.subActive)
		{
			task.positions.clear();
			for (int_t i = 0;; ++i)
			{
				const int_t a = r.nextInt(10);
				if (!(i < r.nextInt(a + 1) + 1))
					break;
				const int_t x = r.nextInt(16) + x0;
				const int_t z = r.nextInt(16) + z0;
				const int_t y = r.nextInt(120) + 4;
				task.positions.push_back(Pos{x, y, z});
			}
			task.subCursor = 0;
			task.subActive = true;
		}
		const int_t total = static_cast<int_t>(task.positions.size());
		const int_t end = task.subCursor + 4 < total ? task.subCursor + 4 : total;
		for (int_t i = task.subCursor; i < end; ++i)
		{
			const Pos &p = task.positions[static_cast<std::size_t>(i)];
			if (feat == PATCH_FIRE)
				randomPatch(L, r, p.x, p.y, p.z, FIRE, 64, NETHERRACK);
			else
				randomPatch(L, r, p.x, p.y, p.z, SOUL_FIRE, 64, SOUL_SOIL);
		}
		task.subCursor = end;
		if (task.subCursor < total)
			featureFinished = false;
		else
			task.subActive = false;
		break;
	}
	case PATCH_CRIMSON_ROOTS:
	{
		const int_t y = r.nextInt(128);
		randomPatch(L, r, x0, y, z0, CRIMSON_ROOTS, 64, -1);
		break;
	}
	case GLOWSTONE_EXTRA:
	case GLOWSTONE_F:
	{
		if (!task.subActive)
		{
			if (feat == GLOWSTONE_EXTRA)
			{
				const int_t a = r.nextInt(10);
				task.subTotal = r.nextInt(a + 1);
			}
			else
			{
				task.subTotal = 10;
			}
			task.subCursor = 0;
			task.subActive = true;
		}
		const int_t end = task.subCursor + 3 < task.subTotal ? task.subCursor + 3 : task.subTotal;
		for (int_t i = task.subCursor; i < end; ++i)
		{
			const int_t x = r.nextInt(16) + x0;
			const int_t z = r.nextInt(16) + z0;
			const int_t y = feat == GLOWSTONE_EXTRA ? (r.nextInt(120) + 4) : r.nextInt(128);
			glowstoneBlob(L, r, x, y, z);
		}
		task.subCursor = end;
		if (task.subCursor < task.subTotal)
			featureFinished = false;
		else
			task.subActive = false;
		break;
	}
	case BROWN_MUSHROOM_NETHER:
	case RED_MUSHROOM_NETHER:
		if (r.nextFloat() < jfDiv(1.0f, 2.0f))
		{
			const int_t y = r.nextInt(128);
			randomPatch(L, r, x0, y, z0, feat == BROWN_MUSHROOM_NETHER ? BROWN_MUSHROOM : RED_MUSHROOM, 64, -1);
		}
		break;
	case BROWN_MUSHROOM_NORMAL:
	case RED_MUSHROOM_NORMAL:
		if (r.nextFloat() < jfDiv(1.0f, feat == BROWN_MUSHROOM_NORMAL ? 4.0f : 8.0f))
		{
			const int_t x = r.nextInt(16) + x0;
			const int_t z = r.nextInt(16) + z0;
			const int_t h = L.motionBlockingHeight(x, z);
			if (h != 0)
			{
				const int_t y = r.nextInt(h * 2);
				randomPatch(L, r, x, y, z, feat == BROWN_MUSHROOM_NORMAL ? BROWN_MUSHROOM : RED_MUSHROOM, 64, -1);
			}
		}
		break;
	case ORE_MAGMA:
		for (int_t i = 0; i < 4; ++i)
		{
			const int_t x = r.nextInt(16) + x0;
			const int_t z = r.nextInt(16) + z0;
			const int_t y = SEA_LEVEL - 5 + r.nextInt(10);
			ore(L, r, oreBits, x, y, z, 33, MAGMA_BLOCK);
		}
		break;
	case ORE_SOUL_SAND:
	case ORE_GRAVEL_NETHER:
	case ORE_BLACKSTONE:
	case ORE_GOLD_NETHER:
	case ORE_QUARTZ_NETHER:
	case ORE_GOLD_DELTAS:
	case ORE_QUARTZ_DELTAS:
	{
		int_t count, bottom, top, max, size;
		std::uint8_t state;
		switch (feat)
		{
		case ORE_SOUL_SAND: count = 12; bottom = 0; top = 0; max = 32; size = 12; state = SOUL_SAND; break;
		case ORE_GRAVEL_NETHER: count = 2; bottom = 5; top = 0; max = 37; size = 33; state = GRAVEL; break;
		case ORE_BLACKSTONE: count = 2; bottom = 5; top = 10; max = 37; size = 33; state = BLACKSTONE; break;
		case ORE_GOLD_NETHER: count = 10; bottom = 10; top = 20; max = 128; size = 10; state = NETHER_GOLD_ORE; break;
		case ORE_QUARTZ_NETHER: count = 16; bottom = 10; top = 20; max = 128; size = 14; state = NETHER_QUARTZ_ORE; break;
		case ORE_GOLD_DELTAS: count = 20; bottom = 10; top = 20; max = 128; size = 10; state = NETHER_GOLD_ORE; break;
		default: count = 32; bottom = 10; top = 20; max = 128; size = 14; state = NETHER_QUARTZ_ORE; break;
		}
		if (!task.subActive)
		{
			task.subTotal = count;
			task.subCursor = 0;
			task.subActive = true;
		}
		const int_t end = task.subCursor + 8 < task.subTotal ? task.subCursor + 8 : task.subTotal;
		for (int_t i = task.subCursor; i < end; ++i)
		{
			const int_t x = r.nextInt(16) + x0;
			const int_t z = r.nextInt(16) + z0;
			const int_t y = r.nextInt(max - top) + bottom;
			ore(L, r, oreBits, x, y, z, size, state);
		}
		task.subCursor = end;
		if (task.subCursor < task.subTotal)
			featureFinished = false;
		else
			task.subActive = false;
		break;
	}
	case ORE_DEBRIS_LARGE:
	{
		const int_t x = r.nextInt(16) + x0;
		const int_t z = r.nextInt(16) + z0;
		const int_t a = r.nextInt(8);
		const int_t y = a + r.nextInt(8) - 8 + 16;
		noSurfaceOre(L, r, x, y, z, 3, ANCIENT_DEBRIS);
		break;
	}
	case ORE_DEBRIS_SMALL:
	{
		const int_t x = r.nextInt(16) + x0;
		const int_t z = r.nextInt(16) + z0;
		const int_t y = r.nextInt(128 - 16) + 8;
		noSurfaceOre(L, r, x, y, z, 2, ANCIENT_DEBRIS);
		break;
	}
	case BASALT_PILLAR:
	case BASALT_BLOBS:
	case BLACKSTONE_BLOBS:
	case WEEPING_VINES_F:
	case TWISTING_VINES_F:
	{
		if (!task.subActive)
		{
			task.subTotal = feat == BASALT_BLOBS ? 75 : (feat == BLACKSTONE_BLOBS ? 25 : 10);
			task.subCursor = 0;
			task.subActive = true;
		}
		const int_t batch = (feat == BASALT_BLOBS || feat == BLACKSTONE_BLOBS) ? 8 : 5;
		const int_t end = task.subCursor + batch < task.subTotal ? task.subCursor + batch : task.subTotal;
		for (int_t i = task.subCursor; i < end; ++i)
		{
			const int_t x = r.nextInt(16) + x0;
			const int_t z = r.nextInt(16) + z0;
			const int_t y = r.nextInt(128);
			switch (feat)
			{
			case BASALT_PILLAR: basaltPillar(L, r, x, y, z); break;
			case BASALT_BLOBS: replaceBlobs(L, r, x, y, z, BASALT); break;
			case BLACKSTONE_BLOBS: replaceBlobs(L, r, x, y, z, BLACKSTONE); break;
			case WEEPING_VINES_F: weepingVines(L, r, x, y, z); break;
			default: twistingVines(L, r, x, y, z); break;
			}
		}
		task.subCursor = end;
		if (task.subCursor < task.subTotal)
			featureFinished = false;
		else
			task.subActive = false;
		break;
	}
	case DELTA:
	case SMALL_BASALT_COLUMNS:
	case LARGE_BASALT_COLUMNS:
	case CRIMSON_FUNGI:
	case WARPED_FUNGI:
	case CRIMSON_FOREST_VEGETATION:
	case WARPED_FOREST_VEGETATION:
	case NETHER_SPROUTS_F:
	{
		if (!task.subActive)
		{
			int_t count;
			switch (feat)
			{
			case DELTA: count = 40; break;
			case SMALL_BASALT_COLUMNS: count = 4; break;
			case LARGE_BASALT_COLUMNS: count = 2; break;
			case CRIMSON_FUNGI:
			case WARPED_FUNGI: count = 8; break;
			case CRIMSON_FOREST_VEGETATION: count = 6; break;
			case WARPED_FOREST_VEGETATION: count = 5; break;
			default: count = 4; break;
			}
			task.positions.clear();
			task.subTotal = count;
			task.subCursor = 0;
			task.mlLayer = 0;
			task.mlFound = false;
			task.gatheringPositions = true;
			task.subActive = true;
		}
		if (task.gatheringPositions)
		{
			// Sliced countMultiLayer: up to 24 column scans per slice (DELTA count=40
			// across 4-6 layers otherwise does ~200 full-column scans in one call).
			int_t budget = 24;
			while (budget > 0)
			{
				const int_t end = task.subCursor + budget < task.subTotal ? task.subCursor + budget : task.subTotal;
				budget -= (end - task.subCursor);
				for (int_t i = task.subCursor; i < end; ++i)
				{
					const int_t x = r.nextInt(16) + x0;
					const int_t z = r.nextInt(16) + z0;
					const int_t top = L.motionBlockingHeight(x, z);
					const int_t y = findOnGroundY(L, x, top, z, task.mlLayer);
					if (y != INT_MAX)
					{
						task.positions.push_back(Pos{x, y, z});
						task.mlFound = true;
					}
				}
				task.subCursor = end;
				if (task.subCursor >= task.subTotal)
				{
					++task.mlLayer;
					if (!task.mlFound)
					{
						task.gatheringPositions = false;
						task.subCursor = 0;
						break;
					}
					task.mlFound = false;
					task.subCursor = 0;
				}
			}
			if (task.gatheringPositions)
			{
				featureFinished = false;
				break;
			}
			if (task.positions.empty())
			{
				task.subActive = false;
				break;
			}
			// Positions finished gathering; start placement on next slice.
			featureFinished = false;
			break;
		}
		int_t batch = 4;
		if (feat == LARGE_BASALT_COLUMNS)
			batch = 2;
		else if (feat == CRIMSON_FOREST_VEGETATION || feat == WARPED_FOREST_VEGETATION || feat == NETHER_SPROUTS_F)
			batch = 8;
		const int_t total = static_cast<int_t>(task.positions.size());
		const int_t end = task.subCursor + batch < total ? task.subCursor + batch : total;
		for (int_t i = task.subCursor; i < end; ++i)
		{
			const Pos &p = task.positions[static_cast<std::size_t>(i)];
			switch (feat)
			{
			case DELTA: delta(L, r, p.x, p.y, p.z); break;
			case SMALL_BASALT_COLUMNS: basaltColumns(L, r, p.x, p.y, p.z, 1, 0, 1, 3); break;
			case LARGE_BASALT_COLUMNS: basaltColumns(L, r, p.x, p.y, p.z, 2, 1, 5, 5); break;
			case CRIMSON_FUNGI: hugeFungus(L, r, p.x, p.y, p.z, CRIMSON_FUNGUS_CONFIG); break;
			case WARPED_FUNGI: hugeFungus(L, r, p.x, p.y, p.z, WARPED_FUNGUS_CONFIG); break;
			case CRIMSON_FOREST_VEGETATION: netherForestVegetation(L, r, p.x, p.y, p.z, &crimsonForest, 0); break;
			case WARPED_FOREST_VEGETATION: netherForestVegetation(L, r, p.x, p.y, p.z, &warpedForest, 0); break;
			default: netherForestVegetation(L, r, p.x, p.y, p.z, nullptr, NETHER_SPROUTS); break;
			}
		}
		task.subCursor = end;
		if (task.subCursor < total)
			featureFinished = false;
		else
			task.subActive = false;
		break;
	}
	default:
		break;
	}

	if (featureFinished)
	{
		++task.featureIdx;
		advanceTaskCursor(task, allSteps);
	}
	return task.done;
}

}
