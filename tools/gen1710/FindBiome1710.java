// Finds the nearest point of a biome (by name prefix) for a seed with Java 1.7.10's own biome
// layers, so an autotest world can spawn there. Never part of a build.
//   MAIN=FindBiome1710 sh run_java.sh <seed> <namePrefix> <radiusBlocks>
import net.minecraft.init.Bootstrap;
import net.minecraft.world.World;
import net.minecraft.world.biome.BiomeGenBase;

public class FindBiome1710 {
    public static void main(String[] a) throws Exception {
        Bootstrap.register();
        long seed = Long.parseLong(a[0]);
        String name = a[1];
        int r = Integer.parseInt(a[2]);
        World w = Gen1710Dump.makeWorld(seed);
        int found = 0;
        for (int d = 0; d <= r && found < 6; d += 16)
            for (int x = -d; x <= d && found < 6; x += 16)
                for (int z = -d; z <= d && found < 6; z += 16) {
                    if (Math.max(Math.abs(x), Math.abs(z)) != d) continue;
                    BiomeGenBase b = w.getWorldChunkManager().getBiomeGenAt(x, z);
                    if (b.biomeName.startsWith(name)) {
                        boolean all = true;
                        for (int dx = -24; dx <= 24 && all; dx += 8)
                            for (int dz = -24; dz <= 24 && all; dz += 8)
                                all = w.getWorldChunkManager().getBiomeGenAt(x + dx, z + dz).biomeName.startsWith(name);
                        if (all) { System.out.println(b.biomeName + " " + x + " " + z); found++; }
                    }
                }
    }
}
