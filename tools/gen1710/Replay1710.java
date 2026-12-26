// Replays the console's population order against the real 1.7.10 jar and compares the per-section
// hashes the autotest build logs (ChunkProviderGenerate.cpp, XBOX_AUTOPILOT: "pop i j seed" before
// each populate, "dec cx cz h0..h7" once a chunk can no longer change). Never part of a build.
//
//   MAIN=Replay1710 sh run_java.sh <netlog.txt> [maxReport=40]
//
// The world is World made without its constructor (Unsafe), like Gen1710Dump, plus what
// population touches: lighting lists, tile entities, a chunk provider that generates on demand,
// and WorldServer's "immediate" scheduled updates that WorldGenLiquids relies on. Structures are
// off (mapFeaturesEnabled false): the console's are still 1.6.4, so chunks with them differ.
import net.minecraft.world.gen.structure.MapGenStructure;
import java.io.*;
import java.lang.reflect.Field;
import java.util.*;
import net.minecraft.block.Block;
import net.minecraft.block.BlockFalling;
import net.minecraft.init.Blocks;
import net.minecraft.world.SpawnerAnimals;
import net.minecraft.world.gen.feature.WorldGenDungeons;
import net.minecraft.world.gen.feature.WorldGenLakes;
import net.minecraft.block.material.Material;
import net.minecraft.entity.Entity;
import net.minecraft.entity.EnumCreatureType;
import net.minecraft.init.Bootstrap;
import net.minecraft.profiler.Profiler;
import net.minecraft.util.IProgressUpdate;
import net.minecraft.world.ChunkPosition;
import net.minecraft.world.World;
import net.minecraft.world.WorldProvider;
import net.minecraft.world.WorldSettings;
import net.minecraft.world.WorldSettings$GameType;
import net.minecraft.world.WorldType;
import net.minecraft.world.biome.BiomeGenBase;
import net.minecraft.world.chunk.Chunk;
import net.minecraft.world.chunk.IChunkProvider;
import net.minecraft.world.gen.ChunkProviderGenerate;
import net.minecraft.world.storage.WorldInfo;

public class Replay1710 {
    public static class ReplayWorld extends World {
        ReplayWorld() { super(null, null, (WorldProvider) null, (WorldSettings) null, null); }
        @Override protected IChunkProvider createChunkProvider() { return null; }
        @Override protected int getRenderDistanceChunks() { return 8; }
        @Override public Entity getEntityByID(int id) { return null; }
        // Animals spawned by populate do not change blocks; keep them out of the stub.
        @Override public boolean spawnEntityInWorld(Entity e) { return true; }

        @Override public int getHeightValue(int x, int z) {
            int h = super.getHeightValue(x, z);
            if (traceRand != null) {
                System.out.println(String.format("h %d %d %d %08x", x, z, h, ((PeekRandom) traceRand).peekInt()));
                StringBuilder cells = new StringBuilder("c ");
                for (int dy = -1; dy < 7; dy++)
                    for (int dz = -1; dz <= 1; dz++)
                        for (int dx = -1; dx <= 1; dx++)
                            cells.append(Block.getIdFromBlock(getBlock(x + dx, h + dy, z + dz))).append(',');
                System.out.println(cells);
                // Same as the console's "b" line: id:meta at h+1, h, h-1.
                System.out.println(String.format("b %d %d %d:%d %d:%d %d:%d", x, z,
                    Block.getIdFromBlock(getBlock(x, h + 1, z)), getBlockMetadata(x, h + 1, z),
                    Block.getIdFromBlock(getBlock(x, h, z)), getBlockMetadata(x, h, z),
                    Block.getIdFromBlock(getBlock(x, h - 1, z)), getBlockMetadata(x, h - 1, z)));
            }
            return h;
        }

        static int lightX = Integer.MIN_VALUE, lightY, lightZ;
        static String curPop = "";
        @Override public int getFullBlockLightValue(int x, int y, int z) {
            int v = super.getFullBlockLightValue(x, y, z);
            if (x == lightX && y == lightY && z == lightZ)
                System.out.println("light at target = " + v + " sky=" + super.canBlockSeeTheSky(x, y, z) + " during pop " + curPop
                    + " below=" + Block.getIdFromBlock(getBlock(x, y - 1, z)) + " here=" + Block.getIdFromBlock(getBlock(x, y, z)));
            return v;
        }

        @Override public boolean isAirBlock(int x, int y, int z) {
            boolean r = super.isAirBlock(x, y, z);
            if (x == lightX && z == lightZ && Math.abs(y - lightY) <= 1)
                System.out.println("isAir " + x + " " + y + " " + z + " = " + r + " during pop " + curPop);
            return r;
        }

        static int traceX = Integer.MIN_VALUE, traceY, traceZ;
        static int firstEvents = 0;
        static Random traceRand = null;
        static int traceChunkX = Integer.MIN_VALUE, traceChunkZ;
        static String lastSet = "";
        @Override public boolean setBlock(int x, int y, int z, Block b, int meta, int flags) {
            String prev = lastSet;
            if (traceRand != null) {
                int oid = Block.getIdFromBlock(getBlock(x, y, z)), om = getBlockMetadata(x, y, z);
                int nid = Block.getIdFromBlock(b);
                if (!(oid == nid && om == meta) && y >= 0 && y < 256)
                    System.out.println(String.format("t %d %d %d %d %d %08x", x, y, z, nid, meta, ((PeekRandom) traceRand).peekInt()));
            }
            if (Block.getIdFromBlock(b) == 52)
                System.out.println("spawner at " + x + " " + y + " " + z + " (chunk " + (x >> 4) + " " + (z >> 4) + ")");
            if (traceX != Integer.MIN_VALUE)
                lastSet = x + " " + y + " " + z + " old " + Block.getIdFromBlock(getBlock(x, y, z)) + ":" + getBlockMetadata(x, y, z)
                    + " new " + Block.getIdFromBlock(b) + ":" + meta;
            boolean r = super.setBlock(x, y, z, b, meta, flags);
            lastSet = prev;
            return r;
        }
        @Override public boolean setBlockMetadataWithNotify(int x, int y, int z, int meta, int flags) {
            if (traceX != Integer.MIN_VALUE && firstEvents < 0 && (meta & 8) != 0) {
                firstEvents++;
                System.out.println("first |8 at " + x + " " + y + " " + z + " from setBlock " + lastSet);
                new Throwable().printStackTrace(System.out);
            }
            if (x == traceX && y == traceY && z == traceZ)
                new Throwable("meta " + meta + " at " + x + " " + y + " " + z + " from setBlock " + lastSet).printStackTrace(System.out);
            return super.setBlockMetadataWithNotify(x, y, z, meta, flags);
        }

        @Override public void scheduleBlockUpdate(int x, int y, int z, Block b, int delay) {
            scheduleBlockUpdateWithPriority(x, y, z, b, delay, 0);
        }

        // WorldServer.scheduleBlockUpdateWithPriority (1.7.10:327-341), immediate branch only:
        // delayed ticks never run here, as none run on the console while it populates.
        @Override public void scheduleBlockUpdateWithPriority(int x, int y, int z, Block b, int delay, int prio) {
            if (scheduledUpdatesAreImmediate && b.getMaterial() != Material.air && b.requiresUpdates()) {
                if (checkChunksExist(x - 8, y - 8, z - 8, x + 8, y + 8, z + 8)) {
                    Block here = getBlock(x, y, z);
                    if (here.getMaterial() != Material.air && here == b)
                        here.updateTick(this, x, y, z, rand);
                }
            }
        }
    }

    static class MapProvider implements IChunkProvider {
        final Map<Long, Chunk> chunks = new HashMap<>();
        ChunkProviderGenerate gen;
        static long key(int x, int z) { return ((long) x << 32) ^ (z & 0xffffffffL); }
        public boolean chunkExists(int x, int z) { return chunks.containsKey(key(x, z)); }
        public Chunk provideChunk(int x, int z) {
            Chunk c = chunks.get(key(x, z));
            if (c == null) {
                c = gen.provideChunk(x, z);
                chunks.put(key(x, z), c);
                c.onChunkLoad();
            }
            return c;
        }
        public Chunk loadChunk(int x, int z) { return provideChunk(x, z); }
        public void populate(IChunkProvider p, int x, int z) {}
        public boolean saveChunks(boolean b, IProgressUpdate u) { return true; }
        public boolean unloadQueuedChunks() { return false; }
        public boolean canSave() { return false; }
        public String makeString() { return "replay"; }
        public List getPossibleCreatures(EnumCreatureType t, int x, int y, int z) { return null; }
        public ChunkPosition findClosestStructure(World w, String s, int x, int y, int z) { return null; }
        public int getLoadedChunkCount() { return chunks.size(); }
        public void recreateStructures(int x, int z) {}
        public void saveExtraData() {}
    }

    static void set(Object o, String name, Object v) throws Exception {
        Field f = World.class.getDeclaredField(name);
        f.setAccessible(true);
        f.set(o, v);
    }

    // java.util.Random with the same sequence, whose next nextInt() can be read without
    // drawing it (the JDK no longer lets reflection reach Random.seed).
    static class PeekRandom extends Random {
        static final long MASK = (1L << 48) - 1;
        long s; // no initializer: Random's constructor already called setSeed
        @Override public synchronized void setSeed(long seed) {
            s = (seed ^ 0x5DEECE66DL) & MASK;
            super.setSeed(seed);
        }
        @Override protected int next(int bits) {
            s = (s * 0x5DEECE66DL + 0xBL) & MASK;
            return (int) (s >>> (48 - bits));
        }
        int peekInt() { return (int) (((s * 0x5DEECE66DL + 0xBL) & MASK) >>> 16); }
    }

    static int peek(Random r) { return ((PeekRandom) r).peekInt(); }

    // ChunkProviderGenerate.populate (1.7.10:292-351) with structures off, copied so the RNG can
    // be checkpointed where the console logs it.
    // Structures on (env STRUCTS=1, the console world made with "seed 1" in autoworld.txt): the
    // generator's own MapGen objects, reached by reflection, in ChunkProviderGenerate's order.
    static MapGenStructure[] structGens;
    static int[] populate(World w, Random rand, int x, int z) throws Exception {
        int[] ck = new int[4];
        BlockFalling.fallInstantly = true;
        int k = x * 16, l = z * 16;
        BiomeGenBase b = w.getBiomeGenForCoords(k + 16, l + 16);
        rand.setSeed(w.getSeed());
        long a1 = rand.nextLong() / 2L * 2L + 1L;
        long a2 = rand.nextLong() / 2L * 2L + 1L;
        rand.setSeed((long) x * a1 + (long) z * a2 ^ w.getSeed());
        boolean village = false;
        if (structGens != null) {
            structGens[0].generateStructuresInChunk(w, rand, x, z);
            village = structGens[1].generateStructuresInChunk(w, rand, x, z);
            structGens[2].generateStructuresInChunk(w, rand, x, z);
            structGens[3].generateStructuresInChunk(w, rand, x, z);
        }
        ck[0] = peek(rand);
        if (b != BiomeGenBase.desert && b != BiomeGenBase.desertHills && !village && rand.nextInt(4) == 0) {
            int px = k + rand.nextInt(16) + 8, py = rand.nextInt(256), pz = l + rand.nextInt(16) + 8;
            new WorldGenLakes(Blocks.water).generate(w, rand, px, py, pz);
        }
        if (!village && rand.nextInt(8) == 0) {
            int px = k + rand.nextInt(16) + 8, py = rand.nextInt(rand.nextInt(248) + 8), pz = l + rand.nextInt(16) + 8;
            if (py < 63 || rand.nextInt(10) == 0)
                new WorldGenLakes(Blocks.lava).generate(w, rand, px, py, pz);
        }
        ck[1] = peek(rand);
        for (int i = 0; i < 8; i++) {
            int px = k + rand.nextInt(16) + 8, py = rand.nextInt(256), pz = l + rand.nextInt(16) + 8;
            new WorldGenDungeons().generate(w, rand, px, py, pz);
        }
        ck[2] = peek(rand);
        b.decorate(w, rand, k, l);
        ck[3] = peek(rand);
        SpawnerAnimals.performWorldGenSpawning(w, b, k + 8, l + 8, 16, 16, rand);
        k += 8;
        l += 8;
        for (int i = 0; i < 16; i++)
            for (int j = 0; j < 16; j++) {
                int y = w.getPrecipitationHeight(k + i, l + j);
                if (w.isBlockFreezable(i + k, y - 1, j + l))
                    w.setBlock(i + k, y - 1, j + l, Blocks.ice, 0, 2);
                if (w.canSnowAt(i + k, y, j + l, true))
                    w.setBlock(i + k, y, j + l, Blocks.snow_layer, 0, 2);
            }
        BlockFalling.fallInstantly = false;
        return ck;
    }

    static boolean plant(int id) {
        return id == 0 || id == 31 || id == 32 || id == 37 || id == 38 || id == 39 || id == 40 || id == 175;
    }

    static int[] hashChunk(Chunk c) {
        int[] h = new int[8];
        for (int s = 0; s < 8; s++) {
            int hash = 0x811c9dc5;
            for (int y = s * 16; y < s * 16 + 16; y++)
                for (int z = 0; z < 16; z++)
                    for (int x = 0; x < 16; x++) {
                        int id = Block.getIdFromBlock(c.getBlock(x, y, z));
                        // Same as the console: small plants hash as air (light-dependent).
                        if (id == 31 || id == 32 || id == 37 || id == 38 || id == 39 || id == 40 || id == 175)
                            id = 0;
                        int meta = id == 0 ? 0 : c.getBlockMetadata(x, y, z) & 15;
                        if (id == 18 || id == 161) meta &= 7; // decay bit: random ticks clear it on the console
                        hash = (hash ^ id) * 16777619;
                        hash = (hash ^ meta) * 16777619;
                    }
            h[s] = hash;
        }
        return h;
    }

    static class LogBigTree extends net.minecraft.world.gen.feature.WorldGenBigTree {
        final int biome;
        static Field hl;
        LogBigTree(int biome) { super(false); this.biome = biome; }
        @Override public boolean generate(World w, java.util.Random r, int x, int y, int z) {
            try {
                if (hl == null) { hl = net.minecraft.world.gen.feature.WorldGenBigTree.class.getDeclaredField("heightLimit"); hl.setAccessible(true); }
                int before = hl.getInt(this);
                boolean ok = super.generate(w, r, x, y, z);
                System.out.println("B " + x + " " + y + " " + z + " " + biome + " " + before + " " + hl.getInt(this));
                return ok;
            } catch (ReflectiveOperationException e) { throw new RuntimeException(e); }
        }
    }

    public static void main(String[] args) throws Exception {
        Bootstrap.register();
        List<String[]> events = new ArrayList<>();
        Map<String, String[]> dumps = new HashMap<>();
        Map<String, String[]> consoleCk = new HashMap<>();
        long seed = 0;
        boolean haveSeed = false;
        try (BufferedReader r = new BufferedReader(new FileReader(args[0]))) {
            String line;
            while ((line = r.readLine()) != null) {
                int p = line.indexOf("[genpop] pop ");
                if (p >= 0) {
                    String[] f = line.substring(p + 13).trim().split("\\s+");
                    if (!haveSeed) { seed = Long.parseLong(f[2]); haveSeed = true; }
                    events.add(new String[] {"pop", f[0], f[1]});
                    continue;
                }
                p = line.indexOf("[genck] ck ");
                if (p >= 0) {
                    String[] f = line.substring(p + 11).trim().split("\\s+");
                    if (f.length >= 7)
                        consoleCk.put(f[0] + " " + f[1], new String[] {f[2], f[3], f[4], f[5], f[6]});
                    continue;
                }
                p = line.indexOf("[gendump] d ");
                if (p >= 0) {
                    String[] f = line.substring(p + 12).trim().split("\\s+");
                    if (f.length >= 5 && f[4].length() == 48)
                        dumps.computeIfAbsent(f[0] + " " + f[1], k -> new String[128 * 16])
                            [Integer.parseInt(f[2]) * 16 + Integer.parseInt(f[3])] = f[4];
                    continue;
                }
                p = line.indexOf("[gendec] dec ");
                if (p >= 0) {
                    String[] f = line.substring(p + 13).trim().split("\\s+");
                    if (f.length >= 10) {
                        String[] e = new String[11];
                        e[0] = "dec";
                        System.arraycopy(f, 0, e, 1, 10);
                        events.add(e);
                    }
                }
            }
        }
        int maxReport = args.length > 1 ? Integer.parseInt(args[1]) : 40;
        if (args.length == 5 && args[2].equals("light")) {
            String[] q = args[3].split(",");
            ReplayWorld.lightX = Integer.parseInt(q[0]); ReplayWorld.lightY = Integer.parseInt(q[1]); ReplayWorld.lightZ = Integer.parseInt(q[2]);
        }
        Set<String> traceSet = new HashSet<>();
        if (args.length >= 3 && args[2].equals("trace"))
            for (int q = 3; q + 1 < args.length; q += 2) traceSet.add(args[q] + " " + args[q + 1]);
        if (args.length > 4 && args[2].matches("-?\\d+")) {
            ReplayWorld.traceX = Integer.parseInt(args[2]);
            ReplayWorld.traceY = Integer.parseInt(args[3]);
            ReplayWorld.traceZ = Integer.parseInt(args[4]);
        }
        System.out.println("seed " + seed + ", " + events.size() + " events");

        Field uf = sun.misc.Unsafe.class.getDeclaredField("theUnsafe");
        uf.setAccessible(true);
        sun.misc.Unsafe unsafe = (sun.misc.Unsafe) uf.get(null);
        World w = (World) unsafe.allocateInstance(ReplayWorld.class);
        WorldSettings ws = new WorldSettings(seed, WorldSettings$GameType.SURVIVAL, false, false, WorldType.DEFAULT);
        set(w, "worldInfo", new WorldInfo(ws, "replay"));
        MapProvider mp = new MapProvider();
        set(w, "chunkProvider", mp);
        set(w, "worldAccesses", new ArrayList());
        set(w, "loadedEntityList", new ArrayList());
        set(w, "unloadedEntityList", new ArrayList());
        set(w, "loadedTileEntityList", new ArrayList());
        set(w, "addedTileEntityList", new ArrayList());
        set(w, "tileEntitiesToBeRemoved", new ArrayList());
        set(w, "playerEntities", new ArrayList());
        set(w, "weatherEffects", new ArrayList());
        set(w, "rand", new Random(1));
        set(w, "theProfiler", new Profiler());
        set(w, "activeChunkSet", new HashSet());
        set(w, "collidingBoundingBoxes", new ArrayList());
        set(w, "lightUpdateBlockList", new int[32768]);
        // MapGenStructure keeps its starts in per-world storage (no save handler: memory only).
        set(w, "mapStorage", new net.minecraft.world.storage.MapStorage(null));
        WorldProvider prov = WorldProvider.getProviderForDimension(0);
        set(w, "provider", prov);
        prov.registerWorld(w);
        boolean structs = "1".equals(System.getenv("STRUCTS"));
        ChunkProviderGenerate gen = new ChunkProviderGenerate(w, seed, structs);
        mp.gen = gen;
        if (structs) {
            structGens = new MapGenStructure[4];
            String[] names = {"mineshaftGenerator", "villageGenerator", "strongholdGenerator", "scatteredFeatureGenerator"};
            for (int q = 0; q < 4; q++) {
                Field f = ChunkProviderGenerate.class.getDeclaredField(names[q]);
                f.setAccessible(true);
                structGens[q] = (MapGenStructure) f.get(gen);
            }
        }

        if ("1".equals(System.getenv("BIGLOG"))) {
            // Same as the console's [genbig] lines: every decorator big tree with heightLimit
            // before and after (it carries over between trees of one biome object).
            Field bf = BiomeGenBase.class.getDeclaredField("worldGeneratorBigTree");
            bf.setAccessible(true);
            for (BiomeGenBase bb : BiomeGenBase.getBiomeGenArray())
                if (bb != null) bf.set(bb, new LogBigTree(bb.biomeID));
        }
        int pops = 0, decs = 0, same = 0, reported = 0, ckBad = 0, ckShown = 0;
        Random popRand = new PeekRandom();
        int[] badSection = new int[8];
        Map<String, int[]> badByBiome = new TreeMap<>();
        for (String[] e : events) {
            if (e[0].equals("pop")) {
                int i = Integer.parseInt(e[1]), j = Integer.parseInt(e[2]);
                mp.provideChunk(i, j);
                mp.provideChunk(i + 1, j);
                mp.provideChunk(i, j + 1);
                mp.provideChunk(i + 1, j + 1);
                ReplayWorld.curPop = i + " " + j;
                if (traceSet.contains(i + " " + j)) { ReplayWorld.traceRand = popRand; System.out.println("p " + i + " " + j); }
                if (structGens != null && traceSet.contains(i + " " + j)) {
                    // Which structure starts reach this chunk (decides who draws from rand first).
                    Field mf = MapGenStructure.class.getDeclaredField("structureMap");
                    mf.setAccessible(true);
                    for (MapGenStructure g : structGens) {
                        for (Object o : ((Map) mf.get(g)).values()) {
                            net.minecraft.world.gen.structure.StructureStart st = (net.minecraft.world.gen.structure.StructureStart) o;
                            net.minecraft.world.gen.structure.StructureBoundingBox bb = st.getBoundingBox();
                            if (bb.intersectsWith(i * 16, j * 16, i * 16 + 15, j * 16 + 15))
                                System.out.println("struct " + g.getClass().getSimpleName() + " " + st.getClass().getSimpleName() + " " + bb
                                    + " pieces " + st.getComponents().size());
                        }
                    }
                }
                int[] ck = populate(w, popRand, i, j);
                ReplayWorld.traceRand = null;
                String[] cc = consoleCk.get(i + " " + j);
                if (cc != null) {
                    int stage = -1;
                    for (int q = 0; q < 4 && stage < 0; q++)
                        if ((int) Long.parseLong(cc[q], 16) != ck[q]) stage = q;
                    if (stage >= 0) {
                        ckBad++;
                        if (ckShown++ < 30)
                            System.out.println("rng differs in populate " + i + " " + j + " (biome " + cc[4] + ") from stage "
                                + new String[] {"structures", "lakes", "dungeons", "decoration"}[stage]);
                    }
                }
                pops++;
                continue;
            }
            int cx = Integer.parseInt(e[1]), cz = Integer.parseInt(e[2]);
            int[] jh = hashChunk(mp.provideChunk(cx, cz));
            decs++;
            StringBuilder bad = new StringBuilder();
            for (int s = 0; s < 8; s++) {
                int ch = (int) Long.parseLong(e[3 + s], 16);
                if (ch != jh[s]) { bad.append(s).append(' '); badSection[s]++; }
            }
            BiomeGenBase b = w.getBiomeGenForCoords(cx * 16 + 8, cz * 16 + 8);
            String bn = b.biomeID + ":" + b.biomeName;
            int[] cnt = badByBiome.computeIfAbsent(bn, k -> new int[2]);
            cnt[0]++;
            String[] dump = dumps.get(cx + " " + cz);
            if (dump != null) {
                Chunk c = mp.provideChunk(cx, cz);
                int shown = 0, diffs = 0, missing = 0, plantDiffs = 0;
                Map<String, Integer> kinds = new TreeMap<>();
                for (int y = 0; y < 128; y++)
                    for (int z = 0; z < 16; z++) {
                        String row = dump[y * 16 + z];
                        if (row == null) { missing++; continue; }
                        for (int x = 0; x < 16; x++) {
                            int cid = Integer.parseInt(row.substring(x * 3, x * 3 + 2), 16);
                            int cm = Integer.parseInt(row.substring(x * 3 + 2, x * 3 + 3), 16);
                            int jid = Block.getIdFromBlock(c.getBlock(x, y, z));
                            int jm = jid == 0 ? 0 : c.getBlockMetadata(x, y, z) & 15;
                            if ((cid == 18 || cid == 161) && cid == jid) { cm &= 7; jm &= 7; }
                            if (cid == jid && cm == jm) continue;
                            if (plant(cid) && plant(jid)) { plantDiffs++; continue; }
                            diffs++;
                            kinds.merge("console " + cid + ":" + cm + " java " + jid + ":" + jm, 1, Integer::sum);
                            if (shown++ < 80)
                                System.out.println("  " + (cx * 16 + x) + " " + y + " " + (cz * 16 + z) + "  console " + cid + ":" + cm + "  java " + jid + ":" + jm);
                        }
                    }
                System.out.println("  dump " + cx + " " + cz + ": " + diffs + " blocks differ (+" + plantDiffs + " plant/air), " + missing + " rows lost");
                for (Map.Entry<String, Integer> k : kinds.entrySet())
                    System.out.println("    " + k.getKey() + " x" + k.getValue());
            }
            if (bad.length() == 0) { same++; continue; }
            cnt[1]++;
            if (reported++ < maxReport)
                System.out.println("chunk " + cx + " " + cz + " (" + bn + ") sections differ: " + bad);
        }
        System.out.println(pops + " populates, " + ckBad + " with an RNG desync, " + decs + " chunks compared, " + same + " identical");
        System.out.println("bad per section (y/16): " + Arrays.toString(badSection));
        for (Map.Entry<String, int[]> en : badByBiome.entrySet())
            System.out.println("  " + en.getKey() + ": " + en.getValue()[1] + " of " + en.getValue()[0] + " differ");
    }
}
