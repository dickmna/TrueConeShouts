# True Cone Shouts

True Cone Shouts is a Skyrim SE/AE SKSE plugin that widens narrow cone shout collision and runtime VFX without requiring an ESP.

Version 1.2.0 also adds limited inner-core visual scaling for Soul Tear-style projectile assets, so widened cone haze does not leave the central projectile visually undersized.

## Contents

- `skse-plugin/` - CommonLibSSE-NG plugin source for `ConeShoutRuntimeVisuals.dll`.
- `tools/SoulTearConeBuilder/` - Mutagen-based builder for the optional `SoulTearCone.esp` patch.
- `installer/fomod/` - FOMOD metadata for the combined installer.
- `release-notes/` - Nexus-style release notes.

## Main File

The main plugin installs:

```text
Data/SKSE/Plugins/ConeShoutRuntimeVisuals.dll
Data/SKSE/Plugins/ConeShoutRuntimeVisuals.ini
```

It requires:

- SKSE64
- Address Library for SKSE Plugins
- Skyrim SE/AE runtime supported by CommonLibSSE-NG

## Optional FOMOD Component

`SoulTearCone.esp` is an optional FOMOD component for Forceful Tongue users.

It:

- converts Forceful Tongue's Soul Tear hit effects to a cone projectile
- uses the original Dawnguard Soul Tear projectile NIF
- keeps third-word Soul Tear damage at vanilla `300` EFIT magnitude
- keeps timed reanimation at 60 seconds
- removes the Soul Tear reanimate condition and raises only reanimation magnitude
- adds a hidden commanded-actor-limit perk while reanimation is active

Load `SoulTearCone.esp` after `ForcefulTongue.esp`.

## Build

From `skse-plugin/`:

```powershell
cmake --preset vs2022
cmake --build --preset release
cmake --install build/vs2022 --config Release
```

The install output is written to:

```text
skse-plugin/dist/Data/SKSE/Plugins
```

## License

MIT
