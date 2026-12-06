// Reference dump of the Mojang 1.16.5 Nether, run against the real 1.16.5 jar
// (mcp-diff/mc1165-named.jar = client.jar remapped to Mojang names, plus the
// libraries listed in mcp-diff/v1165/1.16.5.json). See run_java.ps1.
//
// For every column of a 512x512 area (chunks -16..15 on both axes) it writes:
//   - the biome the 1.16.5 BiomeManager (FuzzyOffsetBiomeZoomer) returns at y=64,
//   - the 128 blocks of the column after NOISE + SURFACE (+bedrock) + CARVERS,
//     as the small palette below.
// Structures are left out (empty StructureFeatureManager): the only structure
// that reshapes 1.16.5 Nether terrain is the soul sand valley fossil, which is
// a structure and is compared separately.
//
// The surface loop is copied from NoiseBasedChunkGenerator.buildSurfaceAndBedrock
// because that method needs a WorldGenRegion (ServerLevel). Everything it calls
// (surface noise, Biome.buildSurfaceAt, the surface builders, setBedrock, the
// BiomeManager) is the jar's own code, reached through reflection.
//
// Output (little endian): magic "N165", seed (long), then 512*512 records in
// z-major/x-minor order: biome byte (23..27 like our port), 128 palette bytes.
import java.io.*;
import java.lang.reflect.*;
import java.util.*;
import java.util.function.Supplier;

import net.minecraft.SharedConstants;
import net.minecraft.core.BlockPos;
import net.minecraft.core.Registry;
import net.minecraft.core.RegistryAccess;
import net.minecraft.server.Bootstrap;
import net.minecraft.world.level.ChunkPos;
import net.minecraft.world.level.StructureFeatureManager;
import net.minecraft.world.level.biome.Biome;
import net.minecraft.world.level.biome.BiomeManager;
import net.minecraft.world.level.biome.FuzzyOffsetBiomeZoomer;
import net.minecraft.world.level.biome.MultiNoiseBiomeSource;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.level.chunk.ProtoChunk;
import net.minecraft.world.level.chunk.UpgradeData;
import net.minecraft.world.level.levelgen.GenerationStep;
import net.minecraft.world.level.levelgen.Heightmap;
import net.minecraft.world.level.levelgen.NoiseBasedChunkGenerator;
import net.minecraft.world.level.levelgen.NoiseGeneratorSettings;
import net.minecraft.world.level.levelgen.WorldgenRandom;
import net.minecraft.world.level.levelgen.synth.SurfaceNoise;

public class NetherDump {
    static final String[] PALETTE = {
        "air", "netherrack", "lava", "bedrock", "soul_sand", "soul_soil", "gravel", "blackstone",
        "basalt", "crimson_nylium", "warped_nylium", "magma_block", "nether_wart_block", "warped_wart_block"
    };

    static int paletteOf(BlockState s, Map<String, Integer> unknown) {
        if (s.isAir()) return 0;
        String n = Registry.BLOCK.getKey(s.getBlock()).getPath();
        for (int i = 1; i < PALETTE.length; i++) if (PALETTE[i].equals(n)) return i;
        unknown.merge(n, 1, Integer::sum);
        return 255;
    }

    static int biomeId(Registry<Biome> reg, Biome b) {
        switch (reg.getKey(b).getPath()) {
            case "nether_wastes": return 23;
            case "soul_sand_valley": return 24;
            case "crimson_forest": return 25;
            case "warped_forest": return 26;
            case "basalt_deltas": return 27;
            default: return 0;
        }
    }

    public static void main(String[] args) throws Exception {
        long seed = Long.parseLong(args[0]);
        String out = args[1];
        int chunkMin = args.length > 2 ? Integer.parseInt(args[2]) : -16;
        int chunkCount = args.length > 3 ? Integer.parseInt(args[3]) : 32;
        // Debug only: "nocarve" stops after SURFACE + bedrock.
        boolean carve = !(args.length > 4 && args[4].equals("nocarve"));
        SharedConstants.getCurrentVersion();
        Bootstrap.bootStrap();
        RegistryAccess.RegistryHolder access = RegistryAccess.builtin();
        Registry<Biome> biomes = access.registryOrThrow(Registry.BIOME_REGISTRY);
        Registry<NoiseGeneratorSettings> settings = access.registryOrThrow(Registry.NOISE_GENERATOR_SETTINGS_REGISTRY);
        MultiNoiseBiomeSource source = MultiNoiseBiomeSource.Preset.NETHER.biomeSource(biomes, seed);
        Supplier<NoiseGeneratorSettings> nether = () -> settings.getOrThrow(NoiseGeneratorSettings.NETHER);
        NoiseBasedChunkGenerator gen = new NoiseBasedChunkGenerator(source, seed, nether);
        BiomeManager biomeManager = new BiomeManager(source, BiomeManager.obfuscateSeed(seed), FuzzyOffsetBiomeZoomer.INSTANCE);

        StructureFeatureManager noStructures = new StructureFeatureManager(null, null) {
            @Override
            public java.util.stream.Stream startsForFeature(net.minecraft.core.SectionPos pos, net.minecraft.world.level.levelgen.feature.StructureFeature<?> f) {
                return java.util.stream.Stream.empty();
            }
        };

        Field surfaceNoiseField = NoiseBasedChunkGenerator.class.getDeclaredField("surfaceNoise");
        surfaceNoiseField.setAccessible(true);
        SurfaceNoise surfaceNoise = (SurfaceNoise) surfaceNoiseField.get(gen);
        Method setBedrock = NoiseBasedChunkGenerator.class.getDeclaredMethod("setBedrock",
            net.minecraft.world.level.chunk.ChunkAccess.class, Random.class);
        setBedrock.setAccessible(true);
        BlockState defaultBlock = nether.get().getDefaultBlock();
        BlockState defaultFluid = nether.get().getDefaultFluid();
        int seaLevel = gen.getSeaLevel();

        int size = chunkCount * 16;
        byte[] data = new byte[size * size * 129];
        Map<String, Integer> unknown = new TreeMap<>();
        long t0 = System.nanoTime();
        for (int cz = chunkMin; cz < chunkMin + chunkCount; cz++) {
            for (int cx = chunkMin; cx < chunkMin + chunkCount; cx++) {
                ProtoChunk chunk = new ProtoChunk(new ChunkPos(cx, cz), UpgradeData.EMPTY);
                gen.createBiomes(biomes, chunk);
                gen.fillFromNoise(null, noStructures, chunk);

                // NoiseBasedChunkGenerator.buildSurfaceAndBedrock, verbatim but for the region.
                WorldgenRandom random = new WorldgenRandom();
                random.setBaseChunkSeed(cx, cz);
                int minX = cx << 4, minZ = cz << 4;
                BlockPos.MutableBlockPos pos = new BlockPos.MutableBlockPos();
                for (int lx = 0; lx < 16; lx++) {
                    for (int lz = 0; lz < 16; lz++) {
                        int x = minX + lx, z = minZ + lz;
                        int h = chunk.getHeight(Heightmap.Types.WORLD_SURFACE_WG, lx, lz) + 1;
                        double noise = surfaceNoise.getSurfaceNoiseValue(x * 0.0625, z * 0.0625, 0.0625, lx * 0.0625) * 15.0;
                        biomeManager.getBiome(pos.set(x, h, z)).buildSurfaceAt(random, chunk, x, z, h, noise,
                            defaultBlock, defaultFluid, seaLevel, seed);
                    }
                }
                setBedrock.invoke(gen, chunk, random);

                if (carve) {
                    gen.applyCarvers(seed, biomeManager, chunk, GenerationStep.Carving.AIR);
                    gen.applyCarvers(seed, biomeManager, chunk, GenerationStep.Carving.LIQUID);
                }

                for (int lz = 0; lz < 16; lz++) {
                    for (int lx = 0; lx < 16; lx++) {
                        int x = minX + lx, z = minZ + lz;
                        int ax = x - chunkMin * 16, az = z - chunkMin * 16;
                        int off = (az * size + ax) * 129;
                        data[off] = (byte) biomeId(biomes, biomeManager.getBiome(pos.set(x, 64, z)));
                        for (int y = 0; y < 128; y++)
                            data[off + 1 + y] = (byte) paletteOf(chunk.getBlockState(pos.set(x, y, z)), unknown);
                    }
                }
            }
        }
        long t1 = System.nanoTime();
        try (DataOutputStream o = new DataOutputStream(new BufferedOutputStream(new FileOutputStream(out)))) {
            o.writeBytes("N165");
            o.writeLong(Long.reverseBytes(seed));
            o.writeInt(Integer.reverseBytes(chunkMin));
            o.writeInt(Integer.reverseBytes(chunkCount));
            o.write(data);
        }
        System.out.printf("seed %d: %d chunks in %.1f ms (%.2f ms/chunk), unknown=%s%n", seed, chunkCount * chunkCount,
            (t1 - t0) / 1e6, (t1 - t0) / 1e6 / (chunkCount * chunkCount), unknown);
    }
}
