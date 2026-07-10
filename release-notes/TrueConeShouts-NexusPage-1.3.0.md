# True Cone Shouts - Shout Cone Fix 1.3.0

Installer and optional-component update. The main SKSE DLL is unchanged from 1.2.0.

## 1.3.0 changes

- Makes `SoulTearCone.esp` standalone with only `Skyrim.esm`, `Update.esm`, and `Dawnguard.esm` as masters.
- Uses vanilla Dawnguard Soul Tear records directly and preserves all three release sounds.
- Keeps the cone projectile, original Soul Tear NIF, vanilla `300` third-word magnitude damage, and 60-second unrestricted reanimation behavior.
- Changes the FOMOD to two pages: a required main DLL page and an optional Soul Tear overhaul page.

## Install

Install with MO2 or Vortex. The first page is required. Select SoulTearCone on the second page only when the Soul Tear overhaul is wanted.

Load `SoulTearCone.esp` after any other plugin that edits Dawnguard Soul Tear records.
