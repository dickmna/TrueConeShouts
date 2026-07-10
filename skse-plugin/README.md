# True Cone Shouts - Shout Cone Fix

SKSE/CommonLibSSE-NG runtime plugin for normalizing narrow Skyrim shout cone projectiles.

This plugin does not use an ESP. It monitors active `RE::ConeProjectile` instances and, by default, only modifies projectiles whose source spell is a Voice/VoicePower spell. It is intended to work with vanilla shouts and mod-added shouts without needing dedicated compatibility patches.

## Default Behavior

For every matching shout cone projectile:

```text
cone spread below 15 degrees -> raised to 15 degrees
initial collision radius below 32 -> raised to 32
shout VFX -> widened with projectile travel distance
```

The plugin patches the active runtime projectile instance before the original `ConeProjectile::UpdateImpl` runs. It does not patch `BGSProjectile` form data globally, so shared projectile templates are not permanently changed in memory for non-shout users.

## Compatibility

The default filter is:

- projectile must be a `ConeProjectile`
- source spell must have `SpellType::kVoicePower`
- shooter may be the player, NPCs, dragons, or mod-added actors

This means mod-added shouts are covered when they use normal Voice spell delivery and cone projectiles. Shouts implemented as `MissileProjectile`, `FlameProjectile`, `BeamProjectile`, explosions, self effects, target-location effects, scripts, or non-Voice spells are intentionally ignored.

Examples verified from local plugin records:

- vanilla Fire Breath, Frost Breath, Ice Form, Drain Vitality, Cyclone, Disarm, Dismay, and similar cone shouts are eligible
- Bards College Expansion cone shouts such as its Fire Breath, Drain Vitality, Cyclone, and Soul Tear cone stages are eligible
- Bards College Expansion Earthsong is not handled because it uses missile projectiles

## Optional File: SoulTearCone

`SoulTearCone.esp` is an optional standalone overhaul for vanilla Dawnguard Soul Tear. It has no gameplay-mod dependency. Load it after any other plugin that edits Dawnguard Soul Tear records.

SoulTearCone changes Soul Tear as follows:

- converts vanilla Dawnguard Soul Tear hit effects to a cone projectile
- uses the original Dawnguard Soul Tear projectile NIF
- keeps third-word Soul Tear damage at vanilla `300` EFIT magnitude
- preserves Dawnguard's release sounds for all three Soul Tear words
- uses stable vanilla English names and descriptions for overridden records
- keeps timed reanimation at 60 seconds
- removes the Soul Tear reanimate magic effect condition and raises only the reanimation magnitude
- adds a hidden commanded-actor-limit perk while the reanimation effect is active

## Visual Scaling

`PatchVisuals=true` by default.

The plugin scales shout VFX based on a distance-based radius calculation:

```text
visual radius = VisualReferenceRadius + distance moved * target cone tangent
visual scale = visual radius / VisualReferenceRadius
```

This is designed to keep widening when another mod, such as Shout Progression, extends projectile distance. Some shouts, especially Unrelenting Force, already use wide visual assets. If a specific effect looks oversized, set `PatchVisuals=false`, raise `VisualReferenceRadius`, or lower `MaxVisualScale`.

The important visual tuning settings are:

```ini
PatchVisuals = true
UseAbsoluteVisualConeScaling = true
VisualReferenceRadius = 256.0
MaxVisualScale = 8.0
ScaleRootVisualNode = true
ScaleCoreVisualNodesWhenRootScaled = true
CoreVisualScaleFactor = 0.35
MaxCoreVisualScale = 2.5
```

Lower `VisualReferenceRadius` values make visuals widen more aggressively. Higher `MaxVisualScale` values allow longer Shout Progression ranges to keep widening instead of hitting the clamp early. If visuals become too large with a range mod, raise `VisualReferenceRadius` or lower `MaxVisualScale`.

Version 1.2.0 adds a second, limited scaling pass for Soul Tear-style projectile cores. Vanilla shout cone assets are mostly built from `RefractMesh`, `Wisps`, `Trail`, and `AddOnNode` pieces, so root scaling makes the widened haze obvious. Soul Tear-style assets instead use nodes such as `GeoSphere`, `HandObject`, `Cylinder`, `PArray`, `StripParticleMover`, and `PBomb`, which can leave the central projectile looking small next to the widened outer haze. When `ScaleCoreVisualNodesWhenRootScaled=true`, those core nodes receive extra local scaling derived from the normal visual scale and clamped by `MaxCoreVisualScale`.

## INI

```ini
[General]
Enabled = true
RequirePlayerShooter = false
RequireVoicePower = true
PatchRuntimeCollision = true
PatchVisuals = true
TargetConeDegrees = 15.0
MinimumInitialCollisionRadius = 32.0
UseAbsoluteVisualConeScaling = true
VisualReferenceRadius = 256.0
MaxVisualScale = 8.0
ScaleRootVisualNode = true
ScaleCoreVisualNodesWhenRootScaled = true
CoreVisualScaleFactor = 0.35
MaxCoreVisualScale = 2.5
ScaleAllVisualNodes = true
ApplyNodeScale = true
ApplyNodeTranslation = true
LogMatches = false
```

For troubleshooting, set:

```ini
LogMatches = true
```

The log is written to the normal SKSE log directory as `ConeShoutRuntimeVisuals.log`.

## Requirements

- Skyrim Special Edition / Anniversary Edition runtime supported by CommonLibSSE-NG
- SKSE64
- Address Library for SKSE Plugins

## Installation

Install the archive with Vortex or Mod Organizer 2. The FOMOD first page requires the main DLL and INI; the second page optionally installs SoulTearCone. Version 1.3.1 and newer map `core/Data` directly to the mod data root. The installed main-file layout is:

```text
Data/SKSE/Plugins/ConeShoutRuntimeVisuals.dll
Data/SKSE/Plugins/ConeShoutRuntimeVisuals.ini
```

Do not install multiple versions of this plugin at the same time because they use the same DLL and INI file names.

## Build

From this source folder:

```powershell
cmake --preset vs2022
cmake --build --preset release
cmake --install build/vs2022 --config Release
```

The compiled package output is written to:

```text
dist/Data/SKSE/Plugins
```
