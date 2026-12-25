// Reference dump of the Java 1.7.10 overworld generator, run against the real jar
// (mcp-diff/mc1710-named.jar). The C++ twin (dump_cpp.cpp) writes the same format, and
// compare.py diffs them. Never part of a console build.
//
//   biomes  <seed> <out.bin> [blockMin=-256] [size=512]   GenLayer output: 1:4 map and 1:1 map
//   terrain <seed> <out.bin> [chunkMin=-8] [count=16] [features 0|1|shape|surface] [chunkMinZ]
//                                                         shape: only the density pass; surface: plus
//                                                         replaceBlocksForBiome (no caves/ravines)
//                                                         provideChunk() (no populate): biome
//                                                         array, top block y per column, and the
//                                                         block id + metadata of y 0..255
//   stats   <seed> [chunkMin=-32] [count=64]              % of columns whose top block is above 127
//
// The world is a stub: an instance of World made without running its constructor, with only
// what ChunkProviderGenerate touches (worldInfo, provider, a chunk provider that has no chunks).
import java.io.*;
import java.lang.reflect.Field;
import java.util.List;
import net.minecraft.block.Block;
import net.minecraft.entity.Entity;
import net.minecraft.entity.EnumCreatureType;
import net.minecraft.init.Bootstrap;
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
import net.minecraft.world.gen.layer.GenLayer;
import net.minecraft.world.gen.layer.IntCache;
import net.minecraft.world.storage.WorldInfo;

public class Gen1710Dump {
    public static class StubWorld extends World {
        StubWorld() { super(null, null, (WorldProvider) null, (WorldSettings) null, null); }
        @Override protected IChunkProvider createChunkProvider() { return null; }
        @Override protected int getRenderDistanceChunks() { return 8; }
        @Override public Entity getEntityByID(int id) { return null; }
    }

    static class NoChunks implements IChunkProvider {
        public boolean chunkExists(int x, int z) { return false; }
        public Chunk provideChunk(int x, int z) { return null; }
        public Chunk loadChunk(int x, int z) { return null; }
        public void populate(IChunkProvider p, int x, int z) {}
        public boolean saveChunks(boolean b, IProgressUpdate u) { return true; }
        public boolean unloadQueuedChunks() { return false; }
        public boolean canSave() { return false; }
        public String makeString() { return "stub"; }
        public List getPossibleCreatures(EnumCreatureType t, int x, int y, int z) { return null; }
        public ChunkPosition findClosestStructure(World w, String s, int x, int y, int z) { return null; }
        public int getLoadedChunkCount() { return 0; }
        public void recreateStructures(int x, int z) {}
        public void saveExtraData() {}
    }

    static void set(Object o, String name, Object v) throws Exception {
        Field f = World.class.getDeclaredField(name);
        f.setAccessible(true);
        f.set(o, v);
    }

    static World makeWorld(long seed) throws Exception {
        Field uf = sun.misc.Unsafe.class.getDeclaredField("theUnsafe");
        uf.setAccessible(true);
        sun.misc.Unsafe unsafe = (sun.misc.Unsafe) uf.get(null);
        World w = (World) unsafe.allocateInstance(StubWorld.class);
        WorldSettings ws = new WorldSettings(seed, WorldSettings$GameType.SURVIVAL, true, false, WorldType.DEFAULT);
        set(w, "worldInfo", new WorldInfo(ws, "dump"));
        set(w, "chunkProvider", new NoChunks());
        set(w, "worldAccesses", new java.util.ArrayList());
        WorldProvider p = WorldProvider.getProviderForDimension(0);
        set(w, "provider", p);
        p.registerWorld(w);
        return w;
    }

    static DataOutputStream out(String path, String magic, long seed, int a, int b) throws IOException {
        DataOutputStream o = new DataOutputStream(new BufferedOutputStream(new FileOutputStream(path), 1 << 20));
        o.writeBytes(magic);
        o.writeLong(Long.reverseBytes(seed));
        o.writeInt(Integer.reverseBytes(a));
        o.writeInt(Integer.reverseBytes(b));
        return o;
    }

    public static void main(String[] args) throws Exception {
        Bootstrap.register();
        String mode = args[0];
        long seed = Long.parseLong(args[1]);
        if (mode.equals("biomes")) {
            int min = args.length > 3 ? Integer.parseInt(args[3]) : -256;
            int size = args.length > 4 ? Integer.parseInt(args[4]) : 512;
            GenLayer[] g = GenLayer.initializeAllBiomeGenerators(seed, WorldType.DEFAULT);
            DataOutputStream o = out(args[2], "B171", seed, min, size);
            IntCache.resetIntCache();
            int[] q = g[0].getInts(min >> 2, min >> 2, size >> 2, size >> 2);
            // IntCache arrays can be longer than the area: write only w*h values.
            for (int i = 0; i < (size >> 2) * (size >> 2); i++) o.writeByte(q[i]);
            IntCache.resetIntCache();
            int[] f = g[1].getInts(min, min, size, size);
            for (int i = 0; i < size * size; i++) o.writeByte(f[i]);
            o.close();
            return;
        }
        World w = makeWorld(seed);
        if (mode.equals("terrain")) {
            int cmin = args.length > 3 ? Integer.parseInt(args[3]) : -8;
            int count = args.length > 4 ? Integer.parseInt(args[4]) : 16;
            String stage = args.length > 5 ? args[5] : "0";
            // Optional 7th argument: first chunk z, when it is not chunkMin.
            int zmin = args.length > 6 ? Integer.parseInt(args[6]) : cmin;
            boolean features = stage.equals("1");
            ChunkProviderGenerate gen = new ChunkProviderGenerate(w, seed, features);
            Field randField = ChunkProviderGenerate.class.getDeclaredField("rand");
            randField.setAccessible(true);
            DataOutputStream o = out(args[2], "T171", seed, cmin, count);
            byte[] ids = new byte[65536];
            byte[] meta = new byte[65536];
            for (int cz = zmin; cz < zmin + count; cz++) {
                for (int cx = cmin; cx < cmin + count; cx++) {
                    Chunk c;
                    if (stage.equals("shape") || stage.equals("surface")) {
                        // provideChunk (ChunkProviderGenerate.java:158-185) stopped before the carvers.
                        ((java.util.Random) randField.get(gen)).setSeed((long) cx * 341873128712L + (long) cz * 132897987541L);
                        Block[] blocks = new Block[65536];
                        byte[] bmeta = new byte[65536];
                        gen.func_147424_a(cx, cz, blocks);
                        net.minecraft.world.biome.BiomeGenBase[] bio = w.getWorldChunkManager().loadBlockGeneratorData(null, cx * 16, cz * 16, 16, 16);
                        if (stage.equals("surface"))
                            gen.replaceBlocksForBiome(cx, cz, blocks, bmeta, bio);
                        c = new Chunk(w, blocks, bmeta, cx, cz);
                        byte[] ba = c.getBiomeArray();
                        for (int i = 0; i < ba.length; i++) ba[i] = (byte) bio[i].biomeID;
                    } else {
                        c = gen.provideChunk(cx, cz);
                    }
                    o.write(c.getBiomeArray());
                    for (int z = 0; z < 16; z++)
                        for (int x = 0; x < 16; x++) {
                            int top = -1;
                            for (int y = 255; y >= 0; y--)
                                if (c.getBlock(x, y, z).getMaterial() != net.minecraft.block.material.Material.air) { top = y; break; }
                            o.writeShort(Short.reverseBytes((short) top));
                        }
                    for (int x = 0; x < 16; x++)
                        for (int z = 0; z < 16; z++)
                            for (int y = 0; y < 256; y++) {
                                int i = (x << 12) | (z << 8) | y;
                                ids[i] = (byte) Block.getIdFromBlock(c.getBlock(x, y, z));
                                meta[i] = (byte) c.getBlockMetadata(x, y, z);
                            }
                    o.write(ids);
                    o.write(meta);
                }
            }
            o.close();
            return;
        }
        if (mode.equals("stats")) {
            int cmin = args.length > 2 ? Integer.parseInt(args[2]) : -32;
            int count = args.length > 3 ? Integer.parseInt(args[3]) : 64;
            ChunkProviderGenerate gen = new ChunkProviderGenerate(w, seed, false);
            long cols = 0, above = 0, chunksAbove = 0;
            int max = 0;
            int[] perBiome = new int[256];
            for (int cz = cmin; cz < cmin + count; cz++)
                for (int cx = cmin; cx < cmin + count; cx++) {
                    Chunk c = gen.provideChunk(cx, cz);
                    boolean any = false;
                    for (int z = 0; z < 16; z++)
                        for (int x = 0; x < 16; x++) {
                            int top = -1;
                            for (int y = 255; y >= 0; y--)
                                if (c.getBlock(x, y, z).getMaterial() != net.minecraft.block.material.Material.air) { top = y; break; }
                            cols++;
                            if (top > max) max = top;
                            if (top > 127) { above++; any = true; perBiome[c.getBiomeArray()[z << 4 | x] & 255]++; }
                        }
                    if (any) chunksAbove++;
                }
            System.out.printf("seed %d: %d columns, %d above y=127 (%.3f %%), %d of %d chunks touched, max y %d%n",
                seed, cols, above, 100.0 * above / cols, chunksAbove, (long) count * count, max);
            for (int b = 0; b < 256; b++)
                if (perBiome[b] > 0)
                    System.out.printf("   biome %3d %-24s %d columns%n", b, BiomeGenBase.getBiome(b).biomeName, perBiome[b]);
        }
    }
}
