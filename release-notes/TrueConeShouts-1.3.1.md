# True Cone Shouts 1.3.1

- Adds the uncapped v1.4.7-style distance envelope on top of the tested `4.0x`
  VFX baseline.
- Keeps the VFX at exactly `4.0x` at the origin by excluding the initial
  collision-radius increase from the visual ratio.
- Raises the complete VFX root by a constant 120 world units while it follows
  the projectile, without per-node or scale-dependent position changes.
- Keeps `2.2` density compensation and the Cyclone/Bend Will density-only
  exclusions.
- Keeps generic mod-added shout support and the original-NIF Soul Tear option.
