#pragma once

#include <memory>
#include <vector>

#include "NoiseBuffer.h"
#include "NoiseGenerator.h"
#include "java/Type.h"

class NoiseGeneratorPerlin;
class Random;

// net.minecraft.src.NoiseGeneratorOctaves
class NoiseGeneratorOctaves : public NoiseGenerator
{
public:
    // skipFineOctaves leaves out that many of the highest-frequency octaves when
    // sampling. Octave i contributes with weight 2^i, so the first few are the
    // cheapest to drop: the first four of sixteen are 15/65535 of the range.
    // Every octave's permutation table is still drawn from random so the seed
    // stream seen by later generators is unchanged.
    NoiseGeneratorOctaves(Random &random, int_t octaves, int_t skipFineOctaves = 0);
    ~NoiseGeneratorOctaves() override;

    TerrainNoiseBuffer &generateNoiseOctaves(TerrainNoiseBuffer &noise, double x, double y, double z,
                                             int_t sizeX, int_t sizeY, int_t sizeZ,
                                             double scaleX, double scaleY, double scaleZ);
    // Bit-identical octave-range form of generateNoiseOctaves() for sliced
    // console generation: evaluates octaves [max(firstOctave, octaveBegin),
    // min(octaves, octaveEnd)), zeroing noise only when resetBuffer is true.
    TerrainNoiseBuffer &generateNoiseOctavesRange(TerrainNoiseBuffer &noise, double x, double y, double z,
                                                  int_t sizeX, int_t sizeY, int_t sizeZ,
                                                  double scaleX, double scaleY, double scaleZ,
                                                  int_t octaveBegin, int_t octaveEnd, bool resetBuffer);
#if PLATFORM_FLOAT_TERRAIN_NOISE
    TerrainNoiseBuffer &generateNoiseOctavesFloat(TerrainNoiseBuffer &noise, terrain_coord_real_t x, terrain_coord_real_t y, terrain_coord_real_t z,
                                                  int_t sizeX, int_t sizeY, int_t sizeZ,
                                                  terrain_coord_real_t scaleX, terrain_coord_real_t scaleY, terrain_coord_real_t scaleZ);
    TerrainNoiseBuffer &generateNoiseOctavesFloatRange(TerrainNoiseBuffer &noise, terrain_coord_real_t x, terrain_coord_real_t y, terrain_coord_real_t z,
                                                       int_t sizeX, int_t sizeY, int_t sizeZ,
                                                       terrain_coord_real_t scaleX, terrain_coord_real_t scaleY, terrain_coord_real_t scaleZ,
                                                       int_t octaveBegin, int_t octaveEnd, bool resetBuffer);
#endif
    TerrainNoiseBuffer &getBiomeGenForCoords(TerrainNoiseBuffer &noise, int_t x, int_t z,
                                             int_t sizeX, int_t sizeZ,
                                             double scaleX, double scaleZ, double amplitudeScale);
#if PLATFORM_FLOAT_TERRAIN_NOISE
    TerrainNoiseBuffer &getBiomeGenForCoordsFloat(TerrainNoiseBuffer &noise, int_t x, int_t z,
                                                  int_t sizeX, int_t sizeZ,
                                                  terrain_coord_real_t scaleX, terrain_coord_real_t scaleZ,
                                                  terrain_coord_real_t amplitudeScale);
#endif

#if !PLATFORM_FLOAT_TERRAIN_NOISE
    // Octave `octave` alone of generateNoiseOctaves(x, 0, z, 5, 17, 5, sxz, sy, sxz), at the levels
    // set in need[column] (NoiseGeneratorPerlin::populateField). The caller adds the octaves in
    // the order generateNoiseOctaves does. False when this generator skips that octave.
    bool generateFieldOctave(int_t octave, double *out, bool add, const unsigned *need,
                             int_t x, int_t z, double sxz, double sy) const;
    int_t octaveCount() const { return octaves; }
    int_t firstSampledOctave() const { return firstOctave; }
#endif

private:
    std::vector<std::unique_ptr<NoiseGeneratorPerlin>> generatorCollection;
    int_t octaves;
    int_t firstOctave;
};
