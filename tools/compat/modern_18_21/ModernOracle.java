package minebiomes.oracle;
import java.lang.reflect.*;
import java.nio.file.*;
import java.util.*;

// No server, world save, mixin or copied Minecraft code. Reflection resolves through each
// release's own official mapping file; all generation and sampling is performed by its JAR.
public class ModernOracle {
 static Map<String,String> rows=new HashMap<>();
 static Class<?> type(String n) throws Exception {
  switch(n){case "int":return int.class;case "long":return long.class;}
  return Class.forName(rows.getOrDefault("C."+n,n),false,ModernOracle.class.getClassLoader());
 }
 static boolean has(String k){return rows.containsKey(k);}
 static Method m(String c,String n,String... p)throws Exception {
  String k="M."+c+"."+n+"("+String.join(",",p)+")";
  String o=Objects.requireNonNull(rows.get(k),k);
  Class<?>[] ps=new Class<?>[p.length];for(int i=0;i<p.length;i++)ps[i]=type(p[i]);
  Method method=type(c).getDeclaredMethod(o,ps);method.setAccessible(true);return method;
 }
 static Object f(String c,String n,Object obj)throws Exception {
  String k="F."+c+"."+n;
  Field v=type(c).getDeclaredField(Objects.requireNonNull(rows.get(k),k)); v.setAccessible(true);return v.get(obj);
 }
 static Object call(String c,String n,Object o)throws Exception{return m(c,n).invoke(o);}
 static Object lookup(Object regs,String key)throws Exception {
  return m("HolderLookup$Provider","lookupOrThrow","ResourceKey").invoke(regs,f("Registries",key,null));
 }
 public static void main(String[] argv) throws Throwable {
  for(String line:Files.readAllLines(Path.of(argv[0]))){var e=line.split("\t",2);rows.put(e[0],e[1]);}
  try{run(Path.of(argv[1]));}catch(InvocationTargetException e){throw e.getCause();}
 }
 static void run(Path points)throws Exception {
  call("SharedConstants","tryDetectVersion",null);call("Bootstrap","bootStrap",null);
  boolean r18=has("M.WorldGenSettings.makeDefaultOverworld(RegistryAccess,long)");
  boolean fromProvider=has("M.VanillaRegistries.createLookup()");
  Object regs=fromProvider?call("VanillaRegistries","createLookup",null):
       has("M.RegistryAccess.builtin()")?call("RegistryAccess","builtin",null):call("RegistryAccess","builtinCopy",null);
  Object generator=null,noise=null,settings=null,biomes=null;
  if(!r18){
   if(fromProvider){
    Object rg=lookup(regs,"WORLD_PRESET");
    Object h=m("HolderGetter","getOrThrow","ResourceKey").invoke(rg,f("WorldPresets","NORMAL",null));
    Object pre=call("Holder","value",h);
    generator=call("WorldDimensions","overworld",call("WorldPreset","createWorldDimensions",pre));
    noise=lookup(regs,"NOISE");settings=call("Holder","value",call("NoiseBasedChunkGenerator","generatorSettings",generator));
   }else {
    Object stem=m("WorldPresets","getNormalOverworld","RegistryAccess").invoke(null,regs);
    generator=call("LevelStem","generator",stem);
   }
  }
  boolean holder=has("M.Holder.unwrapKey()");
  if(!holder)biomes=m("RegistryAccess","registryOrThrow","ResourceKey").invoke(regs,f("Registry","BIOME_REGISTRY",null));
  long previous=0;Object bm=null;ThreadLocal<?> cursor=null;
  Method blockMethod=m("BiomeManager","getBiome","BlockPos");
  var blockCtor=type("BlockPos").getConstructor(int.class,int.class,int.class);
  var bmCtor=type("BiomeManager").getConstructor(type("BiomeManager$NoiseBiomeSource"),long.class);
  for(String line:Files.readAllLines(points)){
   String[] a=line.split(" ");long seed=Long.parseLong(a[0]);int x=Integer.parseInt(a[1]),y=Integer.parseInt(a[2]),z=Integer.parseInt(a[3]);
   if(bm==null||seed!=previous){
    previous=seed; Object sampler;
    if(r18){
     generator=m("WorldGenSettings","makeDefaultOverworld","RegistryAccess","long").invoke(null,regs,seed);
     sampler=call("NoiseBasedChunkGenerator","climateSampler",generator);
    }else{
     Object state=fromProvider?m("RandomState","create","NoiseGeneratorSettings","HolderGetter","long").invoke(null,settings,noise,seed):
      m("RandomState","create","RegistryAccess","ResourceKey","long").invoke(null,regs,f("NoiseGeneratorSettings","OVERWORLD",null),seed);
     sampler=call("RandomState","sampler",state);
    }
    Object src=call("ChunkGenerator","getBiomeSource",generator);
    Object params=has("M.MultiNoiseBiomeSource.parameters()")?call("MultiNoiseBiomeSource","parameters",src):f("MultiNoiseBiomeSource","parameters",src);
    Object tree=f("Climate$ParameterList","index",params);
    cursor=(ThreadLocal<?>)f("Climate$RTree","lastResult",tree);
    Method sample=m("MultiNoiseBiomeSource","getNoiseBiome","int","int","int","Climate$Sampler");
    Object proxy=Proxy.newProxyInstance(ModernOracle.class.getClassLoader(),new Class<?>[]{type("BiomeManager$NoiseBiomeSource")},
      (p,m,args)->{
        if(Boolean.getBoolean("minebiomes.traceQuart")) System.out.printf("MB_QUART %s %s%n",Arrays.toString(args),
                m("Climate$Sampler","sample","int","int","int").invoke(sampler,args));
        return sample.invoke(src,args[0],args[1],args[2],sampler);
      });
    bm=bmCtor.newInstance(proxy,m("BiomeManager","obfuscateSeed","long").invoke(null,seed));
   }
   cursor.remove(); // reset incumbent; each point is an independent cold lookup
   Object got=blockMethod.invoke(bm,blockCtor.newInstance(x,y,z));String id;
   if(holder){
    Object key=((Optional<?>)call("Holder","unwrapKey",got)).orElseThrow();
    id=call("ResourceKey",has("M.ResourceKey.location()")?"location":"identifier",key).toString();
   }else id=m("Registry","getKey","java.lang.Object").invoke(biomes,got).toString();
   System.out.printf("MB_POINT %s %s%n",line,id);
  }
  System.exit(0);
 }
}
