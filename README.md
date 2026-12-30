# Rally Championship Xtreme Mod

[Watch the mod demo on YouTube](https://youtu.be/sGbnTigslks)

**[Download RCX-Mod-Setup.exe](https://github.com/demetreio/Rally-Championship-Xtreme-Mod/releases/download/v3.5.2/RCX-Mod-Setup.exe)** · [Release notes](https://github.com/demetreio/Rally-Championship-Xtreme-Mod/releases/tag/v3.5.2) · [Restore the game](#restore-or-change-upgrades)

Put **one file** beside `Rally.exe`, open it and choose your upgrades. The installer uses your copy of Rally Championship Xtreme, works offline and saves the originals so you can undo the changes.

**New in v3.5.2** · Drive the [1965 Ford Mustang Fastback GT](#1965-ford-mustang-fastback-gt) in the Classic class. Choose the Mustang and the [2004 Subaru Impreza WRX STI](#2004-subaru-impreza-wrx-sti) together for a 30-car garage.

## Installation

### 1. Prepare the game folder

Use a complete, unmodified Windows copy of **Rally Championship Xtreme**. If you have a ZIP or RAR archive, extract it first. If you have a disc image or the game's own setup program, install the game first. Close the game before you start.

- Use 64-bit Windows with .NET Framework 4.8 and a local folder you can write to, such as `D:\Games\RallyExtreme`.
- Use a landscape primary display of at least 1024 × 720. Before installing, set the desktop to the resolution you want to use in the game.
- Leave at least **2.62 GB free** on the game drive for all upgrades. Allow extra space for copies of your player data if you add either car.
- **Upgrading from an earlier installer?** Close the game and use [Restore original](#restore-or-change-upgrades) before installing v3.5.2. Keep the backup folder until the restore finishes. If you no longer have your old installer, v3.5.2 can restore backups from v3.0 through v3.4.0 and both 3.5 previews.

### 2. Download the installer and put it beside Rally.exe

Download **[RCX-Mod-Setup.exe](https://github.com/demetreio/Rally-Championship-Xtreme-Mod/releases/download/v3.5.2/RCX-Mod-Setup.exe)** (105.7 MiB). You can also find it under **Releases → v3.5.2 → Assets**. The source code downloads are for developers.

Move the EXE into the folder that contains the game's `Rally.exe`. In File Explorer, these items should be together.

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

You don't need to create a settings file, install development tools or copy any files into `Data`.

<details>
<summary>Optional download check</summary>

Open PowerShell in this folder and run `Get-FileHash -LiteralPath .\RCX-Mod-Setup.exe -Algorithm SHA256`. The v3.5.2 installer should match the following value, ignoring letter case.

`7faea45f0110dd540e0c4202525ae53dfa30d105860272a4632ca81c240badee`

</details>

### 3. Open setup and choose your upgrades

Double-click **RCX-Mod-Setup.exe**. The **View on GitHub** link in the header opens this project in your browser. Check the **Game folder** shown at the top. Setup also recognizes a single game folder one level below it. If the path is missing or wrong, click **Browse…** and select `Rally.exe`, or drop the game folder onto the window.

Every install includes support for your display resolution, centered 4:3 menus, corrected race gauges, a larger centered pause menu and an automatic backup. On the updated edition, tyres also kick up larger, longer-lasting clouds of dust and snow at speed. Dirt builds up on both standard and HD car textures. Clear the boxes to skip the optional upgrades. **Reset choices** brings back the recommended selection. **Georgian Rally** and **2004 Subaru Impreza WRX STI** are off by default. This example shows all seven options selected.

![Original CD edition with all eight optional upgrades selected and the Install mod button at the bottom right](docs/images/options.png)

| Upgrade | What you get |
| --- | --- |
| **4K launcher** | A second launcher that renders at 3840 × 2160 and scales the 16:9 picture to fit your display. <br/>![RCX-20261226-075519-532-1920x1080-00.png](docs/images/RCX-20261226-075519-532-1920x1080-00.png)<br/>![RCX-20261226-074645-299-3440x1440-00.png](docs/images/RCX-20261226-074645-299-3440x1440-00.png)|
| **HD car textures** | Updated paint, details and finishes across 56 car archives. <br/>![RCX-20261226-074702-601-3440x1440-00.png](docs/images/RCX-20261226-074702-601-3440x1440-00.png)|
| **Stage scenery** | Updated roads, grass, leaf cover, trees, roadside objects and distant scenery on the 24 original stages. New planting rules keep more beaches and farmland clear. Includes animated spectators and occasional camera flashes. <br/>![RCX-20261226-075531-390-1920x1080-00.png](docs/images/RCX-20261226-075531-390-1920x1080-00.png)![RCX-20261226-075049-042-3440x1440-00.png](docs/images/RCX-20261226-075049-042-3440x1440-00.png)|
| **Solid tree trunks** | The extra trees on the original stages stop the car. Requires **Stage scenery**. Leave this off for decorative trees. |
| **Xbox and keyboard** | Analog steering and triggers, adjustable vibration and configurable driving controls. |
| **Georgian Rally** | Adds [Sabaduri Forest and Turtle Lake Uphill](#georgian-rally) as separate timed stages with solid trees. Works independently of **Stage scenery**. <br/>![RCX-20261226-074726-653-3440x1440-00.png](docs/images/RCX-20261226-074726-653-3440x1440-00.png)![RCX-20261226-074735-857-3440x1440-00.png](docs/images/RCX-20261226-074735-857-3440x1440-00.png)|
| **2004 Subaru Impreza WRX STI** | Adds the [320 bhp WRC car](#2004-subaru-impreza-wrx-sti) with separate player data. Works with or without **HD car textures**. |
| **1965 Ford Mustang Fastback GT** | Adds the [271 bhp Classic car](#1965-ford-mustang-fastback-gt) with rear-wheel drive, four gears and a custom cockpit. |

**Xbox and keyboard** is selected by default. Both cars and the Georgian stages are independent options. See [supported game versions](#supported-game-versions) if your copy looks different.

### 4. Install and let setup finish

Click **Install mod** once. Leave the installer open while it verifies the game files, builds the selected upgrades and saves the originals. Texture and scenery upgrades take longer. Wait for **Ready to race** before starting the game.

![Setup building stage archives and showing installation progress](docs/images/installing.png)

Keep the **RCX Graphics Backup** folder and the installer in the game folder. Setup uses that backup to restore the previous files and display settings.

### 5. Play

Reopen **RCX-Mod-Setup.exe** any time to see the installed upgrades, start the game or restore it. Only the buttons for installed features appear.

![Ready to race screen with Play ultrawide and Play in 4K, Controls, the installed upgrades and Restore original](docs/images/installed.png)

- **Play ultrawide** runs `Rally.exe` at the saved game resolution, such as 3440 × 1440 or 5120 × 1440. For standard aspect ratios the button says **Play**. The resolution appears below the label.
- **Play in 4K** runs `Rally4K.exe`. On an ultrawide screen, blank bars at the sides keep the 16:9 picture in proportion. Both modes center the menus.
- **Georgian Rally** adds two courses under **Single Stage → Georgia** on both editions.
- **2004 Subaru Impreza WRX STI** adds **Impreza STI '04** to the WRC class.
- **1965 Ford Mustang Fastback GT** adds **Mustang GT '65** to the Classic class.

### Scenery and effects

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

![Side view of the blue number 1 Impreza with gold wheels and six gold stars on the doors](docs/images/impreza-sti-04.png)

The 2004 car has a six-speed gearbox, a 320 bhp engine tune and a blue and gold livery. Setup builds the new car from the original 2001 Impreza files in your game folder. You can leave **HD car textures** off.

![In-game chase view of the 2004 Impreza WRX STI on a forest gravel stage](docs/images/impreza-sti-04-stage.png)

See the [save folders for each garage](#garage-progress) before moving your player data.

## 1965 Ford Mustang Fastback GT

In the installer, select **1965 Ford Mustang Fastback GT**. Open **Single Stage**, choose a stage, then select **Classic → Mustang GT '65**.

![Offline preview of the 1965 Mustang Fastback from the front and rear, with blue racing stripes on ivory paint](docs/images/mustang-fastback-65.png)

*Offline render of the race model.* The GT350 tribute styling includes twin blue stripes, a hood scoop, louvered rear quarters, five-spoke wheels and three vertical taillights on each side.

The in-game tune pairs a 271 bhp 289 V8 with four forward gears and rear-wheel drive. The Mustang has its own dashboard, wood-rim steering wheel, bucket seats and rear bench. Use **1** or **2** to cycle through camera views. The wheel turns with the driver’s hands. The dashboard dials are decorative. The HUD shows live speed and revs. Setup uses your original Stratos files for the running gear, crew, engine sound and timing icon. You can leave **HD car textures** off.

The Mustang and the 2004 Impreza are separate options, both off by default. Choose either for 29 cars or both for 30. All 28 original cars remain available. Allow 2.62 GB for all eight upgrades plus space for your player data. If you already have the mod installed, [restore the original files](#restore-or-change-upgrades) before changing your selection.

### Garage progress

Each car selection has its own progress. Setup copies missing saves, profiles, records and replays from the original game and keeps any existing copies. Reinstall the same combination to resume that progress.

For manual backups, keep `GarageXX`, `SavedXX`, `ClipsXX`, `GlobalXX.dat`, `RallyXX.dat`, `TrackXX.dat` and `TimesXX.dat` under `Data`. Replace `XX` with the suffix for your garage.

| Extra cars selected | Suffix | Example profile folder |
| --- | --- | --- |
| Impreza only | `04` | `Data\Garage04` |
| Mustang only | `65` | `Data\Garage65` |
| Both cars | `30` | `Data\Garage30` |

## Georgian Rally

Select **Georgia**, then choose the stage name above the blue panels. The selected name turns blue. Press the silver **STAGE 1** or **STAGE 2** button below the description to start. You can also press **G** to open Georgia and press it again to switch stages. The mouse and Xbox menu pointer both work, and each selection plays the original menu click.

| Stage | Length | Route |
| --- | ---: | --- |
| 1 · Sabaduri Forest | 6.17 km | Follow Sh30 toward Tianeti through the forest. |
| 2 · Turtle Lake Uphill | 2.56 km | Climb from Vake Park to Turtle Lake in Tbilisi, from about 520 m to 699 m. |

On Turtle Lake Uphill the three main switchbacks turn right, left, then left. Look for the wooden fence near the apartments, the museum gatehouses and the stone tower at the last tight bend. The buildings, five sections of wooden fence and four steel guardrails are solid. Driveways and the museum entrance remain open.

![Turtle Lake Uphill selected above the stage details and silver Stage 2 button](docs/images/turtle-lake-menu.png)

Georgia is a standalone selection. Each original rally keeps its four stages, and the championship schedule stays unchanged. Replays recorded on the mirrored v3.1 preview of Turtle Lake may no longer follow the road.

## Configure a controller or keyboard

If you installed **Xbox and keyboard**, close the game and open **Controls…** in setup. Connect an Xbox or XInput-compatible controller. **Auto** uses the last active controller. Choose a player number to lock input to one device.

![Driving controls editor showing the Xbox and keyboard assignments, controller settings and Save controls](docs/images/controls.png)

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

1. Close the game and reopen **RCX-Mod-Setup.exe** in the same folder.
2. Check the folder path, choose **Restore original…** and confirm **Yes**.
3. Wait for **Original files restored**. To change components, choose your new options and click **Install mod** again.

Restore puts back the original game files and display settings. If setup created `Data\xtreme.cfg` on a fresh install, restore removes it. Saves, player profiles, replays and your saved controller bindings stay in place.

## Troubleshooting

| What you see | What to do |
| --- | --- |
| **No game found** | Extract or install the game first. Click **Browse…** and select the game's `Rally.exe`. If you have several copies, check the selected folder carefully. |
| **Check this folder** or a missing file | Check for `Mss32.dll`, `Data\Cars` and `Data\Levels`. Use a complete game folder. The mod does not supply missing game files. |
| **Xbox and keyboard** or **Georgian Rally** is unavailable | On the original edition, use v3.3.5 or later. If an earlier mod is installed, restore the original files first, then select your upgrades. Check that setup recognizes the game folder. |
| **Impreza STI '04** is missing | Check whether **2004 Impreza WRX STI** appears on the **Ready to race** screen. If it does, choose **WRC** in the car selector. Otherwise restore and reinstall with **2004 Subaru Impreza WRX STI** selected. |
| **Mustang GT '65** is missing | Check that setup says **3.5.2** and lists the Mustang under **Installed upgrades**. Find it in **Single Stage → Classic**. To add it to an existing installation, restore the original files first, then select the Mustang in setup. |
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
