import java.io.*;
import java.lang.reflect.*;
import java.util.*;

/**
 * Runs Mojang's real two-dimensional GenLayer chain for the normal Overworld.
 * All game classes are supplied at run time by the user's unmodified server JAR.
 * TSV input: signed Java seed, block x/z of tile's NW corner, width, height.
 */
public final class LegacyEarly {
    public static void main(String[] args) throws Exception {
        String in=args[0], out=args[1];
        if (!args[5].equals("-")) Class.forName(args[5]).getDeclaredMethod(args[6]).invoke(null);
        Class<?> layer = Class.forName(args[2]);
        Method factory=null;
        for (Method m : layer.getDeclaredMethods()) {
            Class<?>[] p=m.getParameterTypes();
            if (m.getName().equals(args[3]) && Modifier.isStatic(m.getModifiers()) && p.length>=2
                    && p[0]==long.class && m.getReturnType().isArray() && m.getReturnType().getComponentType()==layer
                    && (factory==null || p.length<factory.getParameterCount())) factory=m;
        }
        if (factory==null) throw new IllegalStateException("GenLayer factory not found");
        Class<?> wt=factory.getParameterTypes()[1];
        Object normal=null;
        for (Field f : wt.getDeclaredFields()) {
            if (f.getType()!=wt || !Modifier.isStatic(f.getModifiers())) continue;
            f.setAccessible(true); Object val=f.get(null);
            for (Method m : wt.getDeclaredMethods()) {
                if (val==null || Modifier.isStatic(m.getModifiers()) || m.getParameterCount()!=0 || m.getReturnType()!=String.class) continue;
                m.setAccessible(true);
                if ("default".equals(m.invoke(val))) normal=val;
            }
        }
        if (normal==null) throw new IllegalStateException("DEFAULT world type not found");
        Method get=layer.getDeclaredMethod(args[4],int.class,int.class,int.class,int.class);
        Method clear=args[7].equals("-") ? null : Class.forName(args[7]).getDeclaredMethod(args[8]);
        try (BufferedReader r=new BufferedReader(new FileReader(in)); PrintWriter w=new PrintWriter(new BufferedWriter(new FileWriter(out)))) {
            String line; Long last=null; Object finalLayer=null;
            while ((line=r.readLine())!=null) {
                String[] t=line.split("\t"); long seed=Long.parseLong(t[0]);
                int x=Integer.parseInt(t[1]),z=Integer.parseInt(t[2]),sx=Integer.parseInt(t[3]),sz=Integer.parseInt(t[4]);
                if (last==null || last.longValue()!=seed) {
                    Object[] a=new Object[factory.getParameterCount()]; a[0]=seed; a[1]=normal;
                    for (int i=2;i<a.length;i++) a[i]=factory.getParameterTypes()[i]==String.class ? "" : null;
                    // Index 1 is the final Voronoi layer at *block* scale, not the 1:4 parent.
                    finalLayer=((Object[])factory.invoke(null,a))[1]; last=seed;
                }
                if (clear!=null) clear.invoke(null);
                int[] b=(int[])get.invoke(finalLayer,x,z,sx,sz);
                for (int i=0;i<sx*sz;i++) w.println(b[i]);
            }
            if (w.checkError()) throw new IOException("Could not write result");
        }
    }
}
