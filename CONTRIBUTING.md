# Contributing to Rally Championship Xtreme Mod

For a playable installation, use the [illustrated installation guide](README.md#installation). This page is for building and testing the mod. Start a branch from `main`. In your pull request, describe the change, how you built it and which tests you ran.

## Build from a clean checkout

Use 64-bit Windows with .NET Framework 4.8 and its Framework64 C# compiler, Python 3.12 and Zig 0.13.0. Python uses only the standard library. Supply a clean, **updated edition** installation with the reference set of 56 car archives, 37 level archives and five menu languages. The release installer also supports original edition launchers. The builder requires the reference archives, including the updated Kenya 2 file.

Run the following from PowerShell, replacing the game and compiler paths.

```powershell
git clone https://github.com/demetreio/RCE_mod.git
Set-Location RCE_mod
python -B work/installer/build.py --game 'D:\Games\RallyExtreme' --zig 'D:\Tools\zig\zig.exe'
```

Omit `--zig` if Zig 0.13.0 is on PATH. The builder reads the game without changing it. It compiles the 32-bit renderer, generates scenery, builds Sabaduri Forest and packages tree collision changes. The single distributable is **`outputs/RCX-Mod-Setup.exe`**. Install it on a separate copy for playtesting.

- After changing only the setup interface, run `python -B work/installer/build.py` to reuse the cached packages.
- To rebuild the renderer and Georgian Rally with cached original scenery placements, repeat the full build command with `--reuse-scenery`.
- After changing stage generation, the recipe or original scenery, run the full build again. Generated files under `work/installer_scratch/`, `work/texture_work/` and `work/texinfo/review.tsv` are disposable after tests finish.

## Test installation and recovery

Close the game. Use the same clean game as read-only input. Leave at least 3 GB free on the checkout drive in addition to the build caches. Run the tests one at a time because setup prevents concurrent installs and restores.

```powershell
python -B work/installer/test_restore.py --game 'D:\Games\RallyExtreme' --variant all
```

The suite runs the packaged EXE from a disposable copy. It verifies selected files, checks that unselected files stay intact, simulates a settings change and compares the restored tree by SHA-256. It also checks a sample player profile and controller settings. The Georgian Rally variants verify the packed course and its collisions.

| Argument | Scope |
| --- | --- |
| `--variant both` (default) | Recommended options and a full install with Georgian Rally |
| `--variant choices` | Core only, controls only, cars only, scenery with 4K, and Georgia alone |
| `--variant all` | Both groups, including interrupted restores |
| `--variant core`, `controls`, `cars`, `mixed`, `georgia-only`, `base` or `georgia` | One named configuration |
| `--normal-only` or `--interrupted-only` | One recovery path |
| `--restore-setup` followed by a setup EXE path | Restore with another compatible build |

To check retail compatibility, provide an original launcher and Kenya 2 archive from a separate local game. The test substitutes these files only in its disposable copy.

```powershell
python -B work/installer/test_restore.py --game 'D:\Games\RallyExtreme' --variant mixed --classic-launcher 'D:\Games\Retail\Rally.exe' --classic-kenya 'D:\Games\Retail\Data\Levels\Kenya2.rcx'
```

Also open the actual setup window beside a fresh game. Check folder discovery, **Browse…**, drag and drop, dependencies, **Reset choices**, the space estimate, install, play buttons and **Restore original…**. Confirm that the original edition disables Xbox and Georgian Rally. On an updated copy, check that selecting only Georgian Rally leaves the original stage archives unchanged.

## Check display and scenery changes

The repository includes the generated Direct3D 8 interface. If you edit its generator, run `python -B work/renderer/generate.py --zig 'D:\Tools\zig\zig.exe'` and review the changes to `work/renderer/dispatch.h`.

With Zig 0.13.0 on PATH, run the menu layout regression from the repository root.

```powershell
zig cc -O2 -UNDEBUG work/menu-regression.c -o work/installer_scratch/menu-regression.exe
& ./work/installer_scratch/menu-regression.exe
```

The following tests use the installed textures and placement files from a separate Georgian Rally profile. The Direct3D 8 test simulates the selection fields and checks the poster draw off-screen at both resolutions. The woodland test checks the number of trees drawn with decorative objects enabled and disabled.

```powershell
$tests = (Resolve-Path work/installer_scratch).Path
zig cc -target x86-windows-gnu -O2 work/check_georgia.c -o "$tests/check_georgia.exe" -ld3d8 -luuid -luser32
zig cc -target x86-windows-gnu -O2 -UNDEBUG -DRCX_GEORGIA work/check_woodland.c -o "$tests/check_woodland.exe" -ld3d8 -luuid -luser32
Push-Location 'D:\Games\RallyExtreme Georgian Rally\Data'
try {
    & "$tests/check_georgia.exe"
    & "$tests/check_woodland.exe"
} finally { Pop-Location }
```

For renderer changes, use a separate playable copy to check the car selection text and mouse alignment, the gauges during a race and 4K scaling on an ultrawide display. For scenery changes, include a course, camera position and relevant settings so reviewers can compare the same view. Check roadside placement and distant scenery as well as frame rate. Test a trunk impact off the road and check that setting `Woodland=0` leaves the solid trees visible. In Georgia, check the pre-race artwork and read the start and finish gates from the approach. Then return to Scotland and check that it still shows its original artwork.

## Check controller and keyboard changes

Run the input regression from the repository root. It uses simulated devices and checks analog ranges, binding changes, keyboard handoff, disconnects, focus loss and menu input.

```powershell
zig cc -target x86-windows-gnu -O2 work/check_controls.c -o work/installer_scratch/check_controls.exe
& ./work/installer_scratch/check_controls.exe
```

With a controller connected, use **Controls** to preview a stick and both triggers. Try changing a key and swapping two pad assignments. In the next race, check light steering, half throttle, braking, shifting and holding Pause. Unplug the controller off the line and verify the keyboard still works. Check that the same assignments load with the 4K launcher.

## Keep the repository small

Commit source, tests, documentation and original mod artwork. Keep game archives, player files, local paths, extracted textures, compilers, backups and generated installers out of Git. The release recipe records build instructions and hashes. If a change affects those hashes, regenerate and review the recipe and stage signatures against a verified reference build. Keep the verification checks enabled.

## Artwork

The mod uses original tree and ground texture sheets created with OpenAI image generation. Both sheets are in `work/woodland/`.

## Georgian Rally sources

The asphalt route follows Sh30 towards Tianeti. The builder smooths the road, blends the nearby terrain into the hills, and generates the trees, roadside details, timing gates and pace notes. The road and scenery are an approximation.

- `work/georgia/sabaduri.geojson` contains the route and source way IDs. Road data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), licensed under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/).
- `work/georgia/terrain.csv` and the route elevations use [Mapzen Terrain Tiles](https://registry.opendata.aws/terrain-tiles/), Skadi N41E044. Global SRTM terrain data courtesy of the U.S. Geological Survey. The terrain grid spacing is 40 m.
- `work/georgia/sabaduri.png` is original artwork made with OpenAI image generation. `RallyArt.cs` prepares the two panels and the event logo. The renderer selects them only for Georgia.
- `work/georgia/verify.py` reads the packed stage back and checks the driving line, collision data, timing gates, pace notes and scenery.
