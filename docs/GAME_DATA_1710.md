# Game data of the 1.7.10 build (textures, sounds, languages)

The game data is Mojang's, so it is **not in this repository**. These are the steps used here to build it from
official files. Everything is read from the jars; nothing is redrawn by hand. For the XDK and the compiler, see
"Original Xbox" in the [README](../README.md).

The data is built in layers, because each version starts from the one before:

```text
base data (1.2.5) -> 1.5.2 -> 1.6.4 -> 1.7.10 -> assets.pak
```

## 1. What you need

- Python 3 with Pillow (`pip install pillow`).
- The official client jars of **1.2.5, 1.5.2, 1.6.4 and 1.7.10**. Mojang's list is
  `https://piston-meta.mojang.com/mc/game/version_manifest_v2.json`: open the version's `url`, then
  `downloads.client.url`.
- The `assets` folder of a launcher that has started 1.5.2 and 1.7.10 once each (`indexes/pre-1.6.json`,
  `indexes/1.7.10.json` and `objects/`). The 1.6.4 and 1.7.10 jars have no sounds, and only English.
- The base data: the `assets/` and `resources/` folders of a 1.2.5 build of this project (console menus, skins, button
  icons). If you only have an `assets.pak`, `scripts/unpack_pak.py` opens it.

A jar is a zip. Unpack them next to the repository like this (the scripts look for `src125` beside `src152`):

```text
mcp-diff/src125/   the 1.2.5 jar     (terrain.png, gui/items.png, lang/)
mcp-diff/src152/   the 1.5.2 jar     (textures/blocks, textures/items, lang/)
mcp-diff/src164/   the 1.6.4 jar     (assets/minecraft/textures, .../lang)
mcp-diff/v1710/jars/minecraft.jar    the 1.7.10 jar, as it is
mcp-diff/v1710/jarassets/            the same jar, unpacked
```

In the commands, `<A>` is the launcher's `assets` folder and `<M>` is `mcp-diff`. Run them from the repository root.

## 2. 1.5.2 layer

```text
python -I scripts/port152/build_textures_152.py --repo . --base-data <base data> --source <M>/src152
       --launcher-assets <A> --output-data build/port152-data --output-pak build/port152-assets.pak
       --report-json build/port152-report.json --preview build/port152-preview.png
```

It lays the textures out in the 256x256 sheets the game draws from, and rewrites
`src/net/minecraft/src/Texture152Atlas.h` (which cell each texture is in). That header is already in the repository: if
`git diff` shows changes in it, your jars or base data are not the same as ours.

## 3. 1.6.4 layer

Copy `build/port152-data` to `build/port164-data`, then:

```text
python -I scripts/port164/build_blocks164_atlas.py --source <M>/src164/assets/minecraft/textures/blocks --out build/port164-data/assets/blocks164.png
python -I scripts/port164/add_charcoal_icon.py <M>/src164 build/port164-data/assets/gui/items.png
python -I scripts/port164/add_horse_assets.py --src164 <M>/src164 --assets <A> build/port164-data
python -I scripts/port164/add_leash_assets.py --src164 <M>/src164 build/port164-data
python -I scripts/port164/merge_lang_164.py --src164 <M>/src164 --assets <A> build/port164-data/assets/lang
```

## 4. 1.7.10 layer

```text
python -I scripts/port1710/build_data_1710.py --src-data build/port164-data --out-data build/port1710-data
       --jar <M>/v1710/jars/minecraft.jar --src164 <M>/src164 --src152 <M>/src152 --report build/port1710-report.json
python -I scripts/port1710/add_game_assets_1710.py --data build/port1710-data --jar-assets <M>/v1710/jarassets/assets/minecraft
python -I scripts/port1710/merge_lang_1710.py --jar <M>/v1710/jars/minecraft.jar --assets <A> build/port1710-data/assets/lang
```

1. `build_data_1710.py` swaps every vanilla texture for the one in the 1.7.10 jar and builds `blocks164.png` with the
   new blocks (acacia, dark oak, stained glass, packed ice, the new flowers...). The report lists each change.
2. `add_game_assets_1710.py` adds the new items: the fish and the command block minecart.
3. `merge_lang_1710.py` adds the 1.7.10 names in every language, taken from Mojang's own files.

## 5. Compile

The title id gives 1.7.10 its own saves, apart from the other versions.

```text
set XBOX_XDK_ROOT=C:\path\to\xdk\5849\sdk\XDK\xbox
cmake --preset xbox-public-exp -DXBOX_DATA_DIR=<full path>/build/port1710-data -DXBOX_TITLE_ID=0xFFFF4F47 -DXBOX_VERSION_LABEL=1.7.10
cmake --build --preset xbox-public-exp
```

Use `xbox-public` for the normal build.

## 6. Optional: assets.pak

One file loads faster than thousands. Put it next to the `.xbe`. Short sounds are stored already decoded, so the console
does not have to do it while playing. Build the converter once, from a Visual Studio x86 prompt:

```text
cl /O2 /EHsc /arch:IA32 /fp:precise /I external\stb tools\pcm_sfx\pcm_sfx.cpp src\pc\external\stb_vorbis.cpp /Fe:tools\pcm_sfx\pcm_sfx.exe
python -I tools/pcm_sfx/make_pcm_pak.py build/port1710-data <temporary folder> assets.pak
```

The blocks of newer versions ("New features") have a separate file, `newfeatures.pak`: see [NEWFEATURES.md](NEWFEATURES.md).

## Not covered here

The console menus and skins come with the base data, and the ChocoCraft art is in `scripts/chococraft/`. These steps do
not create them. If your base data is older than ours, some menus or mods can miss pictures. This guide was written from
the scripts and the notes of our own build; the whole chain has not been repeated from zero in one go.
