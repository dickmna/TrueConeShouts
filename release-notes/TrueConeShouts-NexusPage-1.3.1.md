# True Cone Shouts - Shout Cone Fix

True Cone Shouts corrects the mismatch between widened shout collision and the
original narrow-looking projectile effects. It is a runtime SKSE plugin: the
main file contains only the DLL and INI and ships no replacement NIF assets.

## What it does

- Detects any runtime `ConeProjectile` whose source spell is a `VoicePower`.
- Supports the player, NPCs, dragons, and compatible mod-added shouts.
- Widens narrow cone collision to a 15-degree minimum and raises a smaller
  initial collision radius to 32.
- Enlarges the original VFX from a tested `4.0x` starting scale.
- Gradually increases that scale with distance using the relative cone-envelope
  formula, with no damping and no artificial upper cap.
- Adds `2.2` density compensation so enlarged translucent and additive effects
  do not become excessively faint.
- Moves the complete effect upward by a constant 120 world units to keep the
  enlarged VFX better centered, without separating its individual wave nodes.

## Visual formula

```text
finalScale(d) = 4.0
              * (originalInitialRadius + d * targetConeTangent)
              / (originalInitialRadius + d * originalConeTangent)
```

The initial collision-radius increase is deliberately excluded from the visual
ratio, so the effect starts at exactly `4.0x`. A typical 10-to-15-degree cone
correction approaches approximately `6.08x` over long distance.

## Special handling

- **Cyclone and Bend Will:** density compensation is skipped because it makes
  these effects too strong. Collision and VFX enlargement remain enabled.
- **Soul Tear:** the optional FOMOD component converts Soul Tear to cone
  delivery while using the original Dawnguard NIF. The DLL applies root-only
  enlargement, the same distance multiplier, the fixed vertical offset, and
  normal density compensation. No edited Soul Tear NIF is included.

## Mod-added shout support

A mod-added shout is handled automatically when it uses:

- `SpellType = VoicePower`; and
- a projectile with runtime type `ConeProjectile`.

Other delivery types are intentionally ignored.

## FOMOD installer

1. Install **True Cone Shouts Main File** on the first page.
2. Optionally install **SoulTearCone** on the second page.

The optional SoulTearCone component is standalone and depends only on
Dawnguard. It retains the v1.2.1 gameplay changes: cone delivery, original NIF,
all three release sounds, third-word damage at 300, 60-second unrestricted
reanimation, and the commanded-actor-limit perk.

Load `SoulTearCone.esp` after any other plugin that edits Dawnguard Soul Tear
records.

## Requirements

- SKSE64
- Address Library for SKSE Plugins
- Skyrim SE/AE supported by CommonLibSSE-NG
- Dawnguard only when installing the optional SoulTearCone component

## Installation

Install with Mod Organizer 2 or Vortex. Do not keep multiple versions of
`ConeShoutRuntimeVisuals.dll` active at the same time.

## Compatibility

True Cone Shouts changes eligible projectile collision and VFX at runtime. It
does not globally replace projectile records and does not include edited NIFs.
Mods that replace the same SKSE DLL or that change a shout away from
`VoicePower + ConeProjectile` are not compatible with that shout's automatic
handling.

## Version 1.3.1

- Added the uncapped distance-dependent cone-envelope multiplier on top of the
  tested `4.0x` baseline.
- Kept the origin at exactly `4.0x` by excluding the initial collision-radius
  increase from the visual ratio.
- Added a constant 120-unit upward offset to the complete VFX root, calculated
  from the projectile's current height without per-node positioning.
- Preserved `2.2` density compensation, Cyclone/Bend Will exclusions, generic
  mod-added shout support, and original-NIF Soul Tear handling.
