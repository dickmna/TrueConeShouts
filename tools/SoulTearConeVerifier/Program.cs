using Mutagen.Bethesda;
using Mutagen.Bethesda.Plugins;
using Mutagen.Bethesda.Skyrim;

if (args.Length != 1) throw new ArgumentException("Provide the generated SoulTearCone.esp path.");
using var patch = SkyrimMod.CreateFromBinaryOverlay(args[0], SkyrimRelease.SkyrimSE);
var dawnguard = ModKey.FromNameAndExtension("Dawnguard.esm");
var masters = patch.ModHeader.MasterReferences.Select(x => x.Master.FileName.ToString()).ToArray();
Require(masters.SequenceEqual(new[] { "Skyrim.esm", "Update.esm", "Dawnguard.esm" }), "Master list changed.");
Require(patch.Projectiles.Count == 1 && patch.Perks.Count == 1 && patch.MagicEffects.Count == 5 && patch.Spells.Count == 4,
    "Unexpected generated record groups/counts.");
Require(patch.EnumerateMajorRecords().Count() == 11, "Unexpected extra record.");
Require(patch.EnumerateMajorRecords().Count(x => x.FormKey.ModKey == patch.ModKey) == 2, "Only projectile and perk may be new records.");
var projectile = patch.Projectiles.Single();
Require(projectile.FormKey.ID == 0x800 && projectile.Type == Projectile.TypeEnum.Cone, "Stable cone projectile identity/type changed.");
Require(projectile.Model?.File == @"DLC01\Magic\DLC01_SoulRendProjectile.nif", "Original projectile art was not retained.");
Require(projectile.Speed == 1300 && projectile.Range == 4000 && projectile.ConeSpread == 10 && projectile.CollisionRadius == 16,
    "Cone projectile parameters changed.");
foreach (uint id in new uint[] { 0x007CB5, 0x015714, 0x01AA33, 0x007CB3 }) {
    var effect = patch.MagicEffects.Single(x => x.FormKey == new FormKey(dawnguard, id));
    Require(effect.TargetType == TargetType.Aimed && effect.Projectile.FormKey == projectile.FormKey, "Soul Tear delivery link mismatch.");
}
var words = new uint[] { 0x015716, 0x015715, 0x0038BD }.Select(id => patch.Spells.Single(x => x.FormKey == new FormKey(dawnguard, id))).ToArray();
Require(words.All(x => x.Type == SpellType.Voice), "Soul Tear words must remain Voice (SPIT 11 / runtime VoicePower).");
Require(words[0].Effects.Count == 1 && words[1].Effects.Count == 1 && words[2].Effects.Count == 3, "Word effect counts changed.");
Require(words[0].Effects[0].Data?.Magnitude == 0.5f && words[1].Effects[0].Data?.Magnitude == 0.5f, "Stagger changed.");
Require(words[2].Effects[0].BaseEffect.FormKey == new FormKey(dawnguard, 0x007CB5) && words[2].Effects[0].Data?.Magnitude == 300,
    "Third-word damage must remain 300 in EFIT.");
Require(words[2].Effects[1].BaseEffect.FormKey == new FormKey(dawnguard, 0x007CB3) &&
    words[2].Effects[2].BaseEffect.FormKey == new FormKey(dawnguard, 0x016874), "Third-word trap/reanimate links changed.");
var reanimate = patch.MagicEffects.Single(x => x.FormKey == new FormKey(dawnguard, 0x007CB4));
var perk = patch.Perks.Single();
Require(perk.FormKey.ID == 0x801 && reanimate.PerkToApply.FormKey == perk.FormKey, "Stable command-limit perk identity/link changed.");
Require(reanimate.Conditions.Count == 0 && reanimate.TargetType == TargetType.TargetActor && reanimate.Projectile.IsNull,
    "Reanimation delivery/conditions changed.");
Require(perk.Effects.Single() is IPerkEntryPointModifyValueGetter value && value.Value == 100 &&
    value.EntryPoint == APerkEntryPointEffect.EntryType.ModCommandedActorLimit && value.Modification == PerkEntryPointModifyValue.ModificationType.Add,
    "Command-limit effect changed.");
var reanimateSpell = patch.Spells.Single(x => x.FormKey == new FormKey(dawnguard, 0x007CBA));
Require(reanimateSpell.Effects.Single().BaseEffect.FormKey == reanimate.FormKey && reanimateSpell.Effects[0].Data is { Magnitude: 99999, Duration: 60 },
    "Timed reanimation parameters changed.");
Console.WriteLine("SoulTearCone binary verification passed: 11 records, 2 stable new forms, cone delivery, 300 damage, 60-second reanimation.");
static void Require(bool ok, string reason) { if (!ok) throw new InvalidDataException(reason); }
