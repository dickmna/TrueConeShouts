# True Cone Shouts - Shout Cone Fix 1.2.0

Runtime SKSE/CommonLibSSE-NG plugin that widens narrow cone shout collision and VFX without an ESP.

## 1.2.0 changes

- Adds limited core-node visual scaling for Soul Tear-style projectile assets.
- Keeps the existing root/distance-based cone VFX widening.
- Adds INI controls:
  - `ScaleCoreVisualNodesWhenRootScaled`
  - `CoreVisualScaleFactor`
  - `MaxCoreVisualScale`
- Targets Soul Tear-style NIF node names such as `GeoSphere`, `HandObject`, `Cylinder`, `Gravity`, `StripParticleMover`, `PArray`, and `PBomb`.

This addresses cases where the widened outer haze was obvious but the inner projectile/core stayed visually small.

## Install

Install with MO2 or Vortex.

```text
Data/SKSE/Plugins/ConeShoutRuntimeVisuals.dll
Data/SKSE/Plugins/ConeShoutRuntimeVisuals.ini
README.md
```

Load/install this version instead of older True Cone Shouts builds. Do not keep multiple copies of `ConeShoutRuntimeVisuals.dll`.

## Optional Files

### SoulTearCone

Optional ESP companion patch for Forceful Tongue users.

Requires:

- ForcefulTongue.esp
- True Cone Shouts 1.2.0 or newer for enlarged cone VFX

Load `SoulTearCone.esp` after `ForcefulTongue.esp`.

What it does:

- Converts Forceful Tongue's Soul Tear hit effects to a cone projectile.
- Uses the original Dawnguard Soul Tear projectile NIF.
- Keeps Soul Tear third-word damage at vanilla `300` EFIT magnitude.
- Keeps timed reanimation at 60 seconds.
- Removes the Soul Tear reanimate condition and raises only reanimation magnitude.
- Adds a hidden commanded-actor-limit perk while the reanimation is active.

## Requirements

- SKSE64
- Address Library for SKSE Plugins
- Skyrim SE/AE runtime supported by CommonLibSSE-NG
