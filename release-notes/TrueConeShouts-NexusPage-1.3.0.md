# True Cone Shouts - Shout Cone Fix 1.3.0

Production release based on the user-tested v1.2 visual path.

## 1.3.0 changes

- Uses fixed `4.0x` enlargement for eligible Voice Power cone projectile VFX.
- Adds non-accumulating `2.2` density compensation for enlarged translucent and
  additive effects.
- Excludes Cyclone and Bend Will from density compensation only; their `4.0x`
  VFX and collision correction remain active.
- Keeps generic support for mod-added `VoicePower + ConeProjectile` shouts.
- Includes the complete standalone v1.2.1 `SoulTearCone.esp` as an optional
  FOMOD component, retaining its damage/reanimation/perk changes.
- Soul Tear references the original Dawnguard NIF and receives uniform root-only
  `4.0x` enlargement plus density compensation. Its internal v1.2 core-node
  secondary scale and translation are skipped.
- Ships no NIF assets.

## FOMOD

1. Install the required True Cone Shouts DLL and INI.
2. Optionally select SoulTearCone on the second page.

Load `SoulTearCone.esp` after any other plugin that edits Dawnguard Soul Tear
records. Do not keep multiple copies of `ConeShoutRuntimeVisuals.dll` installed.
