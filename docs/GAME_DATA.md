# How each version is built, step by step (textures, sounds, languages)

The steps followed for the four Xbox versions: **1.2.5, 1.5.2, 1.6.4 and 1.7.10**. The game data is Mojang's, so it is
**not in this repository**; neither is Microsoft's XDK. Here is how to get them and what is done with them. Everything
is read from the official files; the vanilla textures are never redrawn by hand.

This guide is the same in the four branches. Each branch has the code of its version:

| Version | Branch | Data folder it uses | Saves (title id) |
|---|---|---|---|
| 1.2.5 | `opti30-erluza` | base data | `0xFFFF4F43` |
| 1.5.2 | `xbox-igualada-0612` | `build/port152-data` | `0xFFFF4F43` |
| 1.6.4 | `port164` | `build/port164-data` | `0xFFFF4F43` |
| 1.7.10 | `port1710` | `build/port1710-data` | `0xFFFF4F47` |

The data is made in layers. Each version starts from the one before, so for 1.6.4 you do steps 2, 3 and 4:

```text
base data (1.2.5) -> 1.5.2 -> 1.6.4 -> 1.7.10
```

The scripts of a layer are in its branch and in the later ones. `port1710` has all of them.

## 1. Prepare the PC

1. **XDK 5849**: from the Internet Archive, <https://archive.org/details/xbox-sdks>. It is not installed, only unpacked
   with 7-Zip. The exact file and commands are in the [README](../README.md), "Original Xbox".
2. **Visual Studio 2022** with the C++ x86 tools and the Windows 10 SDK, and
   [extract-xiso](https://github.com/XboxDev/extract-xiso).
3. **Python 3** with Pillow: `pip install pillow`.
4. **The official client jars** of the versions you need. Mojang's list is
   `https://piston-meta.mojang.com/mc/game/version_manifest_v2.json`: open the version's `url`, then
   `downloads.client.url`.
5. **The `assets` folder of a launcher** that has started 1.5.2 and 1.7.10 once each. It must hold
   `indexes/pre-1.6.json`, `indexes/1.7.10.json` and `objects/`. The sounds and the languages come from here: the 1.6.4
   and 1.7.10 jars have no sounds, and only English.

A jar is a zip. Unpack them beside the repository like this (`src125` must be next to `src152`):

```text
mcp-diff/src125/   the 1.2.5 jar     (terrain.png, gui/items.png, lang/)
mcp-diff/src152/   the 1.5.2 jar     (textures/blocks, textures/items, lang/)
mcp-diff/src164/   the 1.6.4 jar     (assets/minecraft/textures, .../lang)
mcp-diff/v1710/jars/minecraft.jar    the 1.7.10 jar, as it is
mcp-diff/v1710/jarassets/            the same jar, unpacked
```

In the commands below `<M>` is `mcp-diff` and `<A>` is the launcher's `assets` folder. Run them from the repository root.

## 2. 1.2.5: the base data

The folder with `assets/` and `resources/` of the 1.2.5 game: textures, sounds, music and languages, plus this project's
console menus, button icons and skins. It is what the README calls "game data", in `data/`.

Make it from your own official files with one command:

```text
python -I scripts/build_base_data.py --jar <M>/v125/jars/minecraft.jar --assets <A> --out data
```

`--jar` is the 1.2.5 client jar, wherever you have it. The script checks it and every sound against Mojang's SHA-1, and
then adds the art made for this project, from `resources/base_extras/`. The steps for 1.5.2, 1.6.4 and 1.7.10 work on top
of this folder.

It does not have what is not ours to share: the console edition art (skins, panoramas, tutorial world, some menu icons
and sounds) and OptiFine's `ctm.png`. This reduced data has been compared file by file with ours, but not yet
played on a console. The Nether sounds come from step 3 of the 1.5.2 section.

More about this folder:

- If you have an `assets.pak` of a 1.2.5 build, this opens it: `python scripts/unpack_pak.py assets.pak data`
- The Xbox button icons are built with `scripts/xbox/make_button_atlas.py`, and the crafting menu ones with
  `scripts/xbox/make_crafting_icons.py`.
- The ChocoCraft art is in `scripts/chococraft/`; `scripts/chococraft/patch_pak.py` puts it into a finished pak.

Where it comes from, compared file by file with Mojang's:

- **Textures and languages**: the 1.2.5 `minecraft.jar`. Of its 415 files, 408 are identical in our folder, 4 are changed
  and 3 are not used.
- **Sounds and music**: the launcher's `assets` folder. Its `indexes/pre-1.6.json` gives the name of each file in
  `objects/`; they go to `resources/` with the same path (`newsound/`, `sound/`, `music/`, `newmusic/`, `streaming/`).
- **Added by the project**: `assets/legacy/` (console menus), `assets/skins/`, some files in `assets/gui/` and
  `resources/legacy/` (menu sounds). They are not in the jar.

1.2.5 needs nothing else: go to step 6.

## 3. 1.5.2

1. Textures, sounds and languages of 1.5.2 over the base data:

   ```text
   python -I scripts/port152/build_textures_152.py --repo . --base-data data --source <M>/src152
          --launcher-assets <A> --output-data build/port152-data --output-pak build/port152-assets.pak
          --report-json build/port152-report.json --preview build/port152-preview.png
   ```

   1.5.2 has one file per texture, but the game draws from 256x256 sheets. The script puts each texture in a cell: the
   ones equal to 1.2.5 keep theirs, the new ones fill the free cells. It rewrites
   `src/net/minecraft/src/Texture152Atlas.h`, the list of cells. That file is already in the repository: if `git diff`
   shows changes in it, your jars or base data are not the same as ours.
2. Night background of the menu (optional): `scripts/make_night_panorama.py`.
3. Sounds of the newer Nether blocks and mobs. The script downloads them from Mojang and checks each one:

   ```text
   python -I tools/nether1165/sounds_1165.py
   ```

   They land in `data/resources/sound1165/`. Copy that folder to `build/port152-data/resources/`; without it those mobs
   make no sound.
4. The blocks of newer versions ("New features") have their own file, `newfeatures.pak`: see
   [NEWFEATURES.md](https://github.com/xeodeo/OptiCraft-Heritage-XBOX-CLASSIC-Edition/blob/port1710/docs/NEWFEATURES.md). Without it those blocks show wrong textures.

## 4. 1.6.4

Copy `build/port152-data` to `build/port164-data` and add what 1.6.4 brought:

```text
python -I scripts/port164/build_blocks164_atlas.py --source <M>/src164/assets/minecraft/textures/blocks --out build/port164-data/assets/blocks164.png
python -I scripts/port164/add_charcoal_icon.py <M>/src164 build/port164-data/assets/gui/items.png
python -I scripts/port164/add_horse_assets.py --src164 <M>/src164 --assets <A> build/port164-data
python -I scripts/port164/add_leash_assets.py --src164 <M>/src164 build/port164-data
python -I scripts/port164/merge_lang_164.py --src164 <M>/src164 --assets <A> build/port164-data/assets/lang
```

1. A second sheet, `blocks164.png`, with the new blocks (stained clay, hay, coal block): the first one is full.
2. The charcoal icon.
3. Horses, donkeys and mules: textures, armour, their screen, hearts and sounds.
4. The lead and the name tag.
5. The new names, in every language, from Mojang's own files. Names that already exist are not touched.
6. The modern boat: copy `assets/minecraft/textures/entity/boat/oak.png` from the **1.16.5** jar to
   `build/port164-data/assets/textures/entity/boat/oak.png`.

## 5. 1.7.10

```text
python -I scripts/port1710/build_data_1710.py --src-data build/port164-data --out-data build/port1710-data
       --jar <M>/v1710/jars/minecraft.jar --src164 <M>/src164 --src152 <M>/src152 --report build/port1710-report.json
python -I scripts/port1710/add_game_assets_1710.py --data build/port1710-data --jar-assets <M>/v1710/jarassets/assets/minecraft
python -I scripts/port1710/merge_lang_1710.py --jar <M>/v1710/jars/minecraft.jar --assets <A> build/port1710-data/assets/lang
```

1. Every vanilla texture is changed for the one in the 1.7.10 jar, and `blocks164.png` is made again with the new blocks
   (acacia, dark oak, stained glass, packed ice, the new flowers). The report lists each change.
2. The new items: the fish and the command block minecart.
3. The 1.7.10 names in every language.

The shader needs nothing extra: it is already assembled in the repository. `scripts/port1710/build_wave_shader.py` is
only for changing it.

## 6. Compile

With the branch of the version checked out:

```text
set XBOX_XDK_ROOT=C:\path\to\xdk\5849\sdk\XDK\xbox
cmake --preset xbox-public-exp -DXBOX_DATA_DIR=<full path to the data folder of that version>
cmake --build --preset xbox-public-exp
```

- `xbox-public-exp` is the experimental build (chunks on a background thread); `xbox-public` is the normal one.
- The version name and the title id are already set in each branch.
- The result is in `bin/xbox-public-exp/`: the `iso/` folder for the console and `OptiCraft.iso` for xemu.

## 7. assets.pak

One file instead of thousands. If it is next to the `.xbe`, the game reads it before `data/`.

- **1.2.5**: `python scripts/make_pak.py <data folder> assets.pak`
- **1.5.2, 1.6.4 and 1.7.10**: the short sounds are stored already decoded, because decoding each one while playing caused
  hitches of 40-80 ms. Build the converter once, from a Visual Studio x86 prompt:

  ```text
  cl /O2 /EHsc /arch:IA32 /fp:precise /I external\stb tools\pcm_sfx\pcm_sfx.cpp src\pc\external\stb_vorbis.cpp /Fe:tools\pcm_sfx\pcm_sfx.exe
  python -I tools/pcm_sfx/make_pcm_pak.py <data folder> <temporary folder> assets.pak
  ```

Keep a copy of the previous pak before replacing it.

## 8. Put it on the console

One folder per version, for example `F:\Games\OptiCraft\1.7.10\`, with:

```text
OptiCraft.xbe  OptiCraft_720p.xbe  OptiCraft_exp.xbe  OptiCraft_exp_720p.xbe
assets.pak
newfeatures.pak        (1.5.2 and later)
```

Copy them over FTP with the game closed: the console cannot replace an `.xbe` that is running.

## How the code of a version was ported

1. **Get readable Java.** RetroMCP gives the jar and the MCP names, tiny-remapper applies them and Vineflower decompiles.
   The decompiled code stays on the PC and is never committed.
2. **List what changed** against the previous version: new classes, removed ones and changed ones. For 1.5.2 the lists are
   in `docs/port152/`.
3. **Port class by class** to C++ on top of the previous version, keeping Java's order of operations and of random
   numbers, so that a seed gives the same world.
4. **Compare with Java.** For 1.7.10, `tools/gen1710/` (branch `port1710`) writes the terrain from the C++ code and compares it, block by
   block, with a dump of the Java one. Any speed-up must give 0 different blocks.
5. **Do not break the network.** Each version talks to its own servers, and translators cover the rest. Before a release
   the game joins several servers in xemu.
6. **Test in xemu, then on the console**, which shows problems the emulator hides: memory (64 MB) and the CPU without SSE2.
7. **Take the fix to the other versions.**

## Projects used as reference

- [LCEReborn](https://github.com/LCEReborn/LCEReborn) (GPL-3.0): the Wii U Edition decompilation. Boat model measures,
  inventory navigation, fireworks menu, horses.
- [ChocoCraft 4](https://github.com/Mrbysco/ChocoCraft4), [iLoveYou](https://github.com/darkdiplomat/iLoveYou): mods.
- [mclib](https://github.com/plushmonkey/mclib), [Cuberite](https://github.com/cuberite/cuberite): newer network protocols.
- [MakeUp Ultra Fast](https://github.com/javiergcim/MakeUpUltraFast) (LGPL-3.0): the light of the shader.
- [RetroMCP](https://github.com/MCPHackers/RetroMCP-Java), [tiny-remapper](https://github.com/FabricMC/tiny-remapper),
  [Vineflower](https://github.com/Vineflower/vineflower), [extract-xiso](https://github.com/XboxDev/extract-xiso): tools.

## Good to know

- Never compile with `/fp:fast`: it changes the terrain of a seed.
- This guide was written from the scripts and the notes of our builds. The data was made over several weeks; the whole
  chain has not been repeated from zero in one go. If a step fails, please open an issue.
