# Rally Championship Xtreme graphics mod

The Windows mod uses the primary display resolution or renders at 3840 × 2160 and scales to fit the display. Both modes use a centered 4:3 menu and keep the race gauges together.

## Install and restore

1. Close the game. Run `Rally Xtreme Graphics Setup.exe` on 64-bit Windows with .NET Framework 4.8 and at least 2.1 GB free on the game drive (2.2 GB with Georgian Rally).
2. Drag the original `Rally.exe` onto the window, or click **Browse**. The installer also finds the game if placed next to it.
3. Optionally check **Install Georgian Rally** to add the 6.17 km Sabaduri Forest stage. The box is off by default.
4. Click **Install mod**. Setup verifies the original files, builds the textures locally, and keeps the originals in `RCX Graphics Backup`. Keep that folder while using the mod.
5. Choose **Play native** or **Play in 4K**. The two game executables are `Rally.exe` and `Rally4K.exe`. The latter scales 16:9 to fit with side bars on ultrawide displays.

For Sabaduri Forest, choose **Single Stage → Georgia → Stage 1**. You can also press **G** on the stage selection screen. Georgia has its own selector and uses a vacant course record. All 24 original stages remain available. This one-stage event uses single-stage scoring. The championship calendar is unchanged.

To change the optional stage selection after installing, restore the original files first, then run setup again with your preferred setting. The optional installation checks and backs up the five original menu language files. Restore with the same setup version to remove the stage and recover the original text.

To undo the installation, open setup again, select the same game and use **Restore original**. Setup restores the previous game files and display configuration. It does not roll back saves, progress, profiles, or replays. If power is lost during installation, reopen setup to recover before launching the game.

The supported version is the working 851,968-byte compatibility build below, with its input libraries and matching 56 car and 37 stage files. Other builds are rejected before the game is changed. Use a writable local game folder. Setup runs as the current Windows user. It runs offline. It includes the graphics renderer, original artwork, placement data and texture generation code. It reads the player's own game to produce both launchers and all updated archives.

If an older setup shows **Recovery needed** and **Access to the path is denied**, leave the backup in place. Close the game and use **Restore original** with setup 2.5. It can resume a 2.4 restore and preserves the ownership of the original files. If a file is locked, close the program using it and retry.

## Build from a clean checkout

Use 64-bit Windows with .NET Framework 4.8 and its Framework64 C# compiler, Python 3.12 and Zig 0.13.0. Python uses only the standard library. The repository contains the mod source and artwork. You supply a supported local copy of Rally Championship Xtreme.

Run these commands in PowerShell, replacing the example paths with your game and compiler locations.

```powershell
git clone https://github.com/demetreio/RCE_mod.git
Set-Location RCE_mod
python -B work/installer/build.py --game 'D:\Games\RallyExtreme' --zig 'D:\Tools\zig\zig.exe'
```

If Zig 0.13.0 is on PATH, omit `--zig` and its argument. The builder reads the 93 original archives, compiles the 32-bit renderer and generates scenery for the 24 original courses and a separate package for Sabaduri Forest. The package contains the new mesh, textures, scenery, pace notes and edits for the player's local files. The installer reconstructs the new archive from a verified stage during installation. If you select a game with a complete installation of this mod, the builder reads its preserved originals. It writes build data under `work/` and produces `outputs/Rally Xtreme Graphics Setup.exe`. The game folder stays unchanged during the build.

For installer-only C# changes, reuse the cached scenery by running `python -B work/installer/build.py`. Use the full command again after changing the renderer, scenery, artwork or recipe. For testing instructions and guidelines for pull requests, see [CONTRIBUTING.md](CONTRIBUTING.md).

To rebuild the Georgian Rally package after changing only that stage, repeat the full build command with `--reuse-scenery`. This reuses the cached graphics mod and rebuilds the optional renderer and stage. Setup runs offline without Python or Zig on the player's PC.

## Georgian Rally sources

The asphalt route follows Sh30 towards Tianeti. The builder smooths the road, blends the nearby terrain into the hills, and generates the trees, roadside details, timing gates and pace notes. The road and scenery are an approximation.

- `work/georgia/sabaduri.geojson` contains the route and source way IDs. Road data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), licensed under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/).
- `work/georgia/terrain.csv` and the route elevations use [Mapzen Terrain Tiles](https://registry.opendata.aws/terrain-tiles/), Skadi N41E044. Global SRTM terrain data courtesy of the U.S. Geological Survey. The terrain grid spacing is 40 m.
- `work/georgia/verify.py` reads the packed stage back and checks the driving line, collision data, timing gates, pace notes and scenery.

## Files

- `work/renderer/` contains the 32-bit Direct3D 8 wrapper and its interface generator. The generated `dispatch.h` is included.
- `work/RallyHD/Data/` contains the two display settings files used by the local mod. In `xtreme.cfg`, the little-endian 32-bit values at offsets 8 and 12 are the display width and height.
- `work/codec/` and `work/texinfo/` contain the texture tools, archive reader, checks and material assignments.
- `work/menu-regression.c` checks both resolutions using the local trace when available or the eight distinct menu panel rectangles in `work/menu-panels.tsv`. Run the test from the repository root.

## Optional development stages

The following lower-level steps are for changing how the artwork and release recipe are generated. Skip them to build or test the current installer. They use local development copies of the game under `work/` and assume Zig is installed in `work/compiler/ziglang/`. After validating a new reference build, use `python -B work/installer/freeze.py <unmodified-game> <reference-mod>` to regenerate the release recipe and stage signatures. Review changes to both files before committing.

1. `RallyTest` holds the working 1080p game. Its `Rally.exe` has SHA-256 `66bc16017420ccab8a88731023036ed90920f1dcd455255d973400288ff59a1c`. The archive packer checks its inputs against the hashes in `work/installer/recipe.tsv.gz`.
2. The intermediate `Ultrawide` copy uses the same executable with a little-endian float of `3440 / 1440` at offset `0xA12B0`. The resulting hash is checked by `stage_hd.py`.
3. `archive_jobs.py extract` indexes the original textures. `BuildTextures` reads `texture_work/input` and writes `texture_work/output`. Run `archive_jobs.py pack finish overlay part stage` to build the intermediate archives.
4. `BuildTerrain` takes `texture_work/input`, `terrain_work` and `texinfo/materials_plus.json`. It applies material-specific detail to 1,279 unique textures.
5. Start `RallyHD` from the intermediate copy with the tracked display settings. With the compiled `renderer/rcx8.dll` in place, `stage_hd.py` writes the updated levels, renderer and both launchers to `RallyHD`. The script enables tracing for tests.

## Stage vegetation

The stage texture pass shades each canopy and grass patch at multiple scales. The original tree shapes and the transparency of their cutouts stay intact. The optional 3D pass draws extra grass only near the camera. Set `Grass3D=0` under `[Interface]` in `Data/RCX-Graphics.ini` and restart to disable this pass.

Run the following in PowerShell from the repository root after preparing the local build above. The original terrain texture index and `texinfo/review.tsv` come from `archive_jobs.py extract` and `texinfo/materials.py`. Use a clean HD copy as input to avoid applying the lighting twice.

```powershell
python work/vegetation.py extract
& "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /optimize+ /out:work\veg_scratch\BuildVegetation.exe /r:System.Web.Extensions.dll work/codec/DxtCodec.cs work/codec/Meadow.cs work/codec/Canopy.cs work/codec/BuildVegetation.cs
& ./work/veg_scratch/BuildVegetation.exe work/veg_scratch
python work/vegetation.py pack
python work/grass_points.py
python work/grass_index.py
python work/check_vegetation.py
Push-Location work/renderer
& ../compiler/ziglang/zig.exe cc -target x86-windows-gnu -shared -O2 rcx.c -o ../veg_scratch/rcx8.dll -ld3d8 -luuid
Pop-Location
```

The output under `work/veg_scratch` contains the renderer for the mod directory, 37 stage files for `Data/Levels`, and the matching `RCX-Grass` directory for `Data`. The texture index identifies the active stage and must be built after packing. The grass data uses the surface mesh and driving line of each course. Arcade variants share the same coordinates. The original driving line, stage geometry and collision grid stay unchanged.

## Extended scenery

The renderer draws ten tufts per group up close and progressively simplifies the blades out to 64 metres. The slope files keep new roots on the ground and restrict spread along mixed surfaces, roads and water. Each stage's scene camera has twice its previous range. The mod launchers raise the scene camera ceiling from 1,000 to 2,000 metres so the longer courses can use their full settings. The individual stage ranges are 700 to 1,600 metres. The in-game Farplane Limit still applies.

Run these commands after the stage vegetation build. Use the clean `RallyHD` files as the launcher baseline.

```powershell
python work/grass_spread.py
python work/skyline.py
python work/stage_distance.py
Push-Location work/renderer
& ../compiler/ziglang/zig.exe cc -target x86-windows-gnu -shared -O2 rcx.c -o ../distance_scratch/rcx8.dll -ld3d8 -luuid
Pop-Location
& ./work/compiler/ziglang/zig.exe cc -O2 work/check_blades.c -o work/distance_scratch/check_blades.exe
& ./work/distance_scratch/check_blades.exe
```

In a test copy of the vegetation build, use the new launchers and renderer from `work/distance_scratch`. Copy its `Levels` and `RCX-Grass` contents into the corresponding folders under `Data`. Retain the numbered root files from the first vegetation pass. Run `python work/stage_distance.py path/to/Data` to check the assembled build.

## Woodland and roads

Both launchers share the same scenery and stage files. To hide the extra trees, shrubs, bracken, rocks and fallen logs, set `Woodland=0` under `[Interface]` in `Data/RCX-Graphics.ini` and restart the game. This switch is independent of `Grass3D`. The updated road and forest floor textures are part of the stage archives.

The tree targets use estimates of freestanding trees from connected mesh components. Multi-part trees and distant forest walls make the original number approximate. For each stage the placement generator adds nine trees per estimated original. It samples the ground height from terrain triangles, checks the racing line and excludes road and water surfaces. The new scenery is visual only. Trees and shrubs use two crossing textured planes. Rocks and logs have solid geometry. The renderer draws extra trees up to 550 m and smaller scenery up to 170 m, within the stage camera range.

The original source sheets and imagegen prompts are in `work/woodland`. The material compiler builds transparent foliage mipmaps, procedural rock and timber textures. The road tool uses the fine detail from the ground sheet with the original surface colours and markings. On three Welsh blends shared by both passes the packer keeps the leaf-covered version.

Build after the extended scenery step, from the repository root.

```powershell
python work/leaf_litter.py
python work/road_surface.py
python work/woods.py
python work/woodland.py
Push-Location work/renderer
& ../compiler/ziglang/zig.exe cc -target x86-windows-gnu -shared -O2 rcx.c -o ../leaves_scratch/rcx8.dll -ld3d8 -luuid
Pop-Location
& ./work/compiler/ziglang/zig.exe cc -target x86-windows-gnu -O2 work/check_woodland.c -o work/leaves_scratch/check_woodland.exe -ld3d8 -luuid
Push-Location work/leaves_scratch
& ./check_woodland.exe
Pop-Location
```

In the extended scenery test copy, replace `rcx8.dll` with the newly compiled renderer. Merge `work/leaves_scratch/Levels` and `work/leaves_scratch/RCX-Grass` into their counterparts in `Data`. Keep the existing root and slope files. The new `stages.bin` matches the rebuilt archives. Run `python work/woodland.py path/to/Data` to verify the assembled build. Placement counts and distances are recorded under `work/leaves_scratch/geometry`.
