// Writes the 1.16.5 Mth.SIN table ((float)Math.sin(i * PI * 2 / 65536)) for "dump_cpp sincheck".
import java.io.*;
public class SinDump { public static void main(String[] a) throws Exception {
  DataOutputStream o = new DataOutputStream(new FileOutputStream(a[0]));
  int diffStrict=0;
  for (int i=0;i<65536;i++){ 
    // compute from index directly
    float v=(float)Math.sin((double)i*Math.PI*2.0/65536.0); float s=(float)StrictMath.sin((double)i*Math.PI*2.0/65536.0);
    if (v!=s) diffStrict++;
    o.writeInt(Integer.reverseBytes(Float.floatToIntBits(v))); }
  o.close(); System.out.println("Math vs StrictMath float diffs: "+diffStrict);
}}
