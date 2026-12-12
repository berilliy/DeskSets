# Changelog

## 1.0 RC1

**Windows 11 x64 · Pre-release · `v1.0.0-rc.1`**

This build is unsigned. Validation on a real Windows 11 desktop is pending.

### Changes since 0.5

- The tray menu, notifications, recovery prompts and executable metadata are now in English.
- **Start with Windows** enables per-user startup. DeskSets waits for Explorer at sign-in and restores its tray icon when Explorer restarts.
- DeskSets records each folder switch so it can recognize and recover an interrupted switch on the next launch.
- Shortcut transfers check free space and destination permissions first. An interrupted transfer prompts you to check the folder containing the originals.
- A read-only `--check` option tests access to the Windows desktop without changing folder or startup settings.

### Upgrading

Exit 0.5 from its tray menu or confirm the prompt to close it when opening RC1. Existing desktop folders and saved icon layouts carry over. Keep the files in `%USERPROFILE%\DeskSets`.

See [Quick start](README.md#quick-start) for setup and [Files and shortcuts](README.md#files-and-shortcuts) for the effects of moving public shortcuts.
