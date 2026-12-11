using System;
using System.Buffers.Binary;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;
using System.Text.RegularExpressions;

namespace Cubiomes.Profile;

public sealed record BiomeOverride(string Name, int Rgb, int[] Bounds);
public sealed record NoiseParameter(int Channel, int FirstOctave, double[] Amplitudes, ulong SaltLo, ulong SaltHi);
public enum ClimateSampling { Auto = 0, Vanilla1_18 = 1, Vanilla26_3 = 2 }

public sealed record VersionProfile(
    string Id,
    string DisplayName,
    string GeneratorVersion,
    IReadOnlyList<int> Dimensions,
    int DefaultY,
    int DefaultScale,
    bool LargeBiomes,
    bool EnableStructures,
    bool SupportsClimate,
    bool IsCustom,
    IReadOnlyList<BiomeOverride> BiomeOverrides,
    IReadOnlyList<NoiseParameter> NoiseParameters,
    ClimateBiomeTable? BiomeTable)
{
    internal bool SupportsLargeBiomes { get; init; } = true;
    public string? ExactRelease { get; init; }
    public ClimateSampling Sampling { get; init; }
    public string? BiomeTableVersion { get; init; }
    public override string ToString() => DisplayName;
}

public sealed class ProfileCatalog
{
    public IReadOnlyList<VersionProfile> Profiles { get; }
    public IReadOnlyList<string> Diagnostics { get; }
    internal static readonly Regex ResourceName = new(@"\A[a-z0-9_.-]+:[a-z0-9/._-]+\z");

    private ProfileCatalog(IReadOnlyList<VersionProfile> profiles, IReadOnlyList<string> diagnostics)
    {
        Profiles = profiles;
        Diagnostics = diagnostics;
    }

    // engineVersions contains the canonical mc2str names in MCVersion order.
    public static ProfileCatalog Load(IReadOnlyList<string> engineVersions, string directory, bool createDirectory = false)
    {
        try
        {
            if (createDirectory)
                Directory.CreateDirectory(directory);

            var files = Directory.GetFiles(directory, "*.json", SearchOption.TopDirectoryOnly);
            Array.Sort(files, StringComparer.OrdinalIgnoreCase);
            return ReadFiles(engineVersions, files);
        }
        catch (Exception e) when (e is IOException or UnauthorizedAccessException)
        {
            return ReadFiles(engineVersions, Array.Empty<string>(), $"无法读取配置目录 {directory}：{e.Message}");
        }
    }

    public static ProfileCatalog LoadFile(IReadOnlyList<string> engineVersions, string path) =>
        ReadFiles(engineVersions, new[] { path });

    private static ProfileCatalog ReadFiles(
        IReadOnlyList<string> engineVersions, IReadOnlyList<string> files, string? directoryError = null)
    {
        var builtIns = new List<VersionProfile>();
        var engines = new Dictionary<string, VersionProfile>(StringComparer.Ordinal);
        bool hasEnd = false;
        bool hasClimate = false;
        for (int i = 0; i < engineVersions.Count; i++)
        {
            string version = engineVersions[i];
            if (version == "1.0") hasEnd = true;
            if (version == "1.18") hasClimate = true;
            int[] dimensions = hasEnd ? [0, -1, 1] : [0, -1];
            int? flags = (engineVersions as ProfileGenerator.NativeVersionList)?.Capabilities(i);
            if (flags is int bits)
                dimensions = new[] { (Dimension: 0, Mask: 1), (Dimension: -1, Mask: 2), (Dimension: 1, Mask: 4) }
                    .Where(d => (bits & d.Mask) != 0).Select(d => d.Dimension).ToArray();
            var profile = new VersionProfile(version, version, version, dimensions,
                64, 4, false, flags is null || (flags.Value & 16) != 0,
                flags is null ? hasClimate : (flags.Value & 8) != 0,
                false, Array.Empty<BiomeOverride>(), Array.Empty<NoiseParameter>(), null)
                { SupportsLargeBiomes = flags is null || (flags.Value & 32) != 0 };
            builtIns.Add(profile);
            engines.Add(version, profile);
        }
        builtIns.Reverse();

        var profiles = new List<VersionProfile>();
        var usedIds = new HashSet<string>(engines.Keys, StringComparer.OrdinalIgnoreCase);
        var diagnostics = new List<string>();
        if (directoryError is not null)
            diagnostics.Add(directoryError);

        foreach (var path in files)
        {
            try
            {
                using var stream = File.OpenRead(path);
                var file = JsonSerializer.Deserialize(stream, ProfileJsonContext.Default.ProfileFile)
                    ?? throw new InvalidDataException("配置内容必须是 JSON 对象。");
                var profile = Resolve(file, engines, path);
                if (!usedIds.Add(profile.Id))
                    throw new InvalidDataException($"配置 ID “{profile.Id}” 已被使用。");

                profiles.Add(profile);
            }
            catch (Exception e) when (e is JsonException or InvalidDataException or IOException or UnauthorizedAccessException)
            {
                diagnostics.Add($"{Path.GetFileName(path)}：{e.Message}");
            }
        }

        profiles.AddRange(builtIns);
        return new ProfileCatalog(profiles.AsReadOnly(), diagnostics.AsReadOnly());
    }

    private static VersionProfile Resolve(ProfileFile file, IReadOnlyDictionary<string, VersionProfile> engines, string path)
    {
        if (file.SchemaVersion != 1)
            throw new InvalidDataException($"未知的 schemaVersion {file.SchemaVersion}，此查看器支持 1。");
        if (string.IsNullOrWhiteSpace(file.Id) || file.Id.Any(c =>
            !char.IsAsciiLetterOrDigit(c) && c is not ('.' or '-' or '_')))
            throw new InvalidDataException("id 必须由英文字母、数字、点、连字符或下划线组成。");
        if (string.IsNullOrWhiteSpace(file.DisplayName))
            throw new InvalidDataException("displayName 必须填写。");
        if (file.GeneratorVersion is null || !engines.TryGetValue(file.GeneratorVersion, out var engine))
            throw new InvalidDataException($"generatorVersion “{file.GeneratorVersion}” 未找到，请填写内置版本列表中的名称。");
        if (file.DefaultY is < -2048 or > 2047)
            throw new InvalidDataException("defaultY 必须位于 -2048 到 2047 之间。");
        if (file.DefaultScale is not (1 or 4 or 16 or 64 or 256))
            throw new InvalidDataException("defaultScale 可选 1、4、16、64 或 256。");

        IReadOnlyList<int> dimensions = engine.Dimensions;
        if (file.Dimensions is not null)
        {
            if (file.Dimensions.Length == 0)
                throw new InvalidDataException("dimensions 至少需要一个维度。");

            var selected = new List<int>();
            foreach (var name in file.Dimensions)
            {
                int dimension = name switch
                {
                    "overworld" => 0,
                    "nether" => -1,
                    "end" => 1,
                    _ => throw new InvalidDataException($"未知的维度 “{name}”。")
                };
                if (!engine.Dimensions.Contains(dimension) || selected.Contains(dimension))
                    throw new InvalidDataException($"维度 “{name}” 对 {engine.GeneratorVersion} 无效或重复。");
                selected.Add(dimension);
            }
            dimensions = selected.AsReadOnly();
        }

        if (file.LargeBiomes && !engine.SupportsLargeBiomes)
            throw new InvalidDataException($"生成器 {engine.GeneratorVersion} 不支持 largeBiomes。");
        if (file.EnableStructures && !engine.EnableStructures)
            throw new InvalidDataException($"生成器 {engine.GeneratorVersion} 不支持 enableStructures。");

        ClimateSampling sampling = file.ClimateSampling switch
        {
            null or "auto" => ClimateSampling.Auto,
            "1.18" => ClimateSampling.Vanilla1_18,
            "26.3" => ClimateSampling.Vanilla26_3,
            _ => throw new InvalidDataException("climateSampling 可选 auto、1.18 或 26.3。")
        };
        if (file.BiomeTableVersion is { } tableVersion)
        {
            if (!engines.TryGetValue(tableVersion, out var classifier) || !classifier.SupportsClimate)
                throw new InvalidDataException("biomeTableVersion 必须是内置的 1.18 或更新版本。");
            if (file.BiomeTable is not null)
                throw new InvalidDataException("biomeTableVersion 和 biomeTable 只能指定一个。");
        }
        bool customClimate = file.BiomeOverrides is { Length: > 0 } || file.NoiseParameters is { Length: > 0 }
            || file.BiomeTable is not null || file.BiomeTableVersion is not null || sampling != ClimateSampling.Auto;
        if (customClimate && (!engine.SupportsClimate || !dimensions.Contains(0) || file.EnableStructures))
            throw new InvalidDataException("自定义气候噪声和群系规则或表需要包含主世界的 1.18 或更新生成器，并且 enableStructures 必须为 false。");

        return engine with
        {
            Id = file.Id, DisplayName = file.DisplayName.Trim(), Dimensions = dimensions,
            DefaultY = file.DefaultY, DefaultScale = file.DefaultScale, LargeBiomes = file.LargeBiomes,
            EnableStructures = file.EnableStructures, IsCustom = true,
            Sampling = sampling, BiomeTableVersion = file.BiomeTableVersion,
            BiomeOverrides = ResolveRules(file), NoiseParameters = ResolveNoise(file),
            BiomeTable = file.BiomeTable is null ? null : ClimateBiomeTable.Load(path, file.BiomeTable)
        };
    }

    private static IReadOnlyList<NoiseParameter> ResolveNoise(ProfileFile file)
    {
        if (file.NoiseParameters is not { Length: > 0 } entries)
            return Array.Empty<NoiseParameter>();
        var parameters = new List<NoiseParameter>();
        var channels = new HashSet<int>();
        for (int i = 0; i < entries.Length; i++)
        {
            var noise = entries[i];
            string field = $"noiseParameters[{i}]";
            if (noise is null)
                throw new InvalidDataException($"{field} 需要一个噪声参数对象。");
            int channel = noise.Channel switch
            {
                "temperature" => 0, "humidity" => 1, "continentalness" => 2,
                "erosion" => 3, "shift" => 4, "weirdness" => 5,
                _ => throw new InvalidDataException($"{field}.channel 无法识别：“{noise.Channel}”。")
            };
            if (!channels.Add(channel))
                throw new InvalidDataException($"{field}.channel 重复：“{noise.Channel}”。");
            if (noise.NoiseId is null || !ResourceName.IsMatch(noise.NoiseId))
                throw new InvalidDataException($"{field}.noiseId 需要命名空间和资源路径，例如 minecraft:temperature。");
            if (noise.FirstOctave is < -16 or > 0)
                throw new InvalidDataException($"{field}.firstOctave 必须位于 -16 到 0 之间。");
            if (noise.Amplitudes is not { Length: >= 1 and <= 16 } amplitudes || !amplitudes.Any(a => a > 0))
                throw new InvalidDataException($"{field}.amplitudes 需要 1 到 16 项，并且至少一项大于零。");
            for (int j = 0; j < amplitudes.Length; j++)
            {
                double value = amplitudes[j];
                if (!double.IsFinite(value) || value is < 0 or > 16 || (value != 0 && noise.FirstOctave + j > 0))
                    throw new InvalidDataException($"{field}.amplitudes[{j}] 必须位于 0 到 16 之间，八度高于 0 时振幅必须为 0。");
            }

            // Minecraft's positional random factory hashes the UTF-8 resource name into two big-endian words.
            byte[] salt = MD5.HashData(Encoding.UTF8.GetBytes(noise.NoiseId));
            parameters.Add(new NoiseParameter(channel, noise.FirstOctave, amplitudes,
                BinaryPrimitives.ReadUInt64BigEndian(salt), BinaryPrimitives.ReadUInt64BigEndian(salt.AsSpan(8))));
        }
        return parameters.AsReadOnly();
    }

    private static IReadOnlyList<BiomeOverride> ResolveRules(ProfileFile file)
    {
        if (file.BiomeOverrides is not { Length: > 0 } rules)
            return Array.Empty<BiomeOverride>();
        if (rules.Length > 256)
            throw new InvalidDataException("biomeOverrides 最多支持 256 条规则。");

        var overrides = new List<BiomeOverride>(rules.Length);
        for (int i = 0; i < rules.Length; i++)
        {
            var rule = rules[i];
            string field = $"biomeOverrides[{i}]";
            if (rule?.Name is null || !ResourceName.IsMatch(rule.Name))
                throw new InvalidDataException($"{field}.name 需要小写的命名空间和资源路径，例如 example:cool_plains。");
            if (rule.Color is not { Length: 7 } color || color[0] != '#' ||
                !int.TryParse(color.AsSpan(1), NumberStyles.AllowHexSpecifier, CultureInfo.InvariantCulture, out int rgb))
                throw new InvalidDataException($"{field}.color 需要 #RRGGBB 格式的颜色。");

            var bounds = new int[12];
            WriteRange(bounds, 0, rule.Temperature, $"{field}.temperature");
            WriteRange(bounds, 2, rule.Humidity, $"{field}.humidity");
            WriteRange(bounds, 4, rule.Continentalness, $"{field}.continentalness");
            WriteRange(bounds, 6, rule.Erosion, $"{field}.erosion");
            WriteRange(bounds, 8, rule.Depth, $"{field}.depth");
            WriteRange(bounds, 10, rule.Weirdness, $"{field}.weirdness");
            overrides.Add(new BiomeOverride(rule.Name, rgb, bounds));
        }
        return overrides.AsReadOnly();
    }

    private static void WriteRange(int[] bounds, int offset, decimal[]? range, string field)
    {
        if (range is null)
        {
            bounds[offset] = int.MinValue;
            bounds[offset + 1] = int.MaxValue;
            return;
        }
        if (range.Length != 2 || range[0] > range[1])
            throw new InvalidDataException($"{field} 需要两个从小到大排列的数值 [min, max]。");
        for (int i = 0; i < 2; i++)
        {
            decimal value = range[i];
            if (value < int.MinValue / 10000m || value > int.MaxValue / 10000m ||
                decimal.Round(value, 4) != value)
                throw new InvalidDataException($"{field} 的边界乘以 10000 后必须是有符号 32 位整数。");
            bounds[offset + i] = (int)(value * 10000m);
        }
    }
}

[JsonUnmappedMemberHandling(JsonUnmappedMemberHandling.Disallow)]
internal sealed class ProfileFile
{
    public required int SchemaVersion { get; init; }
    public required string Id { get; init; }
    public required string DisplayName { get; init; }
    public required string GeneratorVersion { get; init; }
    public string[]? Dimensions { get; set; }
    public int DefaultY { get; set; } = 64;
    public int DefaultScale { get; set; } = 4;
    public bool LargeBiomes { get; set; }
    public bool EnableStructures { get; set; }
    public OverrideFile[]? BiomeOverrides { get; set; }
    public NoiseFile[]? NoiseParameters { get; set; }
    public string? BiomeTable { get; set; }
    public string? ClimateSampling { get; set; }
    public string? BiomeTableVersion { get; set; }
}

[JsonUnmappedMemberHandling(JsonUnmappedMemberHandling.Disallow)]
internal sealed class NoiseFile
{
    public required string Channel { get; init; }
    public required string NoiseId { get; init; }
    public required int FirstOctave { get; init; }
    public required double[] Amplitudes { get; init; }
}

[JsonUnmappedMemberHandling(JsonUnmappedMemberHandling.Disallow)]
internal sealed class OverrideFile
{
    public required string Name { get; init; }
    public required string Color { get; init; }
    public decimal[]? Temperature { get; init; }
    public decimal[]? Humidity { get; init; }
    public decimal[]? Continentalness { get; init; }
    public decimal[]? Erosion { get; init; }
    public decimal[]? Depth { get; init; }
    public decimal[]? Weirdness { get; init; }
}

[JsonSourceGenerationOptions(PropertyNamingPolicy = JsonKnownNamingPolicy.CamelCase)]
[JsonSerializable(typeof(ProfileFile))]
[JsonSerializable(typeof(BiomeTableFile))]
internal partial class ProfileJsonContext : JsonSerializerContext { }
