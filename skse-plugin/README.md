# True Cone Shouts SKSE Plugin

`ConeShoutRuntimeVisuals.dll` patches active Skyrim `ConeProjectile` instances
whose source spell is a `VoicePower`.

## Version 1.3.1 defaults

```ini
TargetConeDegrees = 15.0
MinimumInitialCollisionRadius = 32.0
VisualScale = 4.0
DistanceVisualScale = true
VisualRootZOffset = 120.0
DensityCompensation = true
DensityGain = 2.2
DensityExcludedTokens = Cyclone,BendWill
```

The original VFX starts at `4.0x` and is multiplied by the uncapped relative
cone-envelope term as the projectile travels. The collision-radius increase is
not included in the visual multiplier. The complete VFX root follows the
projectile and receives one constant `+120` world-Z offset; no child-node
positioning or scale-dependent positioning is used.

Soul Tear uses its original Dawnguard NIF. It receives root enlargement,
distance scaling, the fixed root offset, and density compensation, while the
v1.2-specific secondary transform of internal core nodes is skipped.

## Build

```powershell
cmake --preset vs2022
cmake --build --preset release
cmake --install build/vs2022 --config Release
```

Requires Visual Studio 2022, CMake, vcpkg, and CommonLibSSE-NG.
