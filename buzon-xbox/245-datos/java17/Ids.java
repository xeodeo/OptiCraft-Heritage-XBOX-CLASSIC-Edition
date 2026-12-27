import net.minecraft.init.*; import net.minecraft.item.*;
public class Ids { public static void main(String[] a) { Bootstrap.register(); StringBuilder s=new StringBuilder(); int i0=-1; for(int i=0;i<=2400;i++){ boolean e=Item.getItemById(i)!=null; if(e&&i0<0)i0=i; if(!e&&i0>=0){ s.append(i0==i-1?""+i0:i0+"-"+(i-1)).append(' '); i0=-1; } } System.out.println(s);
 s.setLength(0); for(Object o: Item.itemRegistry){ Item it=(Item)o; if(it.isDamageable()||it.getShareTag()) ; else s.append(Item.getIdFromItem(it)).append(' ');} System.out.println("sin NBT en el cable: "+s); } }
