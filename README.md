# Rally Championship Xtreme Mod

**[Download RCX-Mod-Setup.exe](https://github.com/demetreio/RCE_mod/releases/download/v3.0.0/RCX-Mod-Setup.exe)** · [Release notes](https://github.com/demetreio/RCE_mod/releases/tag/v3.0.0) · [Restore the game](#restore-or-change-upgrades) · [Build from source](CONTRIBUTING.md)

Put **one file** beside `Rally.exe`, open it and choose your upgrades. The installer uses your copy of Rally Championship Xtreme, works offline and saves the originals so you can undo the changes.

## Installation

### 1. Prepare the game folder

Use a complete, unmodified Windows copy of **Rally Championship Xtreme**. If you have a ZIP or RAR archive, extract it first. If you have a disc image or the game's own setup program, install the game first. Close the game before you start.

- Use 64-bit Windows with .NET Framework 4.8 and a local folder you can write to, such as `D:\Games\RallyExtreme`.
- Use a landscape primary display of at least 1024 × 720. Set the desktop resolution you want for native mode before installing.
- Leave at least **2.5 GB free** on the game drive for all upgrades. The installer shows the space needed for your selection.
- If this mod is already installed, [restore the originals](#restore-or-change-upgrades) first. Keep the existing backup in place.

### 2. Download the installer and put it beside Rally.exe

Sign in to GitHub with access to this private repository. Download **[RCX-Mod-Setup.exe](https://github.com/demetreio/RCE_mod/releases/download/v3.0.0/RCX-Mod-Setup.exe)** (98.8 MiB). You can also find it under **Releases → v3.0.0 → Assets**. The source code downloads are for developers.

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

Open PowerShell in this folder and run `Get-FileHash -LiteralPath .\RCX-Mod-Setup.exe -Algorithm SHA256`. The v3.0.0 installer should match the following value, ignoring letter case.

`1967787771299bf97c6eebf56d52992b2f13d513d4076114bf5240c9f34090ea`

</details>

### 3. Open setup and choose your upgrades

Double-click **RCX-Mod-Setup.exe**. Check the **Game folder** shown at the top. Setup also recognizes a single game folder one level below it. If the path is missing or wrong, click **Browse…** and select `Rally.exe`, or drop the game folder onto the window.

Every install includes native resolution, centered 4:3 menus, corrected race gauges and an automatic backup. Clear all the boxes for just those changes. **Reset choices** brings back the recommended selection. **Georgian Rally** is off by default. This example shows it switched on.

![Updated edition with all six optional upgrades selected and the Install mod button at the bottom right](docs/images/options.png)

| Upgrade | What you get |
| --- | --- |
| **4K launcher** | A second launcher that renders at 3840 × 2160 and scales the 16:9 picture to fit your display. |
| **HD car textures** | Updated paint, details and finishes across 56 car archives. |
| **Stage scenery** | Updated roads, grass, leaf cover, trees, roadside objects and distant scenery on the 24 original stages. |
| **Solid tree trunks** | The extra trees on the original stages stop the car. Requires **Stage scenery**. Leave this off for decorative trees. |
| **Xbox and keyboard** | Analog steering and triggers, plus configurable driving controls. Requires the updated edition. |
| **Georgian Rally** | Adds Sabaduri Forest as a separate 6.17 km stage with solid trees. Works independently of **Stage scenery**. Requires the updated edition. |

**Original edition** users can choose the four graphics options. Setup disables the two options that depend on the updated launcher. See [supported game versions](#supported-game-versions) if your copy looks different.

### 4. Install and let setup finish

Click **Install mod** once. Leave the installer open while it verifies the game files, builds the selected upgrades and saves the originals. Texture and scenery upgrades take longer. Wait for **Ready to race** before starting the game.

![Setup rebuilding the Scottish stage files with a progress bar showing 40 percent](docs/images/installing.png)

Keep the **RCX Graphics Backup** folder and the installer in the game folder. Setup uses that backup to restore the previous files and display settings.

### 5. Play

Reopen **RCX-Mod-Setup.exe** any time to see the installed upgrades, start the game or restore it. Only the buttons for installed features appear.

![Ready to race screen with both launchers, Controls, the installed upgrades and Restore original](docs/images/installed.png)

- **Play native** runs `Rally.exe` at the primary display resolution used during installation. Pick this to fill a 3440 × 1440 ultrawide screen during a race.
- **Play in 4K** runs `Rally4K.exe`. On an ultrawide screen, blank bars at the sides keep the 16:9 picture in proportion. Both modes center the menus.
- **Georgian Rally** appears under **Single Stage → Georgia → Stage 1**. You can also press **G** on the stage selection screen. Sabaduri Forest has its own artwork and scoring. All original stages and the championship calendar remain available.

## Configure a controller or keyboard

If you installed **Xbox and keyboard**, close the game and open **Controls…** in setup. Connect an Xbox or XInput-compatible controller. **Auto** uses the last active controller. Choose a player number to lock input to one device.

![Driving controls editor showing the Xbox and keyboard assignments, controller settings and Save controls](docs/images/controls.png)

1. Choose a controller input from a dropdown, or click a keyboard key and press its replacement. Press **Esc** to cancel. Assigning an input twice swaps the two actions.
2. Select **Unbound** or click **×** to clear an assignment. Editing a key enables **Use custom keyboard bindings**. Turn it off to use the game's existing keyboard layout.
3. Adjust the stick deadzone, trigger threshold or sensitivity if needed. Click **Save controls** and launch the game. Both launchers use `Data\RCX-Controls.ini`.

In menus, move the pointer with the left stick, use **A** to click, **B** to go back, the D-pad to move and **Menu** to confirm. These shortcuts stay fixed. For a legacy DirectInput wheel, turn off **Enable Xbox controller** and keep the original keyboard layout.

## Restore or change upgrades

1. Close the game and reopen **RCX-Mod-Setup.exe** in the same folder.
2. Check the folder path, choose **Restore original…** and confirm **Yes**.
3. Wait for **Original files restored**. To change components or update the mod, choose your new options and click **Install mod** again.

Restore puts back the original game files and display settings. If setup created `Data\xtreme.cfg` on a fresh install, restore removes it. Saves, player profiles, replays and your saved controller bindings stay in place.

## Troubleshooting

| What you see | What to do |
| --- | --- |
| **No game found** | Extract or install the game first. Click **Browse…** and select the game's `Rally.exe`. If you have several copies, check the selected folder carefully. |
| **Check this folder** or a missing file | Check for `Mss32.dll`, `Data\Cars` and `Data\Levels`. Use a complete game folder. The mod does not supply missing game files. |
| **Xbox and keyboard** or **Georgian Rally** is unavailable | Check the edition shown above the folder. Both options require the supported updated launcher. |
| **Solid tree trunks** is unavailable | Select **Stage scenery**, then enable **Solid tree trunks**. Sabaduri Forest always has solid trees. |
| Unsupported launcher, archive or settings | Restore earlier mods or select a clean, matching copy. A matching filename or file size alone is insufficient. Keep your saves and backups. |
| **Recovery needed** after an interruption | Leave `RCX Graphics Backup` intact. Close the game, reopen setup beside it and use **Restore original…** before playing or reinstalling. |
| Access denied or a locked file | Close the game and other copies of setup. Use a writable local folder with a short path. Keep the entire folder and backup together if moving an existing install. Retry restore with this version. |
| Download gives a 404 | Sign in to the GitHub account that has access to this private repository and open the [release page](https://github.com/demetreio/RCE_mod/releases/tag/v3.0.0). |

## Supported game versions

Setup checks the launcher and the original files needed by your choices. The two editions have different game code. The original edition supports graphics and tree collisions. The updated edition supports every option. Modified launchers and other releases may be incompatible.

<details>
<summary>Check your original Rally.exe using PowerShell</summary>

Open PowerShell in the game folder before installing the mod and run this command.

```powershell
Get-FileHash -LiteralPath .\Rally.exe -Algorithm SHA256
```

| Edition | Size in bytes | Accepted SHA-256 |
| --- | ---: | --- |
| Updated | 851,968 | `66bc16017420ccab8a88731023036ed90920f1dcd455255d973400288ff59a1c` |
| Original | 770,048 | `522e21b77cbb89a927a8126776210baacb01b47d721c69ffdda53a7e5d70d971` |
| Original | 770,048 | `cb6064fa8b706cf1faaa2c0e28578d0dbdf1d8c0761b4d55783640ce717bcee7` |
| Original | 770,048 | `09d93800a96a322f62550264feffc42491c46664b0cccee2dc0c761286dff4b0` |

The setup program verifies selected car and stage archives separately. Georgian Rally uses the original `Data\Levels\scottish2.rcx` as a template. It also needs the original English, French, German, Italian and Spanish menu files.

</details>

## Development and credits

See [CONTRIBUTING.md](CONTRIBUTING.md) for build instructions, tests and [Georgian Rally data and artwork credits](CONTRIBUTING.md#georgian-rally-sources).
