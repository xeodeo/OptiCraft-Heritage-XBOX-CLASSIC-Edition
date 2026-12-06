// Reference list of the Mojang 1.16.5 Nether structure starts (bastion remnant
// and nether ruined portal) and their pieces, from the real 1.16.5 jar.
// The templates are read from the jar's own data/minecraft/structures/*.nbt.
//
//   NetherStructDump <seed> [chunkMin=-16] [chunkCount=32]
//
// One line per piece: structure, start chunk, piece class, template/element,
// position, rotation, bounding box. Used to measure the memory a console
// would need (templates intersecting one chunk) and to compare a port.
import java.io.*;
import java.lang.reflect.*;
import java.nio.file.*;
import java.util.*;
import java.util.function.Supplier;

import net.minecraft.SharedConstants;
import net.minecraft.core.Registry;
import net.minecraft.core.RegistryAccess;
import net.minecraft.data.worldgen.StructureFeatures;
import net.minecraft.resources.ResourceLocation;
import net.minecraft.server.Bootstrap;
import net.minecraft.server.packs.resources.Resource;
import net.minecraft.server.packs.resources.ResourceManager;
import net.minecraft.world.level.ChunkPos;
import net.minecraft.world.level.biome.Biome;
import net.minecraft.world.level.biome.MultiNoiseBiomeSource;
import net.minecraft.world.level.levelgen.NoiseBasedChunkGenerator;
import net.minecraft.world.level.levelgen.NoiseGeneratorSettings;
import net.minecraft.world.level.levelgen.StructureSettings;
import net.minecraft.world.level.levelgen.feature.ConfiguredStructureFeature;
import net.minecraft.world.level.levelgen.structure.StructurePiece;
import net.minecraft.world.level.levelgen.structure.StructureStart;
import net.minecraft.world.level.levelgen.structure.templatesystem.StructureManager;

public class NetherStructDump {
    static Object resourceManager() {
        return Proxy.newProxyInstance(NetherStructDump.class.getClassLoader(), new Class<?>[] {ResourceManager.class},
            (proxy, m, a) -> {
                switch (m.getName()) {
                    case "getResource": {
                        ResourceLocation loc = (ResourceLocation) a[0];
                        String path = "data/" + loc.getNamespace() + "/" + loc.getPath();
                        InputStream in = NetherStructDump.class.getClassLoader().getResourceAsStream(path);
                        if (in == null) throw new FileNotFoundException(path);
                        return Proxy.newProxyInstance(NetherStructDump.class.getClassLoader(), new Class<?>[] {Resource.class},
                            (p2, m2, a2) -> {
                                switch (m2.getName()) {
                                    case "getInputStream": return in;
                                    case "getLocation": return loc;
                                    case "getSourceName": return "jar";
                                    case "close": in.close(); return null;
                                    case "hashCode": return System.identityHashCode(p2);
                                    case "equals": return p2 == a2[0];
                                    case "toString": return path;
                                }
                                return null;
                            });
                    }
                    case "hasResource": return true;
                    case "getNamespaces": return Collections.singleton("minecraft");
                    case "hashCode": return System.identityHashCode(proxy);
                    case "equals": return proxy == a[0];
                    case "toString": return "jar resources";
                }
                throw new UnsupportedOperationException(m.getName());
            });
    }

    public static void main(String[] args) throws Exception {
        SharedConstants.getCurrentVersion();
        Bootstrap.bootStrap();
        long seed = Long.parseLong(args[0]);
        int chunkMin = args.length > 1 ? Integer.parseInt(args[1]) : -16;
        int chunkCount = args.length > 2 ? Integer.parseInt(args[2]) : 32;

        RegistryAccess.RegistryHolder access = RegistryAccess.builtin();
        Registry<Biome> biomes = access.registryOrThrow(Registry.BIOME_REGISTRY);
        Registry<NoiseGeneratorSettings> settings = access.registryOrThrow(Registry.NOISE_GENERATOR_SETTINGS_REGISTRY);
        MultiNoiseBiomeSource source = MultiNoiseBiomeSource.Preset.NETHER.biomeSource(biomes, seed);
        Supplier<NoiseGeneratorSettings> nether = () -> settings.getOrThrow(NoiseGeneratorSettings.NETHER);
        NoiseBasedChunkGenerator gen = new NoiseBasedChunkGenerator(source, seed, nether);

        Path tmp = Files.createTempDirectory("n165struct");
        net.minecraft.world.level.storage.LevelStorageSource.LevelStorageAccess storage =
            net.minecraft.world.level.storage.LevelStorageSource.createDefault(tmp).createAccess("w");
        StructureManager structures = new StructureManager((ResourceManager) resourceManager(), storage,
            net.minecraft.util.datafix.DataFixers.getDataFixer());

        @SuppressWarnings("unchecked")
        ConfiguredStructureFeature<?, ?>[] features = {StructureFeatures.BASTION_REMNANT, StructureFeatures.RUINED_PORTAL_NETHER};
        int starts = 0, pieces = 0;
        for (ConfiguredStructureFeature<?, ?> f : features) {
            String name = f == StructureFeatures.BASTION_REMNANT ? "bastion" : "ruined_portal";
            for (int cz = chunkMin; cz < chunkMin + chunkCount; cz++) {
                for (int cx = chunkMin; cx < chunkMin + chunkCount; cx++) {
                    ChunkPos pos = new ChunkPos(cx, cz);
                    Biome biome = source.getNoiseBiome((cx << 2) + 2, 0, (cz << 2) + 2);
                    StructureStart<?> start = f.generate(access, gen, source, structures, seed, pos, biome, 0,
                        StructureSettings.DEFAULTS.get(f.feature));
                    if (start == null || !start.isValid())
                        continue;
                    starts++;
                    for (StructurePiece p : start.getPieces()) {
                        pieces++;
                        System.out.println("PIECE " + name + " " + cx + " " + cz + " " + p.getClass().getSimpleName() + " "
                            + describe(p) + " rot=" + p.getRotation() + " box=" + p.getBoundingBox());
                    }
                }
            }
        }
        System.out.println("seed " + seed + ": starts " + starts + ", pieces " + pieces);
    }

    static String describe(StructurePiece p) throws Exception {
        if (p instanceof net.minecraft.world.level.levelgen.structure.PoolElementStructurePiece) {
            net.minecraft.world.level.levelgen.structure.PoolElementStructurePiece pe =
                (net.minecraft.world.level.levelgen.structure.PoolElementStructurePiece) p;
            return pe.getElement().toString().replace(' ', '_') + " pos=" + pe.getPosition().toShortString().replace(" ", "");
        }
        for (Class<?> c = p.getClass(); c != null; c = c.getSuperclass()) {
            for (Field fd : c.getDeclaredFields()) {
                if (fd.getName().equals("templateLocation")) {
                    fd.setAccessible(true);
                    Field tp = net.minecraft.world.level.levelgen.structure.TemplateStructurePiece.class.getDeclaredField("templatePosition");
                    tp.setAccessible(true);
                    return "Single[Left[" + fd.get(p) + "]]" + " pos=" + ((net.minecraft.core.BlockPos) tp.get(p)).toShortString().replace(" ", "");
                }
            }
        }
        return "?";
    }
}
