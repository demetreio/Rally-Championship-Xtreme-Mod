# Contributing to the graphics mod

Start with the [build instructions](README.md#build-from-a-clean-checkout). Work on a branch from `main`, keep changes focused and open a pull request. Include the issue you addressed, the build steps you used and the tests you ran.

## Test installation and recovery

Close the game. Use a clean, supported installation as the input for this test. It needs approximately 3 GB free on the checkout drive. Run this from the repository root after building setup.

```powershell
python -B work/installer/test_restore.py --game 'D:\Games\RallyExtreme'
```

The test checks both the default installation (95 originals) and Georgian Rally (100 originals including the five language files). It creates temporary copies under `work/installer_scratch`. It checks the backup, exercises a normal restore and simulates an interruption between the two file moves during recovery. Each run compares SHA-256 hashes and checks that a sample profile survives unchanged. The Georgian run also checks the packed stage and both launchers. Use `--variant base` or `--variant georgia` to test one option, and `--normal-only` to skip interruptions. To test recovery with another build, add `--restore-setup` followed by the path to the second setup executable. Select `--variant base` for a version that predates Georgian Rally.

## Check display and scenery changes

With Zig 0.13.0 on PATH, run the menu layout regression from the repository root.

```powershell
zig cc -O2 work/menu-regression.c -o work/installer_scratch/menu-regression.exe
& ./work/installer_scratch/menu-regression.exe
```

For renderer changes, use a separate playable copy to check the car selection text and mouse alignment, the gauges during a race and 4K scaling on an ultrawide display. For scenery changes, include a course, camera position and relevant settings so reviewers can compare the same view. Check roadside placement and distant scenery as well as frame rate.

## Keep the repository small

Commit source, tests, documentation and original mod artwork. Keep game archives, player files, local paths, extracted textures, compilers, backups and generated installers out of Git. The release recipe records build instructions and hashes. If a change affects those hashes, regenerate and review the recipe and stage signatures against a verified reference build. Keep the verification checks enabled.
