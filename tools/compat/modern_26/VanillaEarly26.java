// Independent Mojang normal-preset biome oracle, adapted to the 26.1/26.2 signatures.
import java.util.SplittableRandom;
import net.minecraft.SharedConstants;
import net.minecraft.core.Holder;
import net.minecraft.core.registries.Registries;
import net.minecraft.server.Bootstrap;
import net.minecraft.server.WorldLoader;
import net.minecraft.server.packs.repository.ServerPacksSource;
import net.minecraft.world.level.WorldDataConfiguration;
import net.minecraft.world.level.biome.BiomeManager;
import net.minecraft.world.level.biome.MultiNoiseBiomeSourceParameterLists;
import net.minecraft.world.level.levelgen.NoiseBasedChunkGenerator;
import net.minecraft.world.level.levelgen.RandomState;
import net.minecraft.world.level.levelgen.presets.WorldPresets;

class VanillaEarly26 {
    static Object field(Object obj, String name) {
        for (var type = (Class<?>) obj.getClass(); type != null; type = type.getSuperclass()) {
            try {
                var f = type.getDeclaredField(name);
                f.setAccessible(true);
                return f.get(obj);
            } catch (NoSuchFieldException ignored) {
            } catch (ReflectiveOperationException e) {
                throw new IllegalStateException(e);
            }
        }
        throw new IllegalArgumentException(name);
    }

    static String id(Holder<?> biome) {
        return biome.unwrapKey().orElseThrow().identifier().toString();
    }

    static void query(BiomeManager bm, ThreadLocal<?> cursor, long seed, int x, int y, int z) {
        cursor.remove(); // Same cold tie policy as the deterministic exact C map.
        System.out.printf("MB_POINT %d %d %d %d %s%n", seed, x, y, z, id(bm.getBiome(new net.minecraft.core.BlockPos(x, y, z))));
    }

    public static void main(String[] args) {
        if (args.length != 1 || !args[0].equals("points"))
            throw new IllegalArgumentException("expected points");
        SharedConstants.tryDetectVersion();
        Bootstrap.bootStrap();
        var config = new WorldLoader.InitConfig(
            new WorldLoader.PackConfig(ServerPacksSource.createVanillaTrustedRepository(),
                WorldDataConfiguration.DEFAULT, true, false),
            net.minecraft.commands.Commands.CommandSelection.DEDICATED,
            net.minecraft.server.permissions.PermissionSet.NO_PERMISSIONS);
        WorldLoader.load(config,
            ctx -> new WorldLoader.DataLoadOutput<>(ctx.datapackWorldgen(), ctx.datapackDimensions()),
            (resources, reloadable, layers, regs) -> {
                var params = regs.lookupOrThrow(Registries.MULTI_NOISE_BIOME_SOURCE_PARAMETER_LIST)
                    .getOrThrow(MultiNoiseBiomeSourceParameterLists.OVERWORLD).value().parameters();
                var tree = field(params, "index");
                var cursor = (ThreadLocal<?>) field(tree, "lastResult");
                var stem = WorldPresets.getNormalOverworld(regs);
                var gen = (NoiseBasedChunkGenerator) stem.generator();
                var noise = regs.lookupOrThrow(Registries.NOISE);
                var samples = new long[] {8675309, -3829811542736183482L, 514, 293, 0, 42, -1,
                    Long.MIN_VALUE, Long.MAX_VALUE, 20261130};
                var rng = new SplittableRandom(82432);
                for (long seed : samples) {
                    var state = RandomState.create(gen.generatorSettings().value(), noise, seed);
                    var bm = new BiomeManager((qx, qy, qz) -> gen.getBiomeSource().getNoiseBiome(qx, qy, qz, state.sampler()),
                        BiomeManager.obfuscateSeed(seed));
                    for (int i = 0; i < 256; ++i)
                        query(bm, cursor, seed, rng.nextInt(-29_000_000, 29_000_000),
                            rng.nextInt(-64, 320), rng.nextInt(-29_000_000, 29_000_000));
                    if (seed == 8675309) {
                        for (int x = 1456; x < 1488; ++x)
                            for (int z = 336; z < 368; ++z) query(bm, cursor, seed, x, 0, z);
                    }
                    if (seed == -3829811542736183482L) query(bm, cursor, seed, 68148, 77, 80990);
                    if (seed == 293) query(bm, cursor, seed, 0, 63, 0);
                    if (seed == 514) query(bm, cursor, seed, 1557950, 25, -24433376);
                }
                resources.close();
                return true;
            }, Runnable::run, Runnable::run).join();
    }
}
