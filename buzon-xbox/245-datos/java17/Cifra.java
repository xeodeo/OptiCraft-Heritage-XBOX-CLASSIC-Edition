// Cifra puerto puertoServidor: hace de servidor 1.7.10 en modo online (con las clases de Minecraft: CryptManager y sus
// cifrados AES/CFB8) y reenvia en claro al servidor de verdad en modo offline. Un cliente y sale.
import java.io.*; import java.math.BigInteger; import java.net.*; import java.security.*; import java.util.*;
import javax.crypto.Cipher; import javax.crypto.SecretKey; import net.minecraft.util.CryptManager;
public class Cifra {
 static int vi(InputStream i) throws IOException { int r=0,n=0,b; do { b=i.read(); if(b<0) throw new EOFException(); r|=(b&127)<<n; n+=7; } while((b&128)!=0); return r; }
 static byte[] trama(InputStream i) throws IOException { byte[] b=new byte[vi(i)]; new DataInputStream(i).readFully(b); return b; }
 static void vo(OutputStream o,int v) throws IOException { while((v&~127)!=0){ o.write(v&127|128); v>>>=7; } o.write(v); }
 static void pon(OutputStream o,byte[] b) throws IOException { ByteArrayOutputStream t=new ByteArrayOutputStream(); vo(t,b.length); t.write(b); o.write(t.toByteArray()); o.flush(); }
 static long[] n=new long[2];
 static Thread tubo(InputStream i,OutputStream o,Cipher c,int k,Socket a,Socket b){ Thread t=new Thread(()->{ byte[] m=new byte[8192]; Random z=new Random(k); try{ int r; while((r=i.read(m,0,1+z.nextInt(m.length)))>0){ n[k]+=r; o.write(c.update(m,0,r)); o.flush(); } }catch(IOException e){} try{a.close();b.close();}catch(IOException e){} }); t.start(); return t; }
 public static void main(String[] a) throws Exception {
  ServerSocket ss=new ServerSocket(Integer.parseInt(a[0])); System.out.println("LISTO"); Socket c=ss.accept(); InputStream i=c.getInputStream(); OutputStream o=c.getOutputStream();
  byte[] mano=trama(i), entra=trama(i); KeyPair kp=CryptManager.generateKeyPair(); byte[] ficha=new byte[4]; new Random().nextBytes(ficha);
  ByteArrayOutputStream b=new ByteArrayOutputStream(); DataOutputStream d=new DataOutputStream(b); byte[] der=kp.getPublic().getEncoded();
  d.write(1); d.write(0); d.writeShort(der.length); d.write(der); d.writeShort(4); d.write(ficha); pon(o,b.toByteArray());
  DataInputStream r=new DataInputStream(new ByteArrayInputStream(trama(i))); int id=r.read(); byte[] s=new byte[r.readShort()]; r.readFully(s); byte[] f=new byte[r.readShort()]; r.readFully(f);
  SecretKey k=CryptManager.decryptSharedKey(kp.getPrivate(),s); System.out.println("respuesta id "+id+", ficha "+(Arrays.equals(ficha,CryptManager.decryptData(kp.getPrivate(),f))?"BIEN":"MAL")+", clave de "+k.getEncoded().length+" bytes, sobran "+r.available());
  System.out.println("HASH "+new BigInteger(CryptManager.getServerIdHash("",kp.getPublic(),k)).toString(16));
  Socket v=new Socket("127.0.0.1",Integer.parseInt(a[1])); pon(v.getOutputStream(),mano); pon(v.getOutputStream(),entra);
  Thread x=tubo(i,v.getOutputStream(),CryptManager.func_151229_a(2,k),0,c,v), y=tubo(v.getInputStream(),o,CryptManager.func_151229_a(1,k),1,c,v); x.join(); y.join(); System.out.println("cifrados: del cliente "+n[0]+", al cliente "+n[1]+" bytes");
 } }
