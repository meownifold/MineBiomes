using Cubiomes.Profile;

if (args.Length != 5 || !long.TryParse(args[1], out long seed) ||
    !int.TryParse(args[2], out int x) || !int.TryParse(args[3], out int y) ||
    !int.TryParse(args[4], out int z))
{
    Console.Error.WriteLine("Usage: ProfileQuery <profile.json> <seed> <block-x> <block-y> <block-z>");
    return 2;
}
var catalog = ProfileCatalog.LoadFile(ProfileGenerator.Versions, args[0]);
if (catalog.Diagnostics.Count != 0)
{
    Console.Error.WriteLine(string.Join(Environment.NewLine, catalog.Diagnostics));
    return 1;
}
var profile = catalog.Profiles.Single(p => p.IsCustom);
var location = ProfileRegion.FromProfile(profile, seed, 0, x, z, blockY: y, scale: 1);
int biome = ProfileGenerator.BiomeAt(location, x, z);
Console.WriteLine($"{biome} {ProfileGenerator.BiomeName(location, biome)}");
return 0;
