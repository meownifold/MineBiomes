import java.io.*;
import java.lang.reflect.*;
import java.util.*;

/**
 * Oracle for unmodified Mojang server JARs, Java Edition 1.13--1.17.
 * Calls the default Overworld layer factory. No server, world file or network.
 * Input: seed scale x y z (scale 4: quart x/z, scale 1: block x/y/z).
 */
public class LateBiomeProbe {
    static class Layer {
        Object receiver; Method sample, make; Constructor<?> rectangle;
        Layer(Object layer) throws Exception {
            // 1.13: vanilla builds the requested rectangle, then reads local
            // indices from the resulting area. Avoid per-patch Biome registry IDs.
            for(Field f:layer.getClass().getDeclaredFields()){
                if(Modifier.isStatic(f.getModifiers()) || !f.getType().isInterface())continue;
                for(Method m:f.getType().getDeclaredMethods()){
                    if(!m.getName().equals("make") || m.getParameterTypes().length!=1)continue;
                    rectangle=m.getParameterTypes()[0].getDeclaredConstructor(int.class,int.class,int.class,int.class);
                    rectangle.setAccessible(true); f.setAccessible(true); receiver=f.get(layer);
                    make=m; make.setAccessible(true);
                    for(Method g:m.getReturnType().getDeclaredMethods()){
                        if(g.getReturnType()==int.class && Arrays.equals(g.getParameterTypes(),new Class[]{int.class,int.class})){
                            sample=g; sample.setAccessible(true);return;
                        }
                    }
                }
            }
            // 1.14+: default Layer owns a LazyArea with one (int,int)->int getter.
            for(Field f:layer.getClass().getDeclaredFields()){
                if(Modifier.isStatic(f.getModifiers())) continue;
                f.setAccessible(true); Object area=f.get(layer);
                for(Method m:area.getClass().getDeclaredMethods()){
                    if(m.getReturnType()==int.class && Arrays.equals(m.getParameterTypes(),new Class[]{int.class,int.class})){
                        receiver=area;sample=m;m.setAccessible(true);return;
                    }
                }
            }
            throw new IllegalArgumentException("Missing sample method for "+layer.getClass());
        }
        int read(int x,int z)throws Exception {
            if(rectangle==null)return (Integer)sample.invoke(receiver,x,z);
            Object area=make.invoke(receiver,rectangle.newInstance(x,z,1,1));
            return (Integer)sample.invoke(area,0,0);
        }
    }
    static Method factory;
    static Object[] argsFor(long seed) throws Exception {
        Class<?>[] p=factory.getParameterTypes();
        if(p.length==4)return new Object[]{seed,false,4,4};
        Constructor<?> c=p[2].getDeclaredConstructor(); c.setAccessible(true);
        // NORMAL level type; constructor supplies vanilla biome/river settings.
        return new Object[]{seed,p[1].getField("b").get(null),c.newInstance()};
    }
    static Method seedHash,zoom;static Object zoomInstance,source;
    static int[] sampled;
    public static void main(String[] args)throws Exception {
        PrintStream result=System.out;
        if(!args[3].equals("-")) Class.forName(args[3]).getDeclaredMethod(args[4]).invoke(null);
        Class.forName(args[1]).getDeclaredMethod(args[2]).invoke(null);
        for(Method m:Class.forName(args[0]).getDeclaredMethods()){
            Class<?>[] p=m.getParameterTypes();
            if(Modifier.isStatic(m.getModifiers()) && p.length>=3 && p[0]==long.class &&
               ((p.length==4 && p[1]==boolean.class && p[2]==int.class && p[3]==int.class) ||
                (p.length==3 && !p[1].isPrimitive() && !p[2].isPrimitive()))){
                if(factory!=null)throw new IllegalArgumentException("Ambiguous factory");
                m.setAccessible(true);factory=m;
            }
        }
        if(factory==null)throw new IllegalArgumentException("No factory");
        if(!args[5].equals("-")){
            seedHash=Class.forName(args[6]).getDeclaredMethod(args[7],long.class);
            seedHash.setAccessible(true);
            Class<?> type=Class.forName(args[5]); zoomInstance=type.getEnumConstants()[0];
            for(Method m:type.getDeclaredMethods()){
                Class<?>[] p=m.getParameterTypes();
                if(p.length==5 && p[0]==long.class && p[4].isInterface()){
                    zoom=m; zoom.setAccessible(true);
                    // Vanilla's zoomer picks the winning quart. Record that
                    // callback and sample its coordinates in vanilla's layer.
                    source=Proxy.newProxyInstance(type.getClassLoader(),new Class[]{p[4]}, (obj,method,a)->{
                        if(a==null || a.length!=3 || sampled!=null)throw new AssertionError("Unexpected zoom callback");
                        sampled=new int[]{(Integer)a[0],(Integer)a[2]};return null;
                    });
                }
            }
            if(zoom==null)throw new IllegalStateException("Missing biome zoomer");
        }
        BufferedReader in=new BufferedReader(new InputStreamReader(System.in));
        String line; Long previous=null; Layer quart=null,block=null; long hashed=0;
        while((line=in.readLine())!=null){
            String[] v=line.split(" "); long seed=Long.parseLong(v[0]);int scale=Integer.parseInt(v[1]);
            if(previous==null || previous!=seed) {
                previous=seed;Object layers=factory.invoke(null,argsFor(seed));
                quart=new Layer(layers.getClass().isArray()? Array.get(layers,0):layers);
                if(layers.getClass().isArray())block=new Layer(Array.get(layers,1));
                if(seedHash!=null)hashed=(Long)seedHash.invoke(null,seed);
            }
            int x=Integer.parseInt(v[2]),y=Integer.parseInt(v[3]),z=Integer.parseInt(v[4]);
            if(scale==4)result.println("MB "+quart.read(x,z));
            else if(scale==1 && block!=null)result.println("MB "+block.read(x,z));
            else if(scale==1 && zoom!=null){
                sampled=null;zoom.invoke(zoomInstance,hashed,x,y,z,source);
                if(sampled==null)throw new AssertionError("Uncalled noise source");
                result.println("MB "+quart.read(sampled[0],sampled[1]));
            }else throw new IllegalArgumentException("Unsupported scale "+scale);
        }
    }
}
