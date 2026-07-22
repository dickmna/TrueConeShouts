# SoulTearCone

Optional complete Soul Tear overhaul for True Cone Shouts 1.3.0.

## Requirements

- Skyrim SE/AE with Dawnguard
- True Cone Shouts 1.3.0

## Changes retained from v1.2.1

- Converts vanilla Dawnguard Soul Tear damage, stagger, and soul-trap delivery
  to a new Cone projectile.
- Keeps vanilla third-word damage at 300 in EFIT magnitude.
- Keeps the adjusted first/second-word stagger magnitudes and release sounds.
- Keeps timed reanimation at 60 seconds, removes its target restriction, and
  raises only its magnitude.
- Applies the hidden commanded-actor-limit perk during reanimation.

## NIF and runtime visuals

- The projectile references the original Dawnguard NIF:
  `DLC01\Magic\DLC01_SoulRendProjectile.nif`.
- This package contains no NIF assets.
- True Cone Shouts widens the Soul Tear ConeProjectile collision and uniformly
  enlarges the original VFX root by `4.0x` with normal `2.2` density
  compensation.
- The v1.2-specific secondary scale and translation of internal core nodes is
  skipped for Soul Tear, preserving the original VFX structure.

Load `SoulTearCone.esp` after any plugin that edits the same Soul Tear records.
