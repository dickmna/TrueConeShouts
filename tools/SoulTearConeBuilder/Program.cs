using Mutagen.Bethesda;
using Mutagen.Bethesda.Plugins;
using Mutagen.Bethesda.Plugins.Binary.Parameters;
using Mutagen.Bethesda.Plugins.Records;
using Mutagen.Bethesda.Skyrim;

const string defaultGameData = @"D:\SteamLibrary\steamapps\common\Skyrim Special Edition\Data";

var gameData = args.Length > 0 && Directory.Exists(args[0]) ? args[0] : defaultGameData;
var outputRoot = args.Length > 1
    ? Path.GetFullPath(args[1])
    : Path.GetFullPath(Path.Combine(AppContext.BaseDirectory, "..", "..", "..", "..", "SoulTearCone"));

var skyrimKey = ModKey.FromNameAndExtension("Skyrim.esm");
var updateKey = ModKey.FromNameAndExtension("Update.esm");
var dawnguardKey = ModKey.FromNameAndExtension("Dawnguard.esm");
var dragonbornKey = ModKey.FromNameAndExtension("Dragonborn.esm");
var forcefulKey = ModKey.FromNameAndExtension("ForcefulTongue.esp");
var patchKey = ModKey.FromNameAndExtension("SoulTearCone.esp");

var skyrimPath = Path.Combine(gameData, "Skyrim.esm");
var dawnguardPath = Path.Combine(gameData, "Dawnguard.esm");
var forcefulPath = Path.Combine(gameData, "ForcefulTongue.esp");

if (!File.Exists(skyrimPath) || !File.Exists(dawnguardPath) || !File.Exists(forcefulPath))
{
    throw new FileNotFoundException($"Required masters were not found under {gameData}");
}

using var skyrim = SkyrimMod.CreateFromBinaryOverlay(skyrimPath, SkyrimRelease.SkyrimSE);
using var dawnguard = SkyrimMod.CreateFromBinaryOverlay(dawnguardPath, SkyrimRelease.SkyrimSE);
using var forceful = SkyrimMod.CreateFromBinaryOverlay(forcefulPath, SkyrimRelease.SkyrimSE);

var masters = new[] { skyrimKey, updateKey, dawnguardKey, dragonbornKey, forcefulKey };
var patch = new SkyrimMod(patchKey, SkyrimRelease.SkyrimSE);
patch.ModHeader.Author = "Codex";
patch.ModHeader.Description = "Soul Tear Cone optional patch for True Cone Shouts. Requires ForcefulTongue.esp. Converts Soul Tear into a cone projectile with original Soul Tear projectile art, vanilla Soul Tear damage in EFIT magnitude, True Cone Shouts visual scaling compatibility, and no level/category limit on timed reanimation.";
patch.ModHeader.MasterReferences.Clear();
foreach (var master in masters)
{
    patch.ModHeader.MasterReferences.Add(new MasterReference { Master = master });
}

var originalProjectile = GetRecord(dawnguard.Projectiles, dawnguardKey, 0x007CBB, "DLC01SoulRendProjectile");
var vanillaSoulTear1 = GetRecord(dawnguard.Spells, dawnguardKey, 0x015716, "DLC1VoiceSoulTear1");
var vanillaSoulTear2 = GetRecord(dawnguard.Spells, dawnguardKey, 0x015715, "DLC1VoiceSoulTear2");
var vanillaSoulTear3 = GetRecord(dawnguard.Spells, dawnguardKey, 0x0038BD, "DLC1VoiceSoulTear3");

var coneProjectile = patch.Projectiles.AddReturn(new Projectile(patch, "STC_SoulTearConeProjectile"));
coneProjectile.ObjectBounds = originalProjectile.ObjectBounds.DeepCopy();
coneProjectile.Model = originalProjectile.Model?.DeepCopy();
coneProjectile.Type = Projectile.TypeEnum.Cone;
coneProjectile.Flags = Projectile.Flag.Supersonic | Projectile.Flag.PassThroughSmallTransparent;
coneProjectile.Gravity = 0.0f;
coneProjectile.Speed = 1300.0f;
coneProjectile.Range = 4000.0f;
coneProjectile.ConeSpread = 10.0f;
coneProjectile.CollisionRadius = 16.0f;
coneProjectile.ImpactForce = originalProjectile.ImpactForce;
coneProjectile.TracerChance = originalProjectile.TracerChance;
coneProjectile.FadeDuration = originalProjectile.FadeDuration;
coneProjectile.SoundLevel = originalProjectile.SoundLevel;

foreach (var (group, formId, editorId) in new (IGroupGetter<IMagicEffectGetter> Group, uint FormId, string EditorId)[]
{
    (dawnguard.MagicEffects, 0x007CB5, "DLC01_SoulTearDamageFFAimed"),
    (dawnguard.MagicEffects, 0x015714, "DLC1VoiceSoulrendBlankHostile"),
    (dawnguard.MagicEffects, 0x01AA33, "DLC1VoiceSoulrendBlankHostile02"),
    (forceful.MagicEffects, 0x007CB3, "FT_DLC1VoiceSoulTearTrapFFActor"),
})
{
    var source = GetRecord(group, dawnguardKey, formId, editorId);
    var effect = patch.MagicEffects.GetOrAddAsOverride(source);
    effect.TargetType = TargetType.Aimed;
    effect.Projectile.SetTo(coneProjectile.FormKey);
}

var soulTear1 = patch.Spells.GetOrAddAsOverride(GetRecord(forceful.Spells, dawnguardKey, 0x015716, "FT_DLC1VoiceSoulTear1"));
soulTear1.Flags = SpellDataFlag.IgnoreResistance | SpellDataFlag.NoAbsorbOrReflect;
soulTear1.Effects.Clear();
soulTear1.Effects.Add(CopyEffect(vanillaSoulTear1, new FormKey(dawnguardKey, 0x015714), magnitude: 0.5f));

var soulTear2 = patch.Spells.GetOrAddAsOverride(GetRecord(forceful.Spells, dawnguardKey, 0x015715, "FT_DLC1VoiceSoulTear2"));
soulTear2.Flags = SpellDataFlag.IgnoreResistance | SpellDataFlag.NoAbsorbOrReflect;
soulTear2.Effects.Clear();
soulTear2.Effects.Add(CopyEffect(vanillaSoulTear2, new FormKey(dawnguardKey, 0x01AA33), magnitude: 0.5f));

var soulTear3 = patch.Spells.GetOrAddAsOverride(GetRecord(forceful.Spells, dawnguardKey, 0x0038BD, "FT_DLC1VoiceSoulTear3"));
soulTear3.Flags = SpellDataFlag.IgnoreResistance | SpellDataFlag.NoAbsorbOrReflect;
soulTear3.Effects.Clear();
soulTear3.Effects.Add(CopyEffect(vanillaSoulTear3, new FormKey(dawnguardKey, 0x007CB5), magnitude: 300.0f));
soulTear3.Effects.Add(CopyEffect(vanillaSoulTear3, new FormKey(dawnguardKey, 0x007CB3)));
soulTear3.Effects.Add(CopyEffect(vanillaSoulTear3, new FormKey(dawnguardKey, 0x016874)));

var reanimateEffectSource = GetRecord(forceful.MagicEffects, dawnguardKey, 0x007CB4, "FT_DLC1VoiceSoulTearReanimateFFAimed");
var reanimateEffect = patch.MagicEffects.GetOrAddAsOverride(reanimateEffectSource);
reanimateEffect.Conditions.Clear();
reanimateEffect.TargetType = TargetType.TargetActor;
reanimateEffect.Projectile.Clear();

var commandLimitPerk = patch.Perks.AddReturn(new Perk(patch, "STC_SoulTearCommandLimitPerk"));
commandLimitPerk.Hidden = true;
commandLimitPerk.Playable = true;
commandLimitPerk.NumRanks = 1;
commandLimitPerk.Effects.Add(new PerkEntryPointModifyValue
{
    EntryPoint = APerkEntryPointEffect.EntryType.ModCommandedActorLimit,
    Modification = PerkEntryPointModifyValue.ModificationType.Add,
    PerkConditionTabCount = 2,
    Value = 100.0f,
});
reanimateEffect.PerkToApply.SetTo(commandLimitPerk.FormKey);

var reanimateSpellSource = GetRecord(dawnguard.Spells, dawnguardKey, 0x007CBA, "DLC01SoulRendReanimateSpell");
var reanimateSpell = patch.Spells.GetOrAddAsOverride(reanimateSpellSource);
reanimateSpell.EditorID = "STC_DLC01SoulTearUnlimitedTimedReanimateSpell";
reanimateSpell.Effects.Clear();
var reanimateSpellEffect = new Effect();
reanimateSpellEffect.BaseEffect.SetTo(reanimateEffect.FormKey);
reanimateSpellEffect.Data = new EffectData
{
    Magnitude = 99999.0f,
    Area = 0,
    Duration = 60,
};
reanimateSpell.Effects.Add(reanimateSpellEffect);

var outputDir = Path.Combine(outputRoot, "Data");
Directory.CreateDirectory(outputDir);
patch.WriteToBinary(
    Path.Combine(outputDir, patchKey.FileName),
    new BinaryWriteParameters
    {
        MastersListContent = MastersListContentOption.NoCheck,
        MastersListOrdering = new MastersListOrderingByLoadOrder(masters),
    });

Directory.CreateDirectory(Path.Combine(outputRoot, "Docs", "SoulTearCone"));
File.WriteAllText(
    Path.Combine(outputRoot, "Docs", "SoulTearCone", "README.md"),
    """
    # SoulTearCone

    Optional Soul Tear patch for True Cone Shouts.

    Requirements:

    - Dawnguard
    - ForcefulTongue.esp
    - True Cone Shouts 1.2.0 or newer, if you want the enlarged cone VFX

    What it changes:

    - Converts Forceful Tongue's Soul Tear damage and soul-trap hit effects to a new Cone projectile.
    - Uses the original Dawnguard Soul Tear projectile NIF: `DLC01\Magic\DLC01_SoulRendProjectile.nif`.
    - Keeps the source records as Voice spells so True Cone Shouts can scale the cone projectile VFX.
    - Keeps vanilla third-word Soul Tear damage at 300, stored as EFIT magnitude for magnitude-scaling mods.
    - Uses Soul Tear Instant Death style first/second-word stagger magnitudes without adding Forceful Tongue's extra damage.
    - Keeps timed reanimation at 60 seconds.
    - Removes the Soul Tear reanimate magic effect condition and raises only the reanimation magnitude to 99999.
    - Applies a hidden perk that raises commanded actor limit by 100 while the reanimation effect is active.

    Load order:

    - Load after `ForcefulTongue.esp`.
    - Install True Cone Shouts as the main file.
    - Install this as the optional SoulTearCone file.
    """);

Console.WriteLine(Path.Combine(outputDir, patchKey.FileName));

static T GetRecord<T>(IGroupGetter<T> group, ModKey master, uint formId, string editorId)
    where T : class, IMajorRecordGetter
{
    var key = new FormKey(master, formId);
    if (group.TryGetValue(key, out var record))
    {
        return record;
    }

    throw new InvalidOperationException($"Could not find {editorId} [{master}:{formId:X6}].");
}

static Effect CopyEffect(ISpellGetter spell, FormKey baseEffect, float? magnitude = null)
{
    var source = spell.Effects.FirstOrDefault(x => x.BaseEffect.FormKey == baseEffect)
        ?? throw new InvalidOperationException($"Could not find effect {baseEffect} on {spell.EditorID}.");
    var copy = source.DeepCopy();
    copy.Data ??= new EffectData();
    if (magnitude.HasValue)
    {
        copy.Data.Magnitude = magnitude.Value;
    }

    return copy;
}
