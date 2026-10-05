# True Cone Shouts

True Cone Shouts is an SKSE/CommonLibSSE-NG runtime plugin for Steam Skyrim 1.7.104.
It widens eligible shout cone collision and enlarges the original projectile VFX
without replacing NIF files.

## Version 1.4.1

For Skyrim 1.7.104 / SKSE64 2.3.1. Skyrim 1.6.1170 users should keep 1.3.1; this is a runtime compatibility update, with the same cone and VFX defaults.

Version 1.4.1 updates the unreleased 1.4.0 compatibility rebuild to
CommonLibSSE-NG 10.0.1, Skyrim 1.7.104, SKSE64 2.3.1 and Address Library v13.
It uses the current alpha/shader geometry fields and correct structure-dependent
SKSE metadata. Unsupported runtimes are rejected before hooks are installed.
Cone collision and VFX defaults remain those of 1.3.1. Compilation and package
validation do not substitute for an in-game test; this release has not been
verified in a running game.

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

- Steam Skyrim Special Edition / Anniversary Edition 1.7.104.0
- SKSE64 2.3.1
- Address Library for SKSE Plugins v13, with the 1.7.104 database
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

The DLL uses CMake, vcpkg, Visual Studio 2022, and CommonLibSSE-NG 10.0.1.
The matching dependency source is included at `dependencies/CommonLibSSE-NG-10.0.1`, or pass another matching checkout
using `-DCOMMONLIBSSE_PATH=...` when configuring `skse-plugin`:

```text
cmake --preset vs2022 -S skse-plugin
cmake --build skse-plugin/build/vs2022 --config Release
```

The standalone Soul Tear patch builder is under `tools/SoulTearConeBuilder`.
It restores the pinned `Mutagen.Bethesda.Skyrim` 0.53.1 package. The matching
`tools/SoulTearConeVerifier` checks the generated binary record identities and
Soul Tear delivery, damage, and timed-reanimation fields.

To reuse an installed CommonLibSSE-NG 10.0.1, configure with
`-DTRUECONE_USE_INSTALLED_COMMONLIB=ON` and include its install prefix and
the dependency prefixes in `CMAKE_PREFIX_PATH`. Its compiler, CRT, and layout
flags must match this plugin: MSVC, dynamic CRT, SE and AE enabled, VR disabled.

Set `VCPKG_ROOT` to your vcpkg checkout before configuring. Dependency versions,
compiler details and flags are recorded in `BUILD_INFO.md`; matching dependency
sources and their licenses are in `dependencies/`. Player packages contain
runtime files and licenses; the complete corresponding source is in this repository.

Alternatively, build the bundled dependency sources with `./scripts/BuildDependencies.ps1`.
Then configure with `-DTRUECONE_USE_INSTALLED_COMMONLIB=ON` and
`-DCMAKE_PREFIX_PATH=../build/commonlib-installed` (use an absolute prefix if invoking
CMake from another directory). `-CheckOnly` checks the dependency source paths without building.

Create the player FOMOD with `python scripts/package-release.py --data <installed-Data-dir>
--soul-tear <SoulTearCone.esp> --output <release.zip>`. This allowlist excludes source,
debug files and nested archives, and keeps only one active root installer.
