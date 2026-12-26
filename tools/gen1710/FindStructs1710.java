// Lists village and scattered-feature (desert/jungle temple, witch hut) chunks of a seed near a
// point, with Java 1.7.10's own canSpawnStructureAtCoords, so the console replay can be aimed at
// them. Never part of a build.
//   MAIN=FindStructs1710 sh run_java.sh <seed> <centerChunkX> <centerChunkZ> <radiusChunks>
import java.lang.reflect.Method;
import net.minecraft.init.Bootstrap;
import net.minecraft.world.World;
import net.minecraft.world.gen.structure.MapGenStructure;
import net.minecraft.world.gen.structure.MapGenVillage;
import net.minecraft.world.gen.structure.MapGenScatteredFeature;
import net.minecraft.world.gen.structure.MapGenStronghold;

public class FindStructs1710 {
    public static void main(String[] a) throws Exception {
        Bootstrap.register();
        long seed = Long.parseLong(a[0]);
        int cx0 = Integer.parseInt(a[1]), cz0 = Integer.parseInt(a[2]), r = Integer.parseInt(a[3]);
        World w = Gen1710Dump.makeWorld(seed);
        if (w.rand == null) {
            java.lang.reflect.Field rf = World.class.getDeclaredField("rand");
            rf.setAccessible(true);
            rf.set(w, new java.util.Random());
        }
        MapGenStructure[] gens = { new MapGenVillage(), new MapGenScatteredFeature() };
        java.lang.reflect.Field wf = net.minecraft.world.gen.MapGenBase.class.getDeclaredField("worldObj");
        wf.setAccessible(true);
        Method m = MapGenStructure.class.getDeclaredMethod("canSpawnStructureAtCoords", int.class, int.class);
        m.setAccessible(true);
        for (MapGenStructure g : gens) {
            wf.set(g, w);
            for (int cz = cz0 - r; cz <= cz0 + r; cz++)
                for (int cx = cx0 - r; cx <= cx0 + r; cx++)
                    if ((Boolean) m.invoke(g, cx, cz))
                        System.out.println(g.getClass().getSimpleName() + " chunk " + cx + " " + cz + " block " + (cx * 16 + 8) + " " + (cz * 16 + 8)
                            + " biome " + w.getWorldChunkManager().getBiomeGenAt(cx * 16 + 8, cz * 16 + 8).biomeName);
        }
    }
}
