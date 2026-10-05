# Changelog

## 1.4.1

- Updated the compatibility rebuild to CommonLibSSE-NG 10.0.1 for Steam
  Skyrim 1.7.104 / SKSE64 2.3.1 / Address Library v13.
- Replaced the removed BSGeometry property array with alphaProperty and
  shaderProperty in density compensation and scene diagnostics.
- Corrected the SKSE declaration to describe structure-dependent layout use;
  unsupported runtimes return before installing either ConeProjectile hook.
- Kept the 1.3.1 collision, VFX scaling, density defaults and optional Soul Tear
  behavior. In-game behavior on 1.7.104 remains unverified.
- Included third-party notices and license texts in the FOMOD documentation.

## 1.4.0 (unpublished local compatibility rebuild)

- Rebuilt for Skyrim 1.7.99 / SKSE64 2.3.0 with CommonLibSSE-NG 6.7.0.
- Migrated geometry properties to the newer alpha/shader layout.
- This local attempt was found in the 2026-08-26 session record; it was not
  published to the current Nexus main file.

## 1.3.1

- Retains the tested `4.0x` VFX starting scale and `2.2` density compensation
  introduced for the v1.3 series.
- Adds the uncapped distance-dependent cone-envelope multiplier from the older
  v1.4.7 experiment on top of the fixed `4.0x` baseline.
- Uses the original initial radius on both sides of the visual ratio, preventing
  the collision-radius increase from being counted twice at the origin.
- Moves the complete VFX root upward by a constant 120 world units so the
  enlarged effect is better centered in view.
- Computes that offset from the projectile's current height while preserving
  the NIF root's original offset. It does not scale with distance and does not
  reposition individual child nodes, avoiding separated wave segments.
- Keeps Cyclone and Bend Will excluded from density compensation only.
- Keeps generic support for mod-added `VoicePower + ConeProjectile` shouts.
- Keeps Soul Tear on its original Dawnguard NIF with root-only enlargement,
  distance scaling, and density compensation; no NIF asset is shipped.

## 1.3.0

- Promoted the verified fixed `4.0x` v1.2 visual path to the production default.
- Added non-accumulating `2.2` VFX density compensation.
- Excluded Cyclone and Bend Will from density compensation while retaining their
  collision and visual enlargement.
- Added the complete standalone v1.2.1 `SoulTearCone.esp` as a FOMOD option.
- Changed Soul Tear to uniform root-only enlargement using its original NIF.

## 1.2.1

- Restored Dawnguard's third-word Soul Tear release sound in SoulTearCone.
- Preserved the cone projectile, vanilla 300 damage, and 60-second unrestricted
  reanimation behavior.

## 1.2.0

- Open-sourced the SKSE plugin.
- Added generic runtime filtering for `VoicePower + ConeProjectile` shouts.
- Added limited v1.2 core-node visual scaling for supported original VFX.
