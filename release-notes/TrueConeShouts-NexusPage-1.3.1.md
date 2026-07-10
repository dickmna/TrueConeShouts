# True Cone Shouts - Shout Cone Fix 1.3.1

Packaging fix for Mod Organizer 2. Plugin behavior is unchanged from 1.3.0.

## 1.3.1 changes

- Fixes the required main-file FOMOD mapping from `core` to `core/Data`.
- Installs the DLL and INI directly as `SKSE/Plugins/...` instead of leaving an extra `Data` directory in the MO2 mod root.
- Installs the main README separately under `Docs/True Cone Shouts`.
- Keeps the optional standalone SoulTearCone overhaul unchanged.

Users of 1.3.0 should reinstall 1.3.1 and allow it to replace the previous installation.
