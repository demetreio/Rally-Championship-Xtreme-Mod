# Player guide

[Download v3.6.0](https://github.com/demetreio/Rally-Championship-Xtreme-Mod/releases/download/v3.6.0/RCX-Mod-Setup.exe) · [Quick start](../README.md) · [Screenshots](screenshots.md)

| I want to… | Go to |
| --- | --- |
| Install the mod | [Requirements and setup](#installation) · [Supported game versions](#supported-game-versions) |
| Pick upgrades | [What’s included](#upgrades) · [Scenery and effects](#scenery-and-effects) |
| Race | [Restart a race](#restart-a-race) · [Georgian Rally](#georgian-rally) · [Impreza](#2004-subaru-impreza-wrx-sti) · [Mustang](#1965-ford-mustang-fastback-gt) |
| Set up controls | [Xbox and keyboard](#controls) · [Replays](#post-stage-replays) |
| Update or uninstall | [Restore or change upgrades](#restore-or-change-upgrades) · [Garage progress](#garage-progress) |
| Fix a problem | [Troubleshooting](#troubleshooting) |

## Installation

Use a complete, unmodified copy of Rally Championship Xtreme on 64-bit Windows with .NET Framework 4.8. Install or extract the game to a writable local folder such as `D:\Games\RallyExtreme`. All eight upgrades together need **2.62 GB** plus room for copies of your player data.

1. Close the game. If a previous version of the mod is installed, [restore the originals](#restore-or-change-upgrades) first.
2. Set your primary display to the resolution you want for racing. Use a landscape resolution of at least 1024 × 720.
3. Put **RCX-Mod-Setup.exe** beside **Rally.exe** and run it. Setup can also find a single game folder one level below it. If the path is wrong, drag the game folder onto the window or click **Browse…** and select **Rally.exe**.
4. Choose your [upgrades](#upgrades) and click **Install mod** once. Leave setup open while it builds the files. Keep the installer and **RCX Graphics Backup** in the game folder.
5. At **Ready to race**, click **Play** or **Play ultrawide** for your saved resolution. **Play in 4K** renders at 3840 × 2160 with side bars on ultrawide screens.

<details>
<summary>See the three setup screens with every upgrade selected</summary>

![All eight options selected on the original CD edition](images/options.png)

![Setup building the stage archives](images/installing.png)

![Ready to race with Play ultrawide, Play in 4K, Controls and Restore original](images/installed.png)

</details>

<details>
<summary>Check the download and game folder</summary>

Download the EXE from [release assets](https://github.com/demetreio/Rally-Championship-Xtreme-Mod/releases/tag/v3.6.0). Setup works offline. You only need the one installer alongside your game files.

```text
RallyExtreme\
├── RCX-Mod-Setup.exe     ← the file you just downloaded
├── Rally.exe             ← the game's launcher
├── Mss32.dll
└── Data\
    ├── Cars\
    ├── Levels\
    └── …                 other game files
```

Open PowerShell in this folder and run `Get-FileHash -LiteralPath .\RCX-Mod-Setup.exe -Algorithm SHA256`. The v3.6.0 installer should match this value, ignoring letter case.

`249671279fdc09cb30f38029b4898d90f6b4a7bae892af65e86389ae4e0fa911`

</details>

## Restart a race

Pause a solo race, select **Restart** below **Continue**, then choose **Yes**. The same stage reloads with the same car and a fresh countdown. **No** is selected by default and resumes the current run.

Restart works with the original controls and with the optional Xbox and keyboard bindings. It stays hidden in multiplayer, recce and replays.

## Upgrades

Every install includes display setup, centered 4:3 menus, corrected gauges, a larger pause menu, race restart and automatic backup. Dirt builds up on standard and HD car textures. On the updated edition, tyres kick up larger clouds of dust and snow at speed.

**Reset choices** selects the first five options below. Each extra car and Georgian Rally is optional. Clear all boxes to install just the core features.

| Option | What changes |
| --- | --- |
| 4K launcher | Adds `Rally4K.exe` alongside the normal launcher. |
| HD car textures | Updates paint, details and finishes across 56 car archives. |
| Stage scenery | Adds new roadsides, grass, leaf cover, trees, animated spectators and camera flashes to the 24 original stages. Beaches and farmland stay more open. |
| Solid tree trunks | Makes the extra trees on the original stages solid. Requires **Stage scenery**. |
| Xbox and keyboard | Adds analog steering, triggers, vibration and [remappable controls](#controls). |
| Georgian Rally | Adds [Sabaduri Forest and Turtle Lake Uphill](#georgian-rally) with solid trees, even with **Stage scenery** off. |
| 2004 Subaru Impreza WRX STI | Adds [Impreza STI '04](#2004-subaru-impreza-wrx-sti) to WRC. |
| 1965 Ford Mustang Fastback GT | Adds [Mustang GT '65](#1965-ford-mustang-fastback-gt) to Classic. |

## Scenery and effects

Press **F8** during a stage to switch the new lighting on or off for that session. To turn off individual effects, close the game and edit the existing settings under `[Interface]` in `Data\RCX-Graphics.ini`. Save the file and start the game again.

| To turn off | Set this value |
| --- | --- |
| Camera flashes while keeping the crowd | `CameraFlashes=0` |
| Extra spectators and their flashes | `Spectators=0` |
| Wind in grass, shrubs and trees | `VegetationWind=0` |
| Dust, mud and snow on the car | `CarDirt=0` |

To keep the original engine audio, leave `Exhaust=0` and `Turbo=0` under `[Sound]`.

## 2004 Subaru Impreza WRX STI

Select **2004 Subaru Impreza WRX STI** in setup. After installation, open **Single Stage**, choose a stage, then select **WRC → Impreza STI '04**. Both launchers keep all 28 original cars.

![Side view of the blue number 1 Impreza with gold wheels and six gold stars on the doors](images/impreza-sti-04.png)

The 2004 car has a six-speed gearbox, a 320 bhp engine tune and a blue and gold livery. Setup builds the new car from the original 2001 Impreza files in your game folder. You can leave **HD car textures** off.

See the [save folders for each garage](#garage-progress) before moving your player data.

## 1965 Ford Mustang Fastback GT

In the installer, select **1965 Ford Mustang Fastback GT**. Open **Single Stage**, choose a stage, then select **Classic → Mustang GT '65**.

![Offline preview of the 1965 Mustang Fastback from the front and rear, with blue racing stripes on ivory paint](images/mustang-fastback-65.png)

*Offline render of the race model.* The GT350 tribute styling includes twin blue stripes, a hood scoop, louvered rear quarters, five-spoke wheels and three vertical taillights on each side.

The in-game tune pairs a 271 bhp 289 V8 with four forward gears and rear-wheel drive. The Mustang has its own dashboard, wood-rim steering wheel, bucket seats and rear bench. Use **1** or **2** to cycle through camera views. The wheel turns with the driver’s hands. The dashboard dials are decorative. The HUD shows live speed and revs. Setup uses your original Stratos files for the running gear, crew, engine sound and timing icon. You can leave **HD car textures** off.

## Garage progress

Choose either car for 29 cars or both for 30. All 28 original cars remain available.

Each car selection has its own progress. Setup copies missing saves, profiles, records and replays from the original game and keeps any existing copies. Reinstall the same combination to resume that progress.

For manual backups, keep `GarageXX`, `SavedXX`, `ClipsXX`, `GlobalXX.dat`, `RallyXX.dat`, `TrackXX.dat` and `TimesXX.dat` under `Data`. Replace `XX` with the suffix for your garage.

| Extra cars selected | Suffix | Example profile folder |
| --- | --- | --- |
| Impreza only | `04` | `Data\Garage04` |
| Mustang only | `65` | `Data\Garage65` |
| Both cars | `30` | `Data\Garage30` |

## Georgian Rally

Open **Single Stage → Georgia**, then choose the stage name above the blue panels. The selected name turns blue. Press the silver **STAGE 1** or **STAGE 2** button below the description to start. You can also press **G** to open Georgia and press it again to switch stages. The mouse and Xbox menu pointer both work, and each selection plays the original menu click.

| Stage | Length | Route |
| --- | ---: | --- |
| 1 · Sabaduri Forest | 6.17 km | Follow Sh30 toward Tianeti through the forest. |
| 2 · Turtle Lake Uphill | 2.56 km | Climb from Vake Park to Turtle Lake in Tbilisi, from about 520 m to 699 m. |

On Turtle Lake Uphill the three main switchbacks turn right, left, then left. Look for the wooden fence near the apartments, the museum gatehouses and the stone tower at the last tight bend. The buildings, five sections of wooden fence and four steel guardrails are solid. Driveways and the museum entrance remain open.

![Turtle Lake Uphill selected above the stage details and silver Stage 2 button](images/turtle-lake-menu.png)

Georgia is a standalone selection. Each original rally keeps its four stages, and the championship schedule stays unchanged. Replays recorded on the mirrored v3.1 preview of Turtle Lake may no longer follow the road.

## Controls

If you installed **Xbox and keyboard**, close the game and open **Controls…** in setup. Connect an Xbox or XInput-compatible controller. **Auto** uses the last active controller. Choose a player number to lock input to one device.

![Driving controls editor showing the Xbox and keyboard assignments, controller settings and Save controls](images/controls.png)

1. Choose a controller input from a dropdown, or click a keyboard key and press its replacement. Press **Esc** to cancel. Assigning an input twice swaps the two actions.
2. Select **Unbound** or click **×** to clear an assignment. Editing a key enables **Use custom keyboard bindings**. Turn it off to use the game's existing keyboard layout.
3. Adjust the stick deadzone, trigger threshold and sensitivity. **Rumble** defaults to **75%**. Set it to **0%** to turn off vibration.
4. Click **Save controls** and launch the game. Both launchers use `Data\RCX-Controls.ini`.

In the pause menu, move the highlight with the **D-pad** and press **A** to confirm.

In the main menus, move the pointer with the left stick, use **A** to click, **B** to go back, the D-pad to move and **Menu** to confirm. These shortcuts stay fixed. For a legacy DirectInput wheel, turn off **Enable Xbox controller** and keep the original keyboard layout.

### Post-stage replays

Once the five playback buttons appear, **D-pad left/right** moves the highlight and **A** activates it. The red icon shows the current playback mode. These shortcuts work independently of your driving bindings.

| Xbox button | Replay action |
| --- | --- |
| **Menu** | Play or pause |
| **LB** | Restart the replay |
| **RB** | Fast-forward at 4× speed. Press again for normal speed. |
| **B** | Leave the replay and continue to results |

## Restore or change upgrades

You can use v3.6.0 to restore backups from v3.0 through v3.5.2, including both 3.5 previews. Keep the entire backup folder until setup finishes.

1. Close the game and reopen **RCX-Mod-Setup.exe** in the same folder.
2. Check the folder path, choose **Restore original…** and confirm **Yes**.
3. Wait for **Original files restored**. To change components, choose your new options and click **Install mod** again.

Restore puts back the original game files and display settings. If setup created `Data\xtreme.cfg` on a fresh install, restore removes it. Saves, player profiles, replays and your saved controller bindings stay in place.

## Troubleshooting

| What you see | What to do |
| --- | --- |
| **Restart** is missing | Check that you installed v3.6.0 and paused a solo race. Updating the installer alone leaves the previous mod in place. |
| **No game found** | Extract or install the game first. Click **Browse…** and select the game's `Rally.exe`. If you have several copies, check the selected folder carefully. |
| **Check this folder** or a missing file | Check for `Mss32.dll`, `Data\Cars` and `Data\Levels`. Use a complete game folder. The mod does not supply missing game files. |
| **Xbox and keyboard** or **Georgian Rally** is unavailable | On the original edition, use v3.3.5 or later. If an earlier mod is installed, restore the original files first, then select your upgrades. Check that setup recognizes the game folder. |
| **Impreza STI '04** is missing | Check whether **2004 Impreza WRX STI** appears on the **Ready to race** screen. If it does, choose **WRC** in the car selector. Otherwise restore and reinstall with **2004 Subaru Impreza WRX STI** selected. |
| **Mustang GT '65** is missing | Check that setup lists the Mustang under **Installed upgrades**. Find it in **Single Stage → Classic**. To add it to an existing installation, restore the original files first, then select the Mustang in setup. |
| **Solid tree trunks** is unavailable | Select **Stage scenery**, then enable **Solid tree trunks**. Both Georgian stages always have solid trees. |
| Unsupported launcher, archive or settings | Restore earlier mods or select a clean, matching copy. A matching filename or file size alone is insufficient. Keep your saves and backups. |
| **Recovery needed** after an interruption | Leave `RCX Graphics Backup` intact. Close the game, reopen setup beside it and use **Restore original…** before playing or reinstalling. |
| Access denied or a locked file | Close the game and other copies of setup. Use a writable local folder with a short path. Keep the entire folder and backup together if moving an existing install. Retry restore with this version. |

## Supported game versions

Setup checks the launcher and the original files needed by your choices. Both the original and updated editions support all eight options. Setup uses the controller bindings and stage layout that match your copy. Modified launchers and other releases may be incompatible.

**Original CD edition** · Install the full game to your hard drive first. When setup recognizes the **Original CD edition**, the standard and 4K launchers can run without the disc. This also works if you clear all optional upgrades. **Restore original…** restores the original launcher and its CD requirement.

<details>
<summary>Check your original Rally.exe using PowerShell</summary>

Open PowerShell in the game folder before installing the mod and run this command.

```powershell
Get-FileHash -LiteralPath .\Rally.exe -Algorithm SHA256
```

| Edition | Size in bytes | Accepted SHA-256 |
| --- | ---: | --- |
| Updated | 851,968 | `66bc16017420ccab8a88731023036ed90920f1dcd455255d973400288ff59a1c` |
| Original CD | 770,048 | `efc94948966ffe14b5dcfef6ea2b712db6f1e817b044dd0823c7425fa231a355` |
| Original | 770,048 | `522e21b77cbb89a927a8126776210baacb01b47d721c69ffdda53a7e5d70d971` |
| Original | 770,048 | `cb6064fa8b706cf1faaa2c0e28578d0dbdf1d8c0761b4d55783640ce717bcee7` |
| Original | 770,048 | `09d93800a96a322f62550264feffc42491c46664b0cccee2dc0c761286dff4b0` |

The setup program verifies selected car and stage archives separately. Georgian Rally uses the original `Data\Levels\scottish2.rcx` as a template. It also needs the original English, French, German, Italian and Spanish menu files.

</details>

## Credits

The mod uses original tree and ground texture sheets created with OpenAI image generation. Both sheets are in `work/woodland/`.

### Georgian Rally sources

The builder smooths the roads, blends the nearby terrain into the hills, and generates trees, roadside details, timing gates and pace notes. Both stages approximate the real roads and scenery.

- `work/georgia/sabaduri.geojson` contains the route and source way IDs. Road data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), licensed under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/).
- `work/georgia/turtle.geojson` includes the approach and [Turtle Lake Ascent](https://www.openstreetmap.org/way/194145652). `work/georgia/lake.py` uses a simplified [Turtle Lake shoreline](https://www.openstreetmap.org/way/28043570). Both use data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/).
- `work/georgia/buildings.py` uses approximate building positions and dimensions from © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/), including ways 92717457, 1238955128, 1238955129, 854190032, 511201696, 511201694 and [1365807810](https://www.openstreetmap.org/way/1365807810). `BuildingArt.cs` generates the facade, roof and paving materials. The installer contains no street photos.
- `work/georgia/terrain.csv`, `work/georgia/turtle.csv` and the route elevations use [Mapzen Terrain Tiles](https://registry.opendata.aws/terrain-tiles/), Skadi N41E044. Global SRTM terrain data courtesy of the U.S. Geological Survey. The terrain grid spacing is 40 m.
- `work/georgia/sabaduri.png` is original artwork made with OpenAI image generation. `RallyArt.cs` prepares the two panels and the event logo. It also draws the original Turtle Lake illustration and prepares separate panels for Stage 2.
