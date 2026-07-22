# True Cone Shouts SKSE Plugin

`ConeShoutRuntimeVisuals.dll` patches active Skyrim `ConeProjectile` instances
whose source spell is a Voice Power. It supports vanilla and mod-added shouts
without editing projectile forms globally.

## v1.3.0 defaults

```ini
TargetConeDegrees = 15.0
MinimumInitialCollisionRadius = 32.0
VisualScale = 4.0
DensityCompensation = true
DensityGain = 2.2
DensityExcludedTokens = Cyclone,BendWill
```

- The player, NPCs, dragons, and mod-added actors are supported.
- The verified v1.2 local-transform path applies a fixed `4.0x` root scale.
- Alpha and additive materials receive non-accumulating density compensation.
- Cyclone and Bend Will skip density compensation only; their collision and
  `4.0x` enlargement remain enabled.
- Soul Tear uses its original Dawnguard NIF with uniform root-only `4.0x`
  enlargement and normal density compensation. Its internal v1.2 core-node
  secondary scale and translation are skipped.

## Compatibility filter

The runtime object must be a `ConeProjectile` and its source spell must have
`SpellType::kVoicePower`. Missile, beam, flame, explosion, scripted, and
non-Voice delivery are intentionally ignored.

## Optional SoulTearCone

The optional complete v1.2.1 `SoulTearCone.esp` converts Dawnguard Soul Tear to
cone delivery and retains its damage, stagger, timed reanimation, and commanded
actor limit changes. It references the original
`DLC01\Magic\DLC01_SoulRendProjectile.nif`; no NIF asset is included.

## Build

```powershell
cmake --preset vs2022
cmake --build --preset release
cmake --install build/vs2022 --config Release
```

Requires Visual Studio 2022, CMake, vcpkg, and CommonLibSSE-NG.
