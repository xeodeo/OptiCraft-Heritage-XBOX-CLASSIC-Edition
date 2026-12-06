// Reference dump of the Mojang 1.16.5 Nether AFTER biome decoration (features),
// run against the real 1.16.5 jar. Companion of NetherDump.java (terrain only).
//
// Terrain (noise + surface + bedrock + carvers) is built like NetherDump for
// the area plus a 2-chunk margin. Then every chunk of the area is decorated, in
// z-major / x-minor order, by the jar's own ConfiguredFeatures with the seeds
// of ChunkGenerator.applyBiomeDecoration / Biome.generate. Structures are left
// out (none is generated), but their feature-seed indices are kept, as the
// jar does. The level the features see is a java.lang.reflect.Proxy of
// WorldGenLevel over the ProtoChunks (WorldGenRegion needs a ServerLevel):
// reads/writes go to the chunks, light is 0 (FEATURES runs before LIGHT),
// heightmaps are computed from the blocks, scheduled ticks are dropped.
//
//   NetherDecorDump <seed> <out.bin> [chunkMin=-8] [chunkCount=16]
//   NetherDecorDump list            (prints the feature lists per biome/step)
//
// Output: like NetherDump ("N165" header + biome + 128 palette bytes per column,
// z-major), with the bigger palette below.
import java.io.*;
import java.lang.reflect.*;
import java.util.*;
import java.util.function.Predicate;
import java.util.function.Supplier;

import net.minecraft.SharedConstants;
import net.minecraft.core.BlockPos;
import net.minecraft.core.Registry;
import net.minecraft.core.RegistryAccess;
import net.minecraft.server.Bootstrap;
import net.minecraft.world.level.ChunkPos;
import net.minecraft.world.level.StructureFeatureManager;
import net.minecraft.world.level.WorldGenLevel;
import net.minecraft.world.level.biome.Biome;
import net.minecraft.world.level.biome.BiomeManager;
import net.minecraft.world.level.biome.FuzzyOffsetBiomeZoomer;
import net.minecraft.world.level.biome.MultiNoiseBiomeSource;
import net.minecraft.world.level.block.Blocks;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.level.chunk.ProtoChunk;
import net.minecraft.world.level.chunk.UpgradeData;
import net.minecraft.world.level.levelgen.GenerationStep;
import net.minecraft.world.level.levelgen.Heightmap;
import net.minecraft.world.level.levelgen.NoiseBasedChunkGenerator;
import net.minecraft.world.level.levelgen.NoiseGeneratorSettings;
import net.minecraft.world.level.levelgen.WorldgenRandom;
import net.minecraft.world.level.levelgen.feature.ConfiguredFeature;
import net.minecraft.world.level.levelgen.feature.StructureFeature;
import net.minecraft.world.level.levelgen.synth.SurfaceNoise;

public class NetherDecorDump {
    // Same order as Nether1165::Block in Nether1165Generator.h.
    static final String[] PALETTE = {
        "air", "netherrack", "lava", "bedrock", "soul_sand", "soul_soil", "gravel", "blackstone",
        "basalt", "crimson_nylium", "warped_nylium", "magma_block", "nether_wart_block", "warped_wart_block",
        "fire", "soul_fire", "glowstone", "brown_mushroom", "red_mushroom", "nether_quartz_ore", "nether_gold_ore",
        "ancient_debris", "crimson_roots", "warped_roots", "nether_sprouts", "crimson_fungus", "warped_fungus",
        "crimson_stem", "warped_stem", "shroomlight", "weeping_vines", "weeping_vines_plant", "twisting_vines",
        "twisting_vines_plant"
    };
    static final Map<String, Integer> unknown = new TreeMap<>();

    static int paletteOf(BlockState s) {
        if (s.isAir()) return 0;
        String n = Registry.BLOCK.getKey(s.getBlock()).getPath();
        for (int i = 1; i < PALETTE.length; i++) if (PALETTE[i].equals(n)) return i;
        unknown.merge(n, 1, Integer::sum);
        return 255;
    }

    static final Map<Long, ProtoChunk> chunks = new HashMap<>();
    static long outsideReads, outsideWrites, highBlocks;

    static ProtoChunk chunkAt(int x, int z) {
        return chunks.get(ChunkPos.asLong(x >> 4, z >> 4));
    }

    static BlockState get(BlockPos p) {
        if (p.getY() < 0 || p.getY() >= 256) return Blocks.VOID_AIR.defaultBlockState();
        ProtoChunk c = chunkAt(p.getX(), p.getZ());
        if (c == null) { outsideReads++; return Blocks.AIR.defaultBlockState(); }
        return c.getBlockState(p);
    }

    static boolean set(BlockPos p, BlockState s) {
        if (p.getY() < 0 || p.getY() >= 256) return false;
        ProtoChunk c = chunkAt(p.getX(), p.getZ());
        if (c == null) { outsideWrites++; return false; }
        if (p.getY() >= 128 && !s.isAir()) highBlocks++;
        c.setBlockState(p, s, false);
        return true;
    }

    static int height(Heightmap.Types type, int x, int z) {
        Predicate<BlockState> opaque = type.isOpaque();
        BlockPos.MutableBlockPos p = new BlockPos.MutableBlockPos();
        for (int y = 255; y >= 0; y--)
            if (opaque.test(get(p.set(x, y, z)))) return y + 1;
        return 0;
    }

    static Object level(long seed) {
        InvocationHandler ticks = (proxy, m, a) -> m.getReturnType() == boolean.class ? false : null;
        Object tickList = Proxy.newProxyInstance(NetherDecorDump.class.getClassLoader(),
            new Class<?>[] {net.minecraft.world.level.TickList.class}, ticks);
        InvocationHandler h = new InvocationHandler() {
            public Object invoke(Object proxy, Method m, Object[] a) throws Throwable {
                switch (m.getName()) {
                    case "getBlockState": return get((BlockPos) a[0]);
                    case "getFluidState": return get((BlockPos) a[0]).getFluidState();
                    case "setBlock": return set((BlockPos) a[0], (BlockState) a[1]);
                    case "removeBlock": return set((BlockPos) a[0], Blocks.AIR.defaultBlockState());
                    case "destroyBlock": return set((BlockPos) a[0], Blocks.AIR.defaultBlockState());
                    case "isStateAtPosition": return ((Predicate<BlockState>) a[1]).test(get((BlockPos) a[0]));
                    case "getSeed": return seed;
                    case "getHeight":
                        if (a != null && a.length == 3) return height((Heightmap.Types) a[0], (Integer) a[1], (Integer) a[2]);
                        break;
                    case "getHeightmapPos": {
                        BlockPos p = (BlockPos) a[1];
                        return new BlockPos(p.getX(), height((Heightmap.Types) a[0], p.getX(), p.getZ()), p.getZ());
                    }
                    case "getMaxBuildHeight": return 256;
                    case "getRawBrightness": return 0;
                    case "getLiquidTicks": case "getBlockTicks": return tickList;
                    case "hashCode": return System.identityHashCode(proxy);
                    case "equals": return proxy == a[0];
                    case "toString": return "NetherDecorDump.level";
                }
                if (m.isDefault()) return InvocationHandler.invokeDefault(proxy, m, a);
                throw new UnsupportedOperationException("level." + m.getName() + Arrays.toString(m.getParameterTypes()));
            }
        };
        return Proxy.newProxyInstance(NetherDecorDump.class.getClassLoader(), new Class<?>[] {WorldGenLevel.class}, h);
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

    // The jar's static tags (BlockTags.BASE_STONE_NETHER, FluidTags.LAVA...)
    // are only bound when a server loads its data packs. Bind them from the
    // vanilla tag files inside the jar, resolving "#tag" references.
    static <T> net.minecraft.tags.TagCollection<T> loadTags(String folder, Registry<T> reg) throws IOException {
        Map<String, List<String>> raw = new HashMap<>();
        java.net.URL root = NetherDecorDump.class.getClassLoader().getResource("data/minecraft/tags/" + folder + "/");
        java.nio.file.FileSystem fs = null;
        java.nio.file.Path dir;
        try {
            java.net.URI uri = root.toURI();
            if (uri.getScheme().equals("jar")) {
                fs = java.nio.file.FileSystems.newFileSystem(uri, Collections.emptyMap());
                dir = fs.getPath("data/minecraft/tags/" + folder);
            } else dir = java.nio.file.Paths.get(uri);
        } catch (java.net.URISyntaxException e) { throw new IOException(e); }
        try (java.util.stream.Stream<java.nio.file.Path> files = java.nio.file.Files.walk(dir)) {
            for (java.nio.file.Path f : (Iterable<java.nio.file.Path>) files::iterator) {
                String name = dir.relativize(f).toString().replace(java.io.File.separatorChar, '/');
                if (!name.endsWith(".json")) continue;
                com.google.gson.JsonObject o = new com.google.gson.JsonParser().parse(
                    new String(java.nio.file.Files.readAllBytes(f), "UTF-8")).getAsJsonObject();
                List<String> values = new ArrayList<>();
                for (com.google.gson.JsonElement e : o.getAsJsonArray("values"))
                    values.add(e.isJsonObject() ? e.getAsJsonObject().get("id").getAsString() : e.getAsString());
                raw.put("minecraft:" + name.substring(0, name.length() - 5), values);
            }
        }
        if (fs != null) fs.close();
        Map<net.minecraft.resources.ResourceLocation, net.minecraft.tags.Tag<T>> tags = new HashMap<>();
        for (String id : raw.keySet()) {
            Set<T> set = new LinkedHashSet<>();
            resolveTag(id, raw, reg, set, new HashSet<>());
            tags.put(new net.minecraft.resources.ResourceLocation(id), net.minecraft.tags.SetTag.create(set));
        }
        return net.minecraft.tags.TagCollection.of(tags);
    }

    static <T> void resolveTag(String id, Map<String, List<String>> raw, Registry<T> reg, Set<T> out, Set<String> seen) {
        if (!seen.add(id)) return;
        for (String v : raw.get(id)) {
            if (v.startsWith("#")) resolveTag(v.substring(1), raw, reg, out, seen);
            else out.add(reg.get(new net.minecraft.resources.ResourceLocation(v)));
        }
    }

    @SuppressWarnings("unchecked")
    public static void main(String[] args) throws Exception {
        SharedConstants.getCurrentVersion();
        Bootstrap.bootStrap();
        net.minecraft.tags.StaticTags.resetAll(net.minecraft.tags.TagContainer.of(
            loadTags("blocks", Registry.BLOCK), net.minecraft.tags.TagCollection.empty(),
            loadTags("fluids", Registry.FLUID), net.minecraft.tags.TagCollection.empty()));
        RegistryAccess.RegistryHolder access = RegistryAccess.builtin();
        Registry<Biome> biomes = access.registryOrThrow(Registry.BIOME_REGISTRY);
        Registry<NoiseGeneratorSettings> settings = access.registryOrThrow(Registry.NOISE_GENERATOR_SETTINGS_REGISTRY);

        Field byStep = Biome.class.getDeclaredField("structuresByStep");
        byStep.setAccessible(true);
        int steps = GenerationStep.Decoration.values().length;

        if (args[0].equals("list")) {
            Biome any = biomes.get(new net.minecraft.resources.ResourceLocation("nether_wastes"));
            Map<Integer, List<StructureFeature<?>>> st = (Map<Integer, List<StructureFeature<?>>>) byStep.get(any);
            for (int s = 0; s < steps; s++)
                System.out.println("step " + s + " " + GenerationStep.Decoration.values()[s] + ": structures " + st.getOrDefault(s, Collections.emptyList()).size());
            for (String name : new String[] {"nether_wastes", "soul_sand_valley", "crimson_forest", "warped_forest", "basalt_deltas"}) {
                Biome b = biomes.get(new net.minecraft.resources.ResourceLocation(name));
                List<List<Supplier<ConfiguredFeature<?, ?>>>> f = b.getGenerationSettings().features();
                System.out.println(name);
                for (int s = 0; s < f.size(); s++)
                    for (Supplier<ConfiguredFeature<?, ?>> cf : f.get(s))
                        System.out.println("  " + s + " " + access.registryOrThrow(Registry.CONFIGURED_FEATURE_REGISTRY).getKey(cf.get()));
            }
            return;
        }

        if (args[0].equals("props")) {
            // Block predicates the C++ features use, read from the jar.
            String[] extra = {"cave_air", "nether_bricks", "nether_brick_fence", "nether_brick_stairs", "nether_wart",
                "chest", "spawner", "water", "obsidian", "stone"};
            String[] plants = {"fire", "soul_fire", "brown_mushroom", "red_mushroom", "crimson_roots", "warped_roots",
                "nether_sprouts", "crimson_fungus", "warped_fungus"};
            List<String> names = new ArrayList<>(Arrays.asList(PALETTE));
            names.addAll(Arrays.asList(extra));
            System.out.println("block air replaceable plant solidRender sturdyUp motionBlocking nylium | canSurvive on it: " + String.join(" ", plants));
            for (String n : names) {
                net.minecraft.world.level.block.Block b = Registry.BLOCK.get(new net.minecraft.resources.ResourceLocation(n));
                BlockState st = b.defaultBlockState();
                // One-block level: the tested block at y=64, air elsewhere.
                chunks.clear();
                ProtoChunk c = new ProtoChunk(new ChunkPos(0, 0), UpgradeData.EMPTY);
                chunks.put(ChunkPos.asLong(0, 0), c);
                BlockPos at = new BlockPos(8, 64, 8);
                c.setBlockState(at, st, false);
                WorldGenLevel lv = (WorldGenLevel) level(0L);
                StringBuilder sb = new StringBuilder();
                sb.append(n).append(' ').append(st.isAir() ? 1 : 0).append(' ')
                    .append(st.getMaterial().isReplaceable() ? 1 : 0).append(' ')
                    .append(st.getMaterial() == net.minecraft.world.level.material.Material.PLANT ? 1 : 0).append(' ')
                    .append(st.isSolidRender(lv, at) ? 1 : 0).append(' ')
                    .append(st.isFaceSturdy(lv, at, net.minecraft.core.Direction.UP) ? 1 : 0).append(' ')
                    .append(Heightmap.Types.MOTION_BLOCKING.isOpaque().test(st) ? 1 : 0).append(' ')
                    .append(st.is(net.minecraft.tags.BlockTags.NYLIUM) ? 1 : 0).append(" |");
                for (String pn : plants) {
                    BlockState ps = Registry.BLOCK.get(new net.minecraft.resources.ResourceLocation(pn)).defaultBlockState();
                    sb.append(' ').append(ps.canSurvive(lv, at.above()) ? 1 : 0);
                }
                System.out.println(sb);
            }
            return;
        }
        long seed = Long.parseLong(args[0]);
        String out = args[1];
        int chunkMin = args.length > 2 ? Integer.parseInt(args[2]) : -8;
        int chunkCount = args.length > 3 ? Integer.parseInt(args[3]) : 16;
        final int margin = 2;

        MultiNoiseBiomeSource source = MultiNoiseBiomeSource.Preset.NETHER.biomeSource(biomes, seed);
        Supplier<NoiseGeneratorSettings> nether = () -> settings.getOrThrow(NoiseGeneratorSettings.NETHER);
        NoiseBasedChunkGenerator gen = new NoiseBasedChunkGenerator(source, seed, nether);
        BiomeManager biomeManager = new BiomeManager(source, BiomeManager.obfuscateSeed(seed), FuzzyOffsetBiomeZoomer.INSTANCE);
        StructureFeatureManager noStructures = new StructureFeatureManager(null, null) {
            @Override
            public java.util.stream.Stream startsForFeature(net.minecraft.core.SectionPos pos, StructureFeature<?> f) {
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

        long t0 = System.nanoTime();
        // Terrain, as NetherDump.
        for (int cz = chunkMin - margin; cz < chunkMin + chunkCount + margin; cz++) {
            for (int cx = chunkMin - margin; cx < chunkMin + chunkCount + margin; cx++) {
                ProtoChunk chunk = new ProtoChunk(new ChunkPos(cx, cz), UpgradeData.EMPTY);
                gen.createBiomes(biomes, chunk);
                gen.fillFromNoise(null, noStructures, chunk);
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
                gen.applyCarvers(seed, biomeManager, chunk, GenerationStep.Carving.AIR);
                gen.applyCarvers(seed, biomeManager, chunk, GenerationStep.Carving.LIQUID);
                chunks.put(ChunkPos.asLong(cx, cz), chunk);
            }
        }
        long t1 = System.nanoTime();

        // Decoration: ChunkGenerator.applyBiomeDecoration + Biome.generate
        // without structure starts.
        WorldGenLevel level = (WorldGenLevel) level(seed);
        for (int cz = chunkMin; cz < chunkMin + chunkCount; cz++) {
            for (int cx = chunkMin; cx < chunkMin + chunkCount; cx++) {
                int x0 = cx * 16, z0 = cz * 16;
                BlockPos origin = new BlockPos(x0, 0, z0);
                Biome biome = source.getNoiseBiome((cx << 2) + 2, 2, (cz << 2) + 2);
                WorldgenRandom random = new WorldgenRandom();
                long decorationSeed = random.setDecorationSeed(seed, x0, z0);
                Map<Integer, List<StructureFeature<?>>> st = (Map<Integer, List<StructureFeature<?>>>) byStep.get(biome);
                List<List<Supplier<ConfiguredFeature<?, ?>>>> features = biome.getGenerationSettings().features();
                for (int step = 0; step < steps; step++) {
                    int index = st.getOrDefault(step, Collections.emptyList()).size();
                    if (features.size() > step) {
                        for (Supplier<ConfiguredFeature<?, ?>> f : features.get(step)) {
                            random.setFeatureSeed(decorationSeed, index, step);
                            f.get().place(level, gen, random, origin);
                            index++;
                        }
                    }
                }
            }
        }
        long t2 = System.nanoTime();

        int size = chunkCount * 16;
        byte[] data = new byte[size * size * 129];
        BlockPos.MutableBlockPos pos = new BlockPos.MutableBlockPos();
        for (int az = 0; az < size; az++) {
            for (int ax = 0; ax < size; ax++) {
                int x = chunkMin * 16 + ax, z = chunkMin * 16 + az;
                int off = (az * size + ax) * 129;
                data[off] = (byte) biomeId(biomes, biomeManager.getBiome(pos.set(x, 64, z)));
                for (int y = 0; y < 128; y++)
                    data[off + 1 + y] = (byte) paletteOf(get(pos.set(x, y, z)));
            }
        }
        try (DataOutputStream o = new DataOutputStream(new BufferedOutputStream(new FileOutputStream(out)))) {
            o.writeBytes("N165");
            o.writeLong(Long.reverseBytes(seed));
            o.writeInt(Integer.reverseBytes(chunkMin));
            o.writeInt(Integer.reverseBytes(chunkCount));
            o.write(data);
        }
        System.out.printf("seed %d: terrain %.1f ms, decoration %d chunks %.1f ms (%.2f ms/chunk), outside reads %d writes %d, blocks above 127: %d, unknown=%s%n",
            seed, (t1 - t0) / 1e6, chunkCount * chunkCount, (t2 - t1) / 1e6, (t2 - t1) / 1e6 / (chunkCount * chunkCount),
            outsideReads, outsideWrites, highBlocks, unknown);
    }
}
