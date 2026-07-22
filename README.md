# True Cone Shouts

True Cone Shouts is an SKSE/CommonLibSSE-NG runtime plugin for Skyrim SE/AE.
It widens eligible shout cone collision and enlarges the original projectile VFX
without replacing NIF files.

## Version 1.3.1

- Applies to any runtime `ConeProjectile` cast by a `VoicePower`, including
  compatible mod-added shouts and shouts used by the player, NPCs, and dragons.
- Raises narrow cone collision to a 15-degree minimum and raises a smaller
  initial collision radius to 32.
- Starts the original VFX at `4.0x`, then applies the uncapped relative
  cone-envelope multiplier from the older v1.4.7 experiment.
- Uses non-accumulating `2.2` density compensation so enlarged translucent and
  additive effects retain their visual weight.
- Excludes Cyclone and Bend Will from density compensation only. Their collision
  and VFX enlargement remain active.
- Moves the complete VFX root upward by a constant 120 world units while
  following the projectile's current position. The offset is not multiplied by
  distance or scale and does not reposition individual child nodes.
- Keeps Soul Tear on its original Dawnguard NIF. No NIF assets are included.

## VFX scaling

The visual scale uses the original projectile radius on both sides of the
relative envelope calculation:

```text
finalScale(d) = 4.0
              * (originalInitialRadius + d * targetConeTangent)
              / (originalInitialRadius + d * originalConeTangent)
```

The initial collision-radius increase is intentionally excluded from this visual
ratio, so every eligible VFX starts at exactly `4.0x`. There is no damping and
no upper clamp. A typical cone widened from 10 to 15 degrees approaches about
`6.08x` over long distance.

## FOMOD choices

1. **True Cone Shouts Main File** - required DLL, INI, and documentation.
2. **SoulTearCone** - optional standalone Dawnguard Soul Tear overhaul retained
   from v1.2.1. It converts Soul Tear to cone delivery, preserves the original
   NIF and release sounds, keeps third-word damage at 300, and retains the
   60-second unrestricted reanimation and commanded-actor-limit changes.

`SoulTearCone.esp` has no gameplay-mod dependency. Load it after any other
plugin that edits Dawnguard Soul Tear records.

## Requirements

- SKSE64
- Address Library for SKSE Plugins
- A Skyrim SE/AE runtime supported by CommonLibSSE-NG
- Dawnguard for the optional SoulTearCone component

## Installation

Install the FOMOD with Mod Organizer 2 or Vortex. Do not keep more than one copy
of `ConeShoutRuntimeVisuals.dll` installed.

The required main file is a pure SKSE plugin and INI. The optional Soul Tear
component adds `SoulTearCone.esp`. The package contains no replacement NIFs.

## Compatibility

The generic runtime filter requires both:

- a projectile whose runtime type is `ConeProjectile`; and
- a source spell whose type is `VoicePower`.

Missile, beam, flame, explosion, scripted, and non-Voice delivery are not
modified. Compatible mod-added shouts work automatically when they use the same
`VoicePower + ConeProjectile` combination.

## Building from source

The DLL uses CMake, vcpkg, Visual Studio 2022, and CommonLibSSE-NG:

```text
cmake --preset vs2022
cmake --build --preset release
```

The standalone Soul Tear patch builder is under `tools/SoulTearConeBuilder`.
