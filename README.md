# DeskSets

Keep different files, shortcuts and icon layouts on each Windows 11 virtual desktop. DeskSets runs in the system tray. File Explorer still draws the desktop and handles selection, drag and drop, and deletion.

> **1.0 RC1 · Windows 11 x64**
> This unsigned release candidate has passed simulated tests. Testing on a real Windows 11 desktop is still pending. Use a test account with a local Desktop folder for the first run.

## Quick start

1. Extract `DeskSets-1.0-RC1-EN-Win11-x64.zip` to a permanent folder such as `%LOCALAPPDATA%\Programs\DeskSets`. Run `DeskSets.exe` as your usual Windows user.
2. Confirm that DeskSets can switch your Desktop folder. This changes the Desktop save location for all apps in your Windows account. OneDrive Desktop backup and redirected Desktop folders are unsupported.
3. Press **Win + Tab** to create a desktop. Switch with **Win + Ctrl + Left Arrow** or **Win + Ctrl + Right Arrow**.
4. Click the tray icon and choose **Open desktop folder** to see where the current desktop stores its files. Enable **Start with Windows** if you want DeskSets to run at sign-in. It is off by default.

To keep icons where you drag them, right-click the desktop, open **View** and turn off **Auto arrange icons**. Wait for the icons to refresh before deleting or saving files. Some apps remember a previous save location.

## Files and shortcuts

The main desktop uses `%USERPROFILE%\Desktop`. Each additional desktop gets a folder under `%USERPROFILE%\DeskSets`. Closing a virtual desktop leaves its files there.

A shortcut in `%PUBLIC%\Desktop` appears on every desktop. Deleting it removes it everywhere. When DeskSets finds shared shortcuts, **Separate shared shortcuts…** lets you make an independent copy on each existing desktop. Desktops created later start without these copies. The copies still open the same target.

**This affects other Windows users.** If you confirm the transfer, DeskSets moves the original shortcuts into `%USERPROFILE%\DeskSets\Originals-{ID}`. Other users on the PC lose those desktop shortcuts, even after DeskSets exits. Decline if you need to keep them shared. Windows may ask for permission. Stay on the current desktop until the transfer finishes.

To check separation safely, use **Open desktop folder** on two desktops and compare the paths of the shortcut files. System icons, public folders and shared documents remain common to all desktops.

## Recovery and removal

After an unexpected exit, reopen DeskSets. It checks the previous folder switch and restores the original location if it recognizes that switch. If the location is uncertain, DeskSets asks before changing it. If a shortcut transfer was interrupted, look for the original files in the indicated `Originals-{ID}` folder.

To remove DeskSets, turn off **Start with Windows**, choose **Exit and restore main desktop** and verify that your original Desktop folder has returned. You can then delete the extracted application. **Keep `%USERPROFILE%\DeskSets`** because it contains your files. Settings and icon positions remain under `HKEY_CURRENT_USER\Software\DeskSetsLite`.

## Build and test

The reference build uses Debian x86-64, Python 3, GCC 14, libLLVM 19 and GNU binutils 2.44. Run this from the repository root.

```sh
python3 release.py
```

The script runs the tests, builds the executable twice, checks for byte-for-byte reproducibility and verifies its Windows resources. The application, source archive and SHA-256 checksums go into `dist/`.

The tests use temporary files on disk and simulate Windows API calls. They cover independent shortcut deletion, name collisions, interrupted transfers, startup registration, recovery, and 300 rapid desktop switches.

<details>
<summary>Windows compatibility check and release testing</summary>

In an interactive Windows 11 session, place the built EXE in the repository root and run the following command in PowerShell.

```powershell
.\src\smoke.ps1 -Exe .\DeskSets.exe
```

The script verifies the file version, runs `DeskSets.exe --check` and compares the relevant registry settings before and after. Leave the current desktop active during the check.

| Exit code | Meaning |
| --- | --- |
| 0 | Desktop paths, virtual desktop IDs and icon enumeration are available |
| 2 | Invalid arguments |
| 10 | COM initialization failed |
| 11 | Desktop folder is unavailable or unsupported |
| 12 | Virtual desktop IDs are inconsistent or unavailable |
| 13 | Public desktop could not be checked |
| 14 | File Explorer desktop view is unavailable |
| 15 | Icon enumeration failed |

Before a stable release, test sign-in, an upgrade from 0.5, Explorer restarts, multiple monitors, display scaling and recovery after an interrupted switch. Use disposable shortcuts on a test PC to check transfer cancellation and independent deletion. Confirm that DeskSets leaves redirected Desktop folders untouched.

DeskSets reads virtual desktop IDs from Explorer settings. Check compatibility after major Windows updates. Layout capture supports up to 4,096 icons. A shortcut transfer supports up to 64 desktops and 256 regular `.lnk` or `.url` files per pass. Each shortcut must be at most 4 MiB, with paths up to 259 characters. Hidden files, system files and reparse points are excluded.

</details>

See the [changelog](CHANGELOG.md) for changes since 0.5.
