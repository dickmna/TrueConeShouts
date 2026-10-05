# SoulTearCone

Optional standalone Dawnguard Soul Tear overhaul for True Cone Shouts 1.4.1.

## Requirements

- Steam Skyrim 1.7.104 with Dawnguard
- True Cone Shouts 1.4.1 for the enlarged cone VFX

## Changes retained from v1.2.1

- Converts vanilla Dawnguard Soul Tear damage, stagger, and soul-trap delivery
  to a new cone projectile.
- Uses the original Dawnguard projectile NIF:
  `DLC01\Magic\DLC01_SoulRendProjectile.nif`.
- Keeps third-word damage at 300 in EFIT magnitude.
- Preserves the first-, second-, and third-word release sounds.
- Keeps timed reanimation at 60 seconds, removes its target restriction, and
  raises only its magnitude.
- Applies a hidden perk that raises the commanded actor limit while the
  reanimation effect is active.

True Cone Shouts enlarges the original Soul Tear VFX root from a `4.0x` starting
scale using the same uncapped distance multiplier and `2.2` density
compensation. The complete root receives the same constant `+120` world-Z
offset. No NIF asset is included.

Load `SoulTearCone.esp` after any plugin that edits Dawnguard Soul Tear records.
