// Lee "id hex veredicto(OK|EXC) [texto]" y pasa cada paquete por las clases de Minecraft 1.7.10. dir S = del servidor, C = del cliente.
// Mira que Java acepte y rechace lo mismo que nosotros, y que lo aceptado se vuelva a escribir con los mismos bytes.
import java.io.*; import java.util.*; import net.minecraft.network.*; import net.minecraft.init.*; import io.netty.buffer.*;
public class Comprueba {
 static byte[] hex(String h) { if (h.equals("-")) return new byte[0]; byte[] b = new byte[h.length()/2]; for (int i=0;i<b.length;i++) b[i]=(byte)Integer.parseInt(h.substring(2*i,2*i+2),16); return b; }
 static String hex(byte[] b, int n) { StringBuilder s=new StringBuilder(); for (int i=0;i<n&&i<400;i++) s.append(String.format("%02x",b[i])); return s.toString(); }
 public static void main(String[] a) throws Exception { Bootstrap.register(); PrintStream o=System.out; Map<String,int[]> m=new TreeMap<>(); int malV=0, malB=0, n=0; Map<String,Integer> vistos=new HashMap<>(), motivos=new TreeMap<>();
  BufferedReader r=new BufferedReader(new FileReader(a[1])); String l; com.google.common.collect.BiMap mapa = a[0].equals("S") ? EnumConnectionState.PLAY.func_150755_b() : EnumConnectionState.PLAY.func_150753_a();
  while ((l=r.readLine())!=null) { String[] p=l.split(" ",4); int id=Integer.parseInt(p[0]); byte[] b=hex(p[1]); String e=null, otro=null; net.minecraft.network.Packet q=null; n++;
   try { q=net.minecraft.network.Packet.generatePacket(mapa,id); if (q==null) throw new IOException("Bad packet id"); PacketBuffer pb=new PacketBuffer(Unpooled.wrappedBuffer(b)); q.readPacketData(pb); if (pb.readableBytes()>0) throw new IOException("sobran "+pb.readableBytes());
   } catch (Throwable t) { e=t.toString(); }
   String k=String.format("%02x",id); int[] c=m.computeIfAbsent(k,z->new int[4]); boolean ok=e==null, nos=p[2].equals("OK"); c[ok?0:1]++;
   if (ok!=nos) { c[2]++; malV++; String mot=(ok?"solo nosotros rechaza "+k+": "+(p.length>3?p[3]:""):"solo Java rechaza "+k+": "+e).replaceAll("[0-9a-f]{3,}.*",""); motivos.merge(mot.length()>90?mot.substring(0,90):mot,1,Integer::sum); if (vistos.merge("V"+k+ok,1,Integer::sum)<=1) o.println("VEREDICTO "+k+" java="+(ok?"OK":e)+" nosotros="+p[2]+" "+(p.length>3?p[3]:"")+" "+hex(b,b.length)); }
   if (ok) { try { PacketBuffer w=new PacketBuffer(Unpooled.buffer()); q.writePacketData(w); byte[] x=new byte[w.readableBytes()]; w.readBytes(x); if (!Arrays.equals(x,b)) { c[3]++; malB++; if (vistos.merge("B"+k,1,Integer::sum)<=2) o.println("BYTES "+k+"\n  nuestro "+hex(b,b.length)+"\n  java    "+hex(x,x.length)); } } catch (Throwable t) { if (vistos.merge("W"+k,1,Integer::sum)<=1) o.println("ESCRIBIR "+k+" "+t); } } }
  for (Map.Entry<String,int[]> x: m.entrySet()) o.println(x.getKey()+": acepta "+x.getValue()[0]+", rechaza "+x.getValue()[1]+", veredicto distinto "+x.getValue()[2]+", bytes distintos "+x.getValue()[3]);
  for (Map.Entry<String,Integer> x: motivos.entrySet()) o.println(x.getValue()+" "+x.getKey());
  o.println("TOTAL "+n+" paquetes; veredicto distinto "+malV+", bytes distintos "+malB); System.exit(0); } }
