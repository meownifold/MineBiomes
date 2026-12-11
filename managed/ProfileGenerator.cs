using System.Runtime.InteropServices;

namespace Cubiomes.Profile;

public sealed record ProfileRegion(string Generator, long Seed, int Dimension,
    int X, int Z, int Y, int Scale, int Width, int Height, bool Large = false,
    IReadOnlyList<BiomeOverride>? BiomeOverrides = null,
    IReadOnlyList<NoiseParameter>? NoiseParameters = null, ClimateBiomeTable? BiomeTable = null)
{
    public ClimateSampling Sampling { get; init; }
    public string? BiomeTableVersion { get; init; }

    public static ProfileRegion FromProfile(VersionProfile profile, long seed, int dimension,
        int x, int z, int width = 1, int height = 1, int? blockY = null, int? scale = null)
    {
        if (!profile.Dimensions.Contains(dimension))
            throw new ArgumentOutOfRangeException(nameof(dimension), "Dimension is disabled in this profile.");
        return new(profile.GeneratorVersion, seed, dimension, x, z, blockY ?? profile.DefaultY,
            scale ?? profile.DefaultScale, width, height, profile.LargeBiomes,
            profile.BiomeOverrides, profile.NoiseParameters, profile.BiomeTable)
            { Sampling = profile.Sampling, BiomeTableVersion = profile.BiomeTableVersion,
              ExactRelease = profile.ExactRelease };
    }

    /// <summary>Create a normal Overworld query for an exact stable release.</summary>
    public static ProfileRegion FromRelease(string version, long seed, int x, int z,
        int width = 1, int height = 1, int blockY = 64, int scale = 1)
    {
        if (ReleaseCatalog.mb_release_id(version) <= 0)
            throw new ArgumentException($"Exact release {version} is unavailable in this build.", nameof(version));
        return new(version, seed, 0, x, z, blockY, scale, width, height) { ExactRelease = version };
    }

    public string? ExactRelease { get; init; }
    public int Engine => ExactRelease is string name ? ReleaseCatalog.mb_release_id(name) : ProfileGenerator.EngineId(Generator);
    internal int LargeFlag => Large ? 1 : 0;
    internal bool HasRules => Dimension == 0 && BiomeOverrides is { Count: > 0 };
    internal bool HasNoise => Dimension == 0 && NoiseParameters is { Count: > 0 };
    internal bool HasTable => Dimension == 0 && BiomeTable != null;
    internal bool HasSampling => Dimension == 0 && Sampling != ClimateSampling.Auto;
    internal int BiomeEngine => Dimension == 0 && BiomeTableVersion is { } version
        ? ProfileGenerator.EngineId(version) : Engine;
    internal bool HasCustomBiomes => HasRules || HasNoise || HasTable || HasSampling
        || (Dimension == 0 && BiomeTableVersion is not null);
}

public static class ProfileGenerator
{
    private const string Dll = "CubiomesProfile";
    private const CallingConvention Abi = CallingConvention.Cdecl;
    [DllImport(Dll, CallingConvention = Abi)] private static extern int cv_version_count();
    [DllImport(Dll, CallingConvention = Abi)] private static extern IntPtr cv_version_name(int version);
    [DllImport(Dll, CallingConvention = Abi)] private static extern int cv_version_capabilities(int version);
    [DllImport(Dll, CallingConvention = Abi)] private static extern int cv_biomes(int version, long seed, int dim, int large, int scale, int cellX, int cellZ, int y, int width, int height, [Out] int[] ids, int count);
    [DllImport(Dll, CallingConvention = Abi)] private static extern int cv_biome_at(int version, long seed, int dim, int large, int x, int y, int z);
    [DllImport(Dll, CallingConvention = Abi)] private static extern IntPtr cv_biome_name(int version, int id);
    [DllImport(Dll, CallingConvention = Abi)] private static extern int cv_biome_available(int version, int dim, int id);
    [DllImport(Dll, CallingConvention = Abi)] private static extern int cv_configured_values_ex(int version, ClimateSampling sampling, int biomeVersion,
        long seed, int large, int layer, int scale, int cellX, int cellZ, int y, int width, int height,
        int[] channels, int[] firstOctaves, int[] lengths, double[] amplitudes, ulong[] salts, int noiseCount,
        int[] bounds, int ruleCount, [Out] int[] values, int capacity,
        int order, int[] steps, int stepCount, int[] parameters, int paramCount, ulong[] nodes, int nodeCount);
    [DllImport(Dll, CallingConvention = Abi)] private static extern int cv_climate_values(int version, long seed, int large, int layer, int scale, int cellX, int cellZ, int y, int width, int height, [Out] int[] values, int count);

    [DllImport(Dll, CallingConvention = Abi)] private static extern int mb_seed_biomes(int version, int large,
        int x, int y, int z, [In] long[] seeds, int count, [Out] int[] biomes, int capacity);
    [DllImport(Dll, CallingConvention = Abi)] private static extern int mb_climate6(int version, long seed, int large,
        int scale, int x, int y, int z, [Out] long[] climate);

    /// <summary>Exact cold Modern Overworld biome IDs for a batch of seeds at one block.</summary>
    public static int[] SeedBiomes(string version, long[] seeds, int x, int y, int z)
    {
        ArgumentNullException.ThrowIfNull(seeds);
        int mc = ReleaseCatalog.mb_release_id(version);
        if (mc <= 0) throw new ArgumentException($"Unknown release {version}.", nameof(version));
        var ids = new int[seeds.Length];
        Check(mb_seed_biomes(mc, 0, x, y, z, seeds, seeds.Length, ids, ids.Length));
        return ids;
    }

    /// <summary>Sample a seed batch with the same rules, dimension and Y as a displayed map.</summary>
    public static int[] SeedBiomes(ProfileRegion region, long[] seeds, int x, int z)
    {
        ArgumentNullException.ThrowIfNull(seeds);
        int engine = region.Engine;
        if (region.Dimension == 0 && !region.HasCustomBiomes && (cv_version_capabilities(engine) & 8) != 0)
        {
            var ids = new int[seeds.Length];
            Check(mb_seed_biomes(engine, region.LargeFlag, x, region.Y, z, seeds, seeds.Length, ids, ids.Length));
            return ids;
        }
        return Array.ConvertAll(seeds, seed => BiomeAt(region with { Seed = seed }, x, z));
    }

    /// <summary>All six channels at one block with the active profile, or null for non-climate worlds.</summary>
    public static long[]? ClimateAt(ProfileRegion region, int x, int z)
    {
        if (region.Dimension != 0 || (cv_version_capabilities(region.Engine) & 8) == 0) return null;
        if (region.HasCustomBiomes)
        {
            var point = region with { X = x, Z = z, Scale = 1, Width = 1, Height = 1 };
            return Enumerable.Range(1, 6).Select(layer => (long)ClimateValues(point, layer)[0]).ToArray();
        }
        var climate = new long[6];
        Check(mb_climate6(region.Engine, region.Seed, region.LargeFlag, 1, x, region.Y, z, climate));
        return climate;
    }

    /// <summary>Exact Modern Overworld climate at one block or quart coordinate, in 1/10000 units.</summary>
    public static long[] Climate6(string version, long seed, int x, int y, int z, bool quart = false)
    {
        int mc = ReleaseCatalog.mb_release_id(version);
        if (mc <= 0) throw new ArgumentException($"Unknown release {version}.", nameof(version));
        var climate = new long[6];
        Check(mb_climate6(mc, seed, 0, quart ? 4 : 1, x, y, z, climate));
        return climate;
    }

    internal sealed class NativeVersionList(string[] names) : IReadOnlyList<string>
    {
        public int Count => names.Length;
        public string this[int index] => names[index];
        public IEnumerator<string> GetEnumerator() => ((IEnumerable<string>)names).GetEnumerator();
        System.Collections.IEnumerator System.Collections.IEnumerable.GetEnumerator() => names.GetEnumerator();
        internal int? Capabilities(int index)
        {
            try { return cv_version_capabilities(index + 1); }
            catch (EntryPointNotFoundException) { return null; } // Legacy native library.
        }
    }

    public static IReadOnlyList<string> Versions { get; } = new NativeVersionList(Enumerable.Range(1, cv_version_count())
        .Select(i => Marshal.PtrToStringUTF8(cv_version_name(i)) ?? throw new InvalidDataException($"生成器 {i} 缺少版本名。")).ToArray());
    private static readonly Dictionary<string, int> Engines = Versions.Select((name, i) => (name, id: i + 1)).ToDictionary(x => x.name, x => x.id);
    public static int EngineId(string name) => Engines.TryGetValue(name, out int id) ? id : throw new ArgumentException($"未知生成器 {name}");

    private static int Cell(int block, int scale) => (int)Math.Floor((double)block / scale);

    private static int PixelCount(ProfileRegion r)
    {
        if (r.Width is < 1 or > 2048 || r.Height is < 1 or > 2048 || r.Scale is not (1 or 4 or 16 or 64 or 256))
            throw new ArgumentOutOfRangeException(nameof(r), "地图尺寸或比例超出支持范围。");
        return checked(r.Width * r.Height);
    }

    public static int[] Biomes(ProfileRegion r)
    {
        if (r.HasCustomBiomes) return ConfiguredValues(r, 0);
        var ids = new int[PixelCount(r)];
        int x = Cell(r.X, r.Scale), z = Cell(r.Z, r.Scale);
        Check(cv_biomes(r.Engine, r.Seed, r.Dimension, r.LargeFlag, r.Scale, x, z, r.Y,
            r.Width, r.Height, ids, ids.Length));
        return ids;
    }

    private static int[] ConfiguredValues(ProfileRegion r, int layer)
    {
        var values = new int[PixelCount(r)];
        var noise = r.NoiseParameters ?? Array.Empty<NoiseParameter>();
        var amplitudes = new double[16 * noise.Count];
        var salts = new ulong[2 * noise.Count];
        for (int i = 0; i < noise.Count; i++)
        {
            var parameter = noise[i];
            parameter.Amplitudes.CopyTo(amplitudes, 16 * i);
            salts[2 * i] = parameter.SaltLo;
            salts[2 * i + 1] = parameter.SaltHi;
        }
        var rules = r.BiomeOverrides ?? Array.Empty<BiomeOverride>();
        var table = layer == 0 ? r.BiomeTable : null;
        int classifier = layer == 0 && r.BiomeTableVersion is not null ? r.BiomeEngine : 0;
        Check(cv_configured_values_ex(r.Engine, r.Sampling, classifier, r.Seed, r.LargeFlag, layer, r.Scale, Cell(r.X, r.Scale), Cell(r.Z, r.Scale),
            r.Y, r.Width, r.Height, noise.Select(p => p.Channel).ToArray(), noise.Select(p => p.FirstOctave).ToArray(),
            noise.Select(p => p.Amplitudes.Length).ToArray(), amplitudes, salts, noise.Count,
            rules.SelectMany(rule => rule.Bounds).ToArray(), rules.Count, values, values.Length,
            table?.Order ?? 0, table?.Steps ?? Array.Empty<int>(), table?.Steps.Length ?? 0,
            table?.Parameters ?? Array.Empty<int>(), table?.Parameters.Length / 2 ?? 0,
            table?.Nodes ?? Array.Empty<ulong>(), table?.Nodes.Length ?? 0));
        return values;
    }

    public static int BiomeAt(ProfileRegion r, int x, int z)
    {
        if (r.HasCustomBiomes)
            return Biomes(r with { X = x, Z = z, Width = 1, Height = 1, Scale = 1 })[0];
        int id = cv_biome_at(r.Engine, r.Seed, r.Dimension, r.LargeFlag, x, r.Y, z);
        Check(id);
        return id;
    }

    public static string BiomeName(ProfileRegion r, int id)
    {
        if (id >= 256) return r.BiomeOverrides![id - 256].Name;
        if (r.HasTable && r.BiomeTable!.Biomes.TryGetValue(id, out var info)) return info.Name;
        return Marshal.PtrToStringUTF8(cv_biome_name(r.BiomeEngine, id)) ?? $"Biome {id}";
    }

    public static bool HasBiome(ProfileRegion r, int id) => id >= 256
        ? r.HasRules && id - 256 < r.BiomeOverrides!.Count
        : r.HasTable ? r.BiomeTable!.Nodes.Any(node => node >> 48 == (ulong)(0xff00 | id))
        : cv_biome_available(r.BiomeEngine, r.Dimension, id) != 0;

    public static int[] ClimateValues(ProfileRegion region, int layer)
    {
        if (layer is < 1 or > 6 || region.Dimension != 0)
            throw new ArgumentOutOfRangeException(nameof(layer), "Climate layers 1 through 6 require the Overworld.");
        if (region.HasNoise || region.HasSampling) return ConfiguredValues(region, layer);
        var values = new int[PixelCount(region)];
        Check(cv_climate_values(region.Engine, region.Seed, region.LargeFlag, layer, region.Scale,
            Cell(region.X, region.Scale), Cell(region.Z, region.Scale), region.Y, region.Width, region.Height,
            values, values.Length));
        return values;
    }
    private static void Check(int code)
    {
        if (code == -4) throw new InvalidOperationException("查询区域过大，请放大地图后重试。");
        if (code < 0) throw new InvalidOperationException($"生成器未能完成查询（{code}）。请检查所选图层、维度和坐标。");
    }
}
