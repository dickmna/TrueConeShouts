# Changelog

## 1.3.0

- Promoted the verified fixed `4.0x` v1.2 visual path to the production default.
- Added non-accumulating `2.2` VFX density compensation.
- Excluded Cyclone and Bend Will from density compensation while retaining their
  collision and visual enlargement.
- Preserved generic Voice Power + Cone Projectile support for mod-added shouts.
- Added the complete v1.2.1 standalone `SoulTearCone.esp` as a Nexus-style
  FOMOD option, retaining its gameplay changes and original Dawnguard NIF path.
- Changed Soul Tear to uniform root-only `4.0x` enlargement with normal density
  compensation, skipping v1.2's extra internal core-node transforms.
- Removed diagnostic naming and enabled quiet release logging defaults.
