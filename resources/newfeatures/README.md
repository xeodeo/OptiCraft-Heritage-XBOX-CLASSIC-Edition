# New features (101.2)

85 full-cube blocks ported from the Minecraft 26.3 client jar into the 1.2.5
engine. The first 10 (cinnabar/sulfur/resin) were the original set; the other
75 add the deepslate/tuff/copper/blackstone/wood/nature/ocean/brick/glass
groups. The blocks are compiled into `OptiCraft.elf`; `newfeatures.pak` carries
only `assets/newfeatures.png` (a 256x256 atlas) and the block list.

The complete English/Spanish list is `newfeatures_blocks.txt`.

## World flag

`GuiCreateWorld` / `LegacyCreateWorldScreen` add a `New features: OFF/ON`
toggle. It defaults OFF, is stored as `NewFeatures` in `level.dat`, and has no
in-game switch after the world is created. With it OFF the blocks are absent
from the creative grid and their recipes do not match; with it ON they appear
directly behind the last vanilla block.

## Rendering

- Opaque cubes use `NewFeatureBlock` (with optional top/bottom tiles for logs,
  deepslate, blackstone, ancient debris, sculk catalyst and chiseled tuff
  bricks).
- Leaves, azalea leaves and copper grate use `NewFeatureCutout`.
- The 16 stained glass cubes use `NewFeatureGlass` and drop themselves.
- World meshes route the external atlas through a `Tessellator` texture group,
  so texture packs keep their own `terrain.png`.

## Regenerate

```sh
python3 tools/make_newfeatures_pak.py
```

This reads the 26.3 jar (`MC_JAR`, default `/home/user/Descargas/minecraft-26.3-client.jar`),
regenerates `NewFeaturesData.h`, `newfeatures_blocks.txt`, `newfeatures.pak`
and the extracted textures under `resources/newfeatures/textures`.
