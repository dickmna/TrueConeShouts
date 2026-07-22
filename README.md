# True Cone Shouts 1.3.0

True Cone Shouts is an SKSE/CommonLibSSE-NG runtime plugin for Skyrim SE/AE.
It widens eligible shout cone collision and enlarges the original projectile VFX
without shipping replacement NIF assets.

## 1.3.0 release behavior

- Applies to any runtime `ConeProjectile` whose source spell is a Voice Power,
  including compatible mod-added shouts.
- Uses the user-tested v1.2 local-transform VFX path with a fixed `4.0x` scale.
- Uses `2.2` density compensation so enlarged translucent and additive effects
  retain their visual weight.
- Excludes Cyclone and Bend Will from density compensation only. Their collision
  and `4.0x` VFX enlargement remain active.
- Gives Soul Tear's original NIF a uniform root `4.0x` enlargement and normal
  `2.2` density compensation, while skipping v1.2's extra internal core-node
  scale and translation so the original VFX structure is preserved.
- Defaults to all eligible shooters: player, NPCs, dragons, and mod-added actors.

## FOMOD choices

1. **True Cone Shouts Main File** — required DLL and INI.
2. **SoulTearCone** — optional standalone Dawnguard overhaul from v1.2.1. It
   converts Soul Tear delivery to a cone projectile, preserves its damage and
   sound design, and retains the timed unrestricted-reanimation changes and
   hidden commanded-actor-limit perk. It uses the original Dawnguard NIF.

`SoulTearCone.esp` is an ESP and is not ESL-flagged. It contains no NIF assets,
references `DLC01\Magic\DLC01_SoulRendProjectile.nif`, and the DLL enlarges that
original VFX uniformly rather than modifying its internal node layout.

## Requirements

- SKSE64
- Address Library for SKSE Plugins
- Skyrim SE/AE runtime supported by CommonLibSSE-NG
- Dawnguard for the optional SoulTearCone plugin

## Installation

Install the FOMOD through Mod Organizer 2 or Vortex. Do not keep multiple copies
of `ConeShoutRuntimeVisuals.dll` installed at the same time.

## Building from source

The DLL uses CMake, vcpkg, Visual Studio 2022, and CommonLibSSE-NG. With
`VCPKG_ROOT` configured:

```text
cmake --preset vs2022
cmake --build --preset release
```

The standalone Soul Tear patch builder is under `tools/SoulTearConeBuilder`.
Pass the Skyrim `Data` directory as its first argument and an output directory
as its second argument. It needs `Skyrim.esm`, `Update.esm`, and `Dawnguard.esm`.
