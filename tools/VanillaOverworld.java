import java.util.ArrayList;
import java.util.SplittableRandom;
import net.minecraft.SharedConstants;
import net.minecraft.core.Holder;
import net.minecraft.core.registries.Registries;
import net.minecraft.server.Bootstrap;
import net.minecraft.server.WorldLoader;
import net.minecraft.server.packs.repository.ServerPacksSource;
import net.minecraft.world.level.LevelHeightAccessor;
import net.minecraft.world.level.WorldDataConfiguration;
import net.minecraft.world.level.biome.BiomeManager;
import net.minecraft.world.level.biome.Climate;
import net.minecraft.world.level.biome.MultiNoiseBiomeSourceParameterLists;
import net.minecraft.world.level.levelgen.NoiseBasedChunkGenerator;
import net.minecraft.world.level.levelgen.RandomState;
import net.minecraft.world.level.levelgen.presets.WorldPresets;

class VanillaOverworld {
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

    static void visit(Object node, ArrayList<String> output) {
        int start = output.size();
        output.add(null);
        boolean leaf = node.getClass().getSimpleName().equals("Leaf");
        if (!leaf) {
            for (Object child : (Object[]) field(node, "children")) visit(child, output);
        }
        var space = (Climate.Parameter[]) field(node, "parameterSpace");
        if (space.length != 7 || space[6].min() != 0 || space[6].max() != 0)
            throw new IllegalStateException("Nonconstant seventh axis cannot be dropped");
        var line = new StringBuilder("MB_NODE ").append(output.size()).append(' ')
            .append(leaf ? id((Holder<?>) field(node, "value")) : "-");
        for (int i = 0; i < 6; ++i)
            line.append(' ').append(space[i].min()).append(' ').append(space[i].max());
        output.set(start, line.toString());
    }

    static RandomState createState(Object noise, long seed, NoiseBasedChunkGenerator gen, LevelHeightAccessor height) {
        try {
            for (var m : RandomState.class.getMethods()) {
                if (m.getName().equals("createForGenerator") && m.getParameterCount() == 4)
                    return (RandomState) m.invoke(null, noise, seed, gen, height);
                if (m.getName().equals("create") && m.getParameterCount() == 3
                        && m.getParameterTypes()[1] == long.class)
                    return (RandomState) m.invoke(null, noise, seed, gen.generatorSettings().value());
            }
        } catch (ReflectiveOperationException e) {
            throw new IllegalStateException(e);
        }
        throw new IllegalStateException("Unknown RandomState factory");
    }

    static void query(BiomeManager bm, ThreadLocal<?> cursor, long seed, int x, int y, int z) {
        cursor.remove(); // Same cold tie policy as the deterministic exact C map.
        System.out.printf("MB_POINT %d %d %d %d %s%n", seed, x, y, z, id(bm.getBiome(x, y, z)));
    }

    public static void main(String[] args) {
        if (args.length != 2 || !java.util.Set.of("index","points","quart","edges").contains(args[0])
                || !java.util.Set.of("normal","large").contains(args[1]))
            throw new IllegalArgumentException("expected index/points/quart/edges and normal/large");
        boolean edges = args[0].equals("edges");
        var probes = new ArrayList<int[]>();
        if (edges) {
            var input = new java.util.Scanner(System.in);
            while (input.hasNextInt())
                probes.add(new int[] {input.nextInt(), input.nextInt(), input.nextInt()});
        }
        boolean large = args[1].equals("large");
        SharedConstants.tryDetectVersion();
        Bootstrap.bootStrap();
        var config = new WorldLoader.InitConfig(
            new WorldLoader.PackConfig(ServerPacksSource.createVanillaTrustedRepository(),
                WorldDataConfiguration.DEFAULT, true, false),
            net.minecraft.commands.Commands.CommandSelection.DEDICATED,
            net.minecraft.server.permissions.PermissionSet.NO_PERMISSIONS);
        WorldLoader.load(config,
            ctx -> new WorldLoader.DataLoadOutput<>(ctx.datapackWorldRegistries(), ctx.datapackDimensions()),
            (resources, reloadable, layers, regs) -> {
                var params = regs.lookupOrThrow(Registries.MULTI_NOISE_BIOME_SOURCE_PARAMETER_LIST)
                    .getOrThrow(MultiNoiseBiomeSourceParameterLists.OVERWORLD).value().parameters();
                var tree = field(params, "index");
                if (args[0].equals("index")) {
                    var out = new ArrayList<String>();
                    visit(field(tree, "root"), out);
                    out.forEach(line -> System.out.printf("%s%n", line));
                } else {
                    var cursor = (ThreadLocal<?>) field(tree, "lastResult");
                    var stem = large ? regs.lookupOrThrow(Registries.WORLD_PRESET)
                        .getOrThrow(WorldPresets.LARGE_BIOMES).value().overworld().orElseThrow()
                        : WorldPresets.getNormalOverworld(regs);
                    var gen = (NoiseBasedChunkGenerator) stem.generator();
                    var dim = stem.type().value();
                    var h = LevelHeightAccessor.create(dim.minY(), dim.height());
                    var noise = regs.lookupOrThrow(Registries.NOISE);
                    var samples = new long[] {8675309, -3829811542736183482L, 514, 293, 0, 42, -1,
                        Long.MIN_VALUE, Long.MAX_VALUE, 20261130};
                    var rng = new SplittableRandom(82432);
                    for (long seed : samples) {
                        var state = createState(noise, seed, gen, h);
                        if (edges || args[0].equals("quart")) {
                            var sampler = state.createClimateSampler(net.minecraft.world.level.levelgen.densityfunction.SamplerContext.EMPTY_UNCACHED);
                            int points = edges ? probes.size() : large ? 1024 : 8192;
                            for (int i = 0; i < points; ++i) {
                                int span = i < points / 2 ? 16384 : 7500000;
                                int x = rng.nextInt(-span, span), y = rng.nextInt(-16, 80), z = rng.nextInt(-span, span);
                                if (edges) {
                                    int[] p = probes.get(i);
                                    x = p[0]; y = p[1]; z = p[2];
                                }
                                cursor.remove();
                                var q = sampler.sample(x, y, z);
                                System.out.printf("MB_CLIMATE %d %d %d %d %d %d %d %d %d %d %s%n",
                                    seed,x,y,z,q.temperature(),q.humidity(),q.continentalness(),q.erosion(),q.depth(),q.weirdness(),
                                    id(params.findValue(q)));
                            }
                            continue;
                        }
                        var bm = new BiomeManager(gen.getBiomeSource().createUncachedResolver(state),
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
                }
                resources.close();
                return true;
            }, Runnable::run, Runnable::run).join();
    }
}
