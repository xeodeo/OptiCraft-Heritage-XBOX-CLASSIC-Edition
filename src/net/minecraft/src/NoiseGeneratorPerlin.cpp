#include "NoiseGeneratorPerlin.h"

#include "MathHelper.h"

#if PLATFORM_FLOAT_TERRAIN_NOISE
#include <cstdint>
#include <cstring>
#endif

namespace
{
int_t floorPerlinCoord(terrain_coord_real_t value)
{
#if PLATFORM_FLOAT_TERRAIN_NOISE
    return MathHelper::floor_float(value);
#else
    return MathHelper::floor_double(value);
#endif
}

#if PLATFORM_FLOAT_TERRAIN_NOISE
// grad()/getBlockMetadata() select between float operands based on bits of a
// pseudo-random hash (the low 4 bits of a permutation-table entry), so the
// branch a `? :` compiles to is essentially unpredictable on real hardware --
// worst case for the EE's simple in-order pipeline, called ~4 times per unique
// noise cell. whenSet/whenClear are returned bit-for-bit unchanged (not
// reconstructed from arithmetic), so this cannot introduce any rounding
// difference versus the branchy form it replaces.
inline float selectBits(std::uint32_t mask, float whenSet, float whenClear)
{
    std::uint32_t a, b;
    std::memcpy(&a, &whenSet, sizeof(a));
    std::memcpy(&b, &whenClear, sizeof(b));
    const std::uint32_t r = (a & mask) | (b & ~mask);
    float result;
    std::memcpy(&result, &r, sizeof(result));
    return result;
}

// 0 or 1 -> 0x00000000 or 0xFFFFFFFF, via two's-complement negation.
inline std::uint32_t maskFromBit(int_t bit)
{
    return static_cast<std::uint32_t>(-static_cast<std::int32_t>(bit));
}
#endif
}

NoiseGeneratorPerlin::NoiseGeneratorPerlin()
{
    Random r;
    *this = NoiseGeneratorPerlin(r);
}

NoiseGeneratorPerlin::NoiseGeneratorPerlin(Random &random)
{
#if PLATFORM_FLOAT_TERRAIN_NOISE
    xCoord = static_cast<perlin_real_t>(random.nextDoubleFloat()) * 256.0f;
    yCoord = static_cast<perlin_real_t>(random.nextDoubleFloat()) * 256.0f;
    zCoord = static_cast<perlin_real_t>(random.nextDoubleFloat()) * 256.0f;
#else
    xCoord = random.nextDouble() * 256.0;
    yCoord = random.nextDouble() * 256.0;
    zCoord = random.nextDouble() * 256.0;
#endif
    permutations.fill(0);
    for (int_t i = 0; i < 256; i++)
        permutations[i] = i;
    for (int_t j = 0; j < 256; j++)
    {
        int_t k = random.nextInt(256 - j) + j;
        int_t l = permutations[j];
        permutations[j] = permutations[k];
        permutations[k] = l;
        permutations[j + 256] = permutations[j];
    }
}

perlin_real_t NoiseGeneratorPerlin::lerp(perlin_real_t d, perlin_real_t d1, perlin_real_t d2)
{
    return d1 + d * (d2 - d1);
}

perlin_real_t NoiseGeneratorPerlin::getBlockMetadata(int_t i, perlin_real_t d, perlin_real_t d1)
{
#if PLATFORM_FLOAT_TERRAIN_NOISE
    const int_t j = i & 0xf;
    const std::uint32_t b0 = maskFromBit(j & 1);
    const std::uint32_t b1 = maskFromBit((j >> 1) & 1);
    const std::uint32_t b2 = maskFromBit((j >> 2) & 1);
    const std::uint32_t b3 = maskFromBit((j >> 3) & 1);
    const std::uint32_t below4 = ~(b2 | b3);      // j < 4
    const std::uint32_t is12or14 = b3 & b2 & ~b0;  // j == 12 or j == 14

    const float term1 = selectBits(b3, 0.0f, d);
    const float term2 = selectBits(below4, 0.0f, selectBits(is12or14, d, d1));
    const float signedTerm1 = selectBits(b0, -term1, term1);
    const float signedTerm2 = selectBits(b1, -term2, term2);
    return signedTerm1 + signedTerm2;
#else
    int_t j = i & 0xf;
    perlin_real_t d2 = (float)(1 - ((j & 8) >> 3)) * d;
    perlin_real_t d3 = j >= 4 ? (j != 12 && j != 14 ? d1 : d) : 0.0f;
    return ((j & 1) != 0 ? -d2 : d2) + ((j & 2) != 0 ? -d3 : d3);
#endif
}

perlin_real_t NoiseGeneratorPerlin::grad(int_t i, perlin_real_t d, perlin_real_t d1, perlin_real_t d2)
{
#if PLATFORM_FLOAT_TERRAIN_NOISE
    const int_t j = i & 0xf;
    const std::uint32_t b0 = maskFromBit(j & 1);
    const std::uint32_t b1 = maskFromBit((j >> 1) & 1);
    const std::uint32_t b2 = maskFromBit((j >> 2) & 1);
    const std::uint32_t b3 = maskFromBit((j >> 3) & 1);
    const std::uint32_t below4 = ~(b2 | b3);      // j < 4
    const std::uint32_t is12or14 = b3 & b2 & ~b0;  // j == 12 or j == 14

    const float u = selectBits(b3, d1, d);
    const float v = selectBits(below4, d1, selectBits(is12or14, d, d2));
    const float signedU = selectBits(b0, -u, u);
    const float signedV = selectBits(b1, -v, v);
    return signedU + signedV;
#else
    int_t j = i & 0xf;
    perlin_real_t d3 = j >= 8 ? d1 : d;
    perlin_real_t d4 = j >= 4 ? (j != 12 && j != 14 ? d2 : d) : d1;
    return ((j & 1) != 0 ? -d3 : d3) + ((j & 2) != 0 ? -d4 : d4);
#endif
}

perlin_real_t NoiseGeneratorPerlin::getDropItemId(perlin_real_t d, perlin_real_t d1)
{
    return generateNoise(d, d1, (perlin_real_t)0.0f);
}

perlin_real_t NoiseGeneratorPerlin::generateNoise(perlin_real_t d, perlin_real_t d1, perlin_real_t d2)
{
    const terrain_coord_real_t d3 = (terrain_coord_real_t)d + (terrain_coord_real_t)xCoord;
    const terrain_coord_real_t d4 = (terrain_coord_real_t)d1 + (terrain_coord_real_t)yCoord;
    const terrain_coord_real_t d5 = (terrain_coord_real_t)d2 + (terrain_coord_real_t)zCoord;
    int_t i = floorPerlinCoord(d3);
    int_t j = floorPerlinCoord(d4);
    int_t k = floorPerlinCoord(d5);
    int_t l = i & 0xff, i1 = j & 0xff, j1 = k & 0xff;
    perlin_real_t fx = (perlin_real_t)(d3 - i);
    perlin_real_t fy = (perlin_real_t)(d4 - j);
    perlin_real_t fz = (perlin_real_t)(d5 - k);
    perlin_real_t d6 = fx*fx*fx*(fx*(fx*6.0f-15.0f)+10.0f);
    perlin_real_t d7 = fy*fy*fy*(fy*(fy*6.0f-15.0f)+10.0f);
    perlin_real_t d8 = fz*fz*fz*(fz*(fz*6.0f-15.0f)+10.0f);
    int_t k1 = permutations[l] + i1;
    int_t l1 = permutations[k1] + j1;
    int_t i2 = permutations[k1+1] + j1;
    int_t j2 = permutations[l+1] + i1;
    int_t k2 = permutations[j2] + j1;
    int_t l2 = permutations[j2+1] + j1;
    return lerp(d8,
        lerp(d7,
            lerp(d6, grad(permutations[l1],fx,fy,fz), grad(permutations[k2],fx-1.0f,fy,fz)),
            lerp(d6, grad(permutations[i2],fx,fy-1.0f,fz), grad(permutations[l2],fx-1.0f,fy-1.0f,fz))),
        lerp(d7,
            lerp(d6, grad(permutations[l1+1],fx,fy,fz-1.0f), grad(permutations[k2+1],fx-1.0f,fy,fz-1.0f)),
            lerp(d6, grad(permutations[i2+1],fx,fy-1.0f,fz-1.0f), grad(permutations[l2+1],fx-1.0f,fy-1.0f,fz-1.0f))));
}

void NoiseGeneratorPerlin::getCanSpawnHere(TerrainNoiseBuffer &ad, perlin_real_t d, perlin_real_t d1, perlin_real_t d2,
                                      int_t i, int_t j, int_t k,
                                      perlin_real_t d3, perlin_real_t d4, perlin_real_t d5, perlin_real_t d6)
{
    const terrain_coord_real_t baseX = (terrain_coord_real_t)d;
    const terrain_coord_real_t baseY = (terrain_coord_real_t)d1;
    const terrain_coord_real_t baseZ = (terrain_coord_real_t)d2;
    const terrain_coord_real_t scaleX = (terrain_coord_real_t)d3;
    const terrain_coord_real_t scaleY = (terrain_coord_real_t)d4;
    const terrain_coord_real_t scaleZ = (terrain_coord_real_t)d5;
    const terrain_coord_real_t coordX = (terrain_coord_real_t)xCoord;
    const terrain_coord_real_t coordY = (terrain_coord_real_t)yCoord;
    const terrain_coord_real_t coordZ = (terrain_coord_real_t)zCoord;

    if (j == 1)
    {
        int_t j3 = 0;
        perlin_real_t amp = (perlin_real_t)1.0f / d6;
        for (int_t i4 = 0; i4 < i; i4++)
        {
            terrain_coord_real_t d14 = baseX + (terrain_coord_real_t)i4 * scaleX + coordX;
            int_t j4 = floorPerlinCoord(d14);
            int_t k4 = j4 & 0xff;
            perlin_real_t fx = (perlin_real_t)(d14 - j4);
            perlin_real_t d17 = fx*fx*fx*(fx*(fx*6.0f-15.0f)+10.0f);
            for (int_t l4 = 0; l4 < k; l4++)
            {
                terrain_coord_real_t d19 = baseZ + (terrain_coord_real_t)l4 * scaleZ + coordZ;
                int_t j5 = floorPerlinCoord(d19);
                int_t l5 = j5 & 0xff;
                perlin_real_t fz = (perlin_real_t)(d19 - j5);
                perlin_real_t d21 = fz*fz*fz*(fz*(fz*6.0f-15.0f)+10.0f);
                int_t l  = permutations[k4] + 0;
                int_t j1 = permutations[l] + l5;
                int_t k1 = permutations[k4+1] + 0;
                int_t l1 = permutations[k1] + l5;
                perlin_real_t d9 = lerp(d17, getBlockMetadata(permutations[j1],fx,fz), grad(permutations[l1],fx-1.0f,0.0f,fz));
                perlin_real_t d11 = lerp(d17, grad(permutations[j1+1],fx,0.0f,fz-1.0f), grad(permutations[l1+1],fx-1.0f,0.0f,fz-1.0f));
                ad[j3++] += (terrain_noise_real_t)(lerp(d21, d9, d11) * amp);
            }
        }
        return;
    }
    int_t i1 = 0;
    perlin_real_t amp = (perlin_real_t)1.0f / d6;
    int_t i2 = -1;
    perlin_real_t d13=0, d15=0, d16=0, d18=0;

    // The Y (and Z) lattice cell, fraction and fade only depend on the row
    // index, yet the loop below recomputed them for every column: 17 distinct
    // Y values computed 25 times per octave for a chunk's density field. They
    // are worked out once here with the very same expressions and reused, so
    // every value -- and the terrain -- is bit-for-bit what it was.
    constexpr int_t kCachedAxis = 64;
    if (j <= kCachedAxis && k <= kCachedAxis)
    {
        int_t cellY[kCachedAxis];
        perlin_real_t fracY[kCachedAxis];
        perlin_real_t fadeY[kCachedAxis];
        for (int_t i7 = 0; i7 < j; i7++)
        {
            terrain_coord_real_t d26 = baseY + (terrain_coord_real_t)i7 * scaleY + coordY;
            int_t j7 = floorPerlinCoord(d26);
            cellY[i7] = j7 & 0xff;
            perlin_real_t fy = (perlin_real_t)(d26 - j7);
            fracY[i7] = fy;
            fadeY[i7] = fy*fy*fy*(fy*(fy*6.0f-15.0f)+10.0f);
        }
        int_t cellZ[kCachedAxis];
        perlin_real_t fracZ[kCachedAxis];
        perlin_real_t fadeZ[kCachedAxis];
        for (int_t j6 = 0; j6 < k; j6++)
        {
            terrain_coord_real_t d24 = baseZ + (terrain_coord_real_t)j6 * scaleZ + coordZ;
            int_t k6 = floorPerlinCoord(d24);
            cellZ[j6] = k6 & 0xff;
            perlin_real_t fz = (perlin_real_t)(d24 - k6);
            fracZ[j6] = fz;
            fadeZ[j6] = fz*fz*fz*(fz*(fz*6.0f-15.0f)+10.0f);
        }
        for (int_t i5 = 0; i5 < i; i5++)
        {
            terrain_coord_real_t d20 = baseX + (terrain_coord_real_t)i5 * scaleX + coordX;
            int_t k5 = floorPerlinCoord(d20);
            int_t i6 = k5 & 0xff;
            perlin_real_t fx = (perlin_real_t)(d20 - k5);
            perlin_real_t d22 = fx*fx*fx*(fx*(fx*6.0f-15.0f)+10.0f);
            for (int_t j6 = 0; j6 < k; j6++)
            {
                const int_t l6 = cellZ[j6];
                const perlin_real_t fz = fracZ[j6];
                const perlin_real_t d25 = fadeZ[j6];
                for (int_t i7 = 0; i7 < j; i7++)
                {
                    const int_t k7 = cellY[i7];
                    const perlin_real_t fy = fracY[i7];
                    const perlin_real_t d27 = fadeY[i7];
                    if (i7 == 0 || k7 != i2)
                    {
                        i2 = k7;
                        int_t j2 = permutations[i6]+k7, k2=permutations[j2]+l6, l2=permutations[j2+1]+l6;
                        int_t i3 = permutations[i6+1]+k7, k3=permutations[i3]+l6, l3=permutations[i3+1]+l6;
                        d13 = lerp(d22, grad(permutations[k2],fx,fy,fz), grad(permutations[k3],fx-1.0f,fy,fz));
                        d15 = lerp(d22, grad(permutations[l2],fx,fy-1.0f,fz), grad(permutations[l3],fx-1.0f,fy-1.0f,fz));
                        d16 = lerp(d22, grad(permutations[k2+1],fx,fy,fz-1.0f), grad(permutations[k3+1],fx-1.0f,fy,fz-1.0f));
                        d18 = lerp(d22, grad(permutations[l2+1],fx,fy-1.0f,fz-1.0f), grad(permutations[l3+1],fx-1.0f,fy-1.0f,fz-1.0f));
                    }
                    ad[i1++] += (terrain_noise_real_t)(lerp(d25, lerp(d27,d13,d15), lerp(d27,d16,d18)) * amp);
                }
            }
        }
        return;
    }

    for (int_t i5 = 0; i5 < i; i5++)
    {
        terrain_coord_real_t d20 = baseX + (terrain_coord_real_t)i5 * scaleX + coordX;
        int_t k5 = floorPerlinCoord(d20);
        int_t i6 = k5 & 0xff;
        perlin_real_t fx = (perlin_real_t)(d20 - k5);
        perlin_real_t d22 = fx*fx*fx*(fx*(fx*6.0f-15.0f)+10.0f);
        for (int_t j6 = 0; j6 < k; j6++)
        {
            terrain_coord_real_t d24 = baseZ + (terrain_coord_real_t)j6 * scaleZ + coordZ;
            int_t k6 = floorPerlinCoord(d24);
            int_t l6 = k6 & 0xff;
            perlin_real_t fz = (perlin_real_t)(d24 - k6);
            perlin_real_t d25 = fz*fz*fz*(fz*(fz*6.0f-15.0f)+10.0f);
            for (int_t i7 = 0; i7 < j; i7++)
            {
                terrain_coord_real_t d26 = baseY + (terrain_coord_real_t)i7 * scaleY + coordY;
                int_t j7 = floorPerlinCoord(d26);
                int_t k7 = j7 & 0xff;
                perlin_real_t fy = (perlin_real_t)(d26 - j7);
                perlin_real_t d27 = fy*fy*fy*(fy*(fy*6.0f-15.0f)+10.0f);
                if (i7 == 0 || k7 != i2)
                {
                    i2 = k7;
                    int_t j2 = permutations[i6]+k7, k2=permutations[j2]+l6, l2=permutations[j2+1]+l6;
                    int_t i3 = permutations[i6+1]+k7, k3=permutations[i3]+l6, l3=permutations[i3+1]+l6;
                    d13 = lerp(d22, grad(permutations[k2],fx,fy,fz), grad(permutations[k3],fx-1.0f,fy,fz));
                    d15 = lerp(d22, grad(permutations[l2],fx,fy-1.0f,fz), grad(permutations[l3],fx-1.0f,fy-1.0f,fz));
                    d16 = lerp(d22, grad(permutations[k2+1],fx,fy,fz-1.0f), grad(permutations[k3+1],fx-1.0f,fy,fz-1.0f));
                    d18 = lerp(d22, grad(permutations[l2+1],fx,fy-1.0f,fz-1.0f), grad(permutations[l3+1],fx-1.0f,fy-1.0f,fz-1.0f));
                }
                ad[i1++] += (terrain_noise_real_t)(lerp(d25, lerp(d27,d13,d15), lerp(d27,d16,d18)) * amp);
            }
        }
    }
}

#if !PLATFORM_FLOAT_TERRAIN_NOISE
// getCanSpawnHere() for the 5 x 17 x 5 density grid, only at the levels the caller needs (buzon
// 250, from 1.7.10's Terrain1710 populateField). Every value written is the one getCanSpawnHere
// adds: the axis terms use the same expressions as its cached-axis branch, and its edge cache is
// kept exactly -- the four x-lerped edges are worked out at the FIRST level of each run of equal Y
// cells, with that level's fy, and reused by the rest of the run, also when that first level
// itself is not needed.
void NoiseGeneratorPerlin::populateField(double *out, bool add, const unsigned *need, double x0, double z0,
                                         double sx, double sy, double sz, double amp) const
{
    int_t cellX[FIELD_SIDE], cellZ[FIELD_SIDE], cellY[FIELD_LEVELS];
    double fracX[FIELD_SIDE], fadeX[FIELD_SIDE], fracZ[FIELD_SIDE], fadeZ[FIELD_SIDE];
    double fracY[FIELD_LEVELS], fadeY[FIELD_LEVELS];
    for (int_t i = 0; i < FIELD_SIDE; ++i)
    {
        const double dx = x0 + (double)i * sx + xCoord;
        const int_t fx0 = MathHelper::floor_double(dx);
        cellX[i] = fx0 & 0xff;
        const double fx = dx - fx0;
        fracX[i] = fx;
        fadeX[i] = fx*fx*fx*(fx*(fx*6.0f-15.0f)+10.0f);
        const double dz = z0 + (double)i * sz + zCoord;
        const int_t fz0 = MathHelper::floor_double(dz);
        cellZ[i] = fz0 & 0xff;
        const double fz = dz - fz0;
        fracZ[i] = fz;
        fadeZ[i] = fz*fz*fz*(fz*(fz*6.0f-15.0f)+10.0f);
    }
    for (int_t y = 0; y < FIELD_LEVELS; ++y)
    {
        const double dy = 0.0 + (double)y * sy + yCoord;
        const int_t fy0 = MathHelper::floor_double(dy);
        cellY[y] = fy0 & 0xff;
        const double fy = dy - fy0;
        fracY[y] = fy;
        fadeY[y] = fy*fy*fy*(fy*(fy*6.0f-15.0f)+10.0f);
    }

    NoiseGeneratorPerlin &self = const_cast<NoiseGeneratorPerlin &>(*this); // grad/lerp are non-const members
    for (int_t i5 = 0; i5 < FIELD_SIDE; ++i5)
    {
        const int_t i6 = cellX[i5];
        const double fx = fracX[i5];
        const double d22 = fadeX[i5];
        for (int_t j6 = 0; j6 < FIELD_SIDE; ++j6)
        {
            double *column = out + (i5 * FIELD_SIDE + j6) * FIELD_LEVELS;
            const unsigned mask = need[i5 * FIELD_SIDE + j6];
            if (mask == 0)
                continue;
            const int_t l6 = cellZ[j6];
            const double fz = fracZ[j6];
            const double d25 = fadeZ[j6];
            double d13 = 0, d15 = 0, d16 = 0, d18 = 0;
            int_t i2 = -1;
            for (int_t i7 = 0; i7 < FIELD_LEVELS; ++i7)
            {
                const int_t k7 = cellY[i7];
                if (i7 == 0 || k7 != i2)
                {
                    // A new run starts here. Its edges are only needed if some level of it is.
                    int_t runEnd = i7 + 1;
                    while (runEnd < FIELD_LEVELS && cellY[runEnd] == k7)
                        ++runEnd;
                    const unsigned runBits = (runEnd >= 32 ? ~0u : ((1u << runEnd) - 1u)) & ~((1u << i7) - 1u);
                    i2 = k7;
                    if ((mask & runBits) == 0)
                    {
                        i7 = runEnd - 1;
                        continue;
                    }
                    const double fy = fracY[i7];
                    int_t j2 = permutations[i6]+k7, k2=permutations[j2]+l6, l2=permutations[j2+1]+l6;
                    int_t i3 = permutations[i6+1]+k7, k3=permutations[i3]+l6, l3=permutations[i3+1]+l6;
                    d13 = self.lerp(d22, self.grad(permutations[k2],fx,fy,fz), self.grad(permutations[k3],fx-1.0f,fy,fz));
                    d15 = self.lerp(d22, self.grad(permutations[l2],fx,fy-1.0f,fz), self.grad(permutations[l3],fx-1.0f,fy-1.0f,fz));
                    d16 = self.lerp(d22, self.grad(permutations[k2+1],fx,fy,fz-1.0f), self.grad(permutations[k3+1],fx-1.0f,fy,fz-1.0f));
                    d18 = self.lerp(d22, self.grad(permutations[l2+1],fx,fy-1.0f,fz-1.0f), self.grad(permutations[l3+1],fx-1.0f,fy-1.0f,fz-1.0f));
                }
                if ((mask & (1u << i7)) == 0)
                    continue;
                const double d27 = fadeY[i7];
                const double value = self.lerp(d25, self.lerp(d27,d13,d15), self.lerp(d27,d16,d18)) * amp;
                if (add)
                    column[i7] += value;
                else
                    column[i7] = value;
            }
        }
    }
}
#endif
