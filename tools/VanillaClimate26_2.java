// Independent Mojang normal-preset biome oracle, adapted to the 26.1/26.2 signatures.
import java.util.SplittableRandom;
import net.minecraft.SharedConstants;
import net.minecraft.core.Holder;
import net.minecraft.core.registries.Registries;
import net.minecraft.server.Bootstrap;
import net.minecraft.server.WorldLoader;
import net.minecraft.server.packs.repository.ServerPacksSource;
import net.minecraft.world.level.WorldDataConfiguration;
import net.minecraft.world.level.biome.MultiNoiseBiomeSourceParameterLists;
import net.minecraft.world.level.levelgen.NoiseBasedChunkGenerator;
import net.minecraft.world.level.levelgen.RandomState;
import net.minecraft.world.level.levelgen.presets.WorldPresets;

class VanillaClimate26_2 {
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

    public static void main(String[] args) {
        if (args.length != 2 || !java.util.Set.of("quart", "edges").contains(args[0]) || !args[1].equals("normal"))
            throw new IllegalArgumentException("expected quart/edges normal");
        boolean edges = args[0].equals("edges");
        var probes = new java.util.ArrayList<int[]>();
        if (edges) {
            var input = new java.util.Scanner(System.in);
            while (input.hasNextInt())
                probes.add(new int[] {input.nextInt(), input.nextInt(), input.nextInt()});
        }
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
                    var sampler = state.sampler();

                    for (int i=0; i<(edges ? probes.size() : 8192); i++) {
                        int lim=i<4096?16384:7500000;
                        int x=rng.nextInt(-lim,lim), y=rng.nextInt(-16,80), z=rng.nextInt(-lim,lim);
                        if (edges) {
                            int[] probe = probes.get(i);
                            x = probe[0]; y = probe[1]; z = probe[2];
                        }
                        var p=sampler.sample(x,y,z);
                        cursor.remove();
                        var biome=params.findValue(p);
                        System.out.printf("MB_CLIMATE %d %d %d %d %d %d %d %d %d %d %s%n",
                           seed,x,y,z,p.temperature(),p.humidity(),p.continentalness(),p.erosion(),p.depth(),p.weirdness(),id(biome));
                    }
                }
                resources.close();
                return true;
            }, Runnable::run, Runnable::run).join();
    }
}
