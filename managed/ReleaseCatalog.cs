using System.Runtime.InteropServices;

namespace Cubiomes.Profile;

public enum ReleaseEra { Unknown = 0, Legacy = 1, Modern = 2, Ancient = 3 }

/// <summary>Exact launcher release. A backend recipe may be shared with other releases.</summary>
public sealed record MineBiomesRelease(string Id, ReleaseEra Era, string Recipe, string? ServerSha1, bool IsAvailable);

public static class ReleaseCatalog
{
    private const string Dll = "CubiomesProfile";
    private const CallingConvention Abi = CallingConvention.Cdecl;

    [DllImport(Dll, CallingConvention = Abi)] private static extern int mb_release_count();
    [DllImport(Dll, CallingConvention = Abi)] private static extern IntPtr mb_release_name(int index);
    [DllImport(Dll, CallingConvention = Abi)] private static extern IntPtr mb_release_recipe(int index);
    [DllImport(Dll, CallingConvention = Abi)] private static extern IntPtr mb_release_server_sha1(int index);
    [DllImport(Dll, CallingConvention = Abi)] private static extern int mb_release_era(int index);
    [DllImport(Dll, CallingConvention = Abi)] internal static extern int mb_release_id(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string version);

    public static IReadOnlyList<MineBiomesRelease> Releases()
    {
        int count;
        try { count = mb_release_count(); }
        catch (EntryPointNotFoundException) { return Array.Empty<MineBiomesRelease>(); }
        var releases = new MineBiomesRelease[count];
        for (int i = 0; i < count; i++)
        {
            string id = Marshal.PtrToStringUTF8(mb_release_name(i)) ?? throw new InvalidDataException("Missing release ID.");
            string recipe = Marshal.PtrToStringUTF8(mb_release_recipe(i)) ?? throw new InvalidDataException("Missing release recipe.");
            releases[i] = new(id, (ReleaseEra)mb_release_era(i), recipe,
                Marshal.PtrToStringUTF8(mb_release_server_sha1(i)), mb_release_id(id) > 0);
        }
        return Array.AsReadOnly(releases);
    }

    /// <summary>Stable releases in newest-first order, scoped to the normal Overworld.</summary>
    public static IReadOnlyList<VersionProfile> OverworldProfiles() =>
        Releases().Where(r => r.IsAvailable).Reverse().Select(r =>
            new VersionProfile($"release/{r.Id}", $"{r.Id} · 正式版", r.Recipe, [0],
                64, 4, false, false, r.Era == ReleaseEra.Modern, false, [], [], null)
                { ExactRelease = r.Id, SupportsLargeBiomes = false }).ToArray();
}
