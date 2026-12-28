// Cliente 1.7.10 de verdad (mc1710-named.jar) obedeciendo por el chat las mismas ordenes que XboxAutotest245 ("#orden").
import java.lang.reflect.*;
import java.util.*;
import java.util.concurrent.Callable;
import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.*;
import net.minecraft.client.gui.inventory.GuiContainer;
import net.minecraft.client.gui.achievement.*;
import net.minecraft.client.settings.*;
import net.minecraft.entity.Entity;

public class Ref17 {
    static Object last; static Minecraft mc; static final List<String> pend = new ArrayList<String>();
    static Field campo(Class<?> c, String n) throws Exception { Field f = c.getDeclaredField(n); f.setAccessible(true); return f; }
    static void tecla(char c, int k) throws Exception {
        if (mc.currentScreen == null) return;
        for (Class<?> x = mc.currentScreen.getClass(); ; x = x.getSuperclass())
            try { Method m = x.getDeclaredMethod("keyTyped", char.class, int.class); m.setAccessible(true); m.invoke(mc.currentScreen, c, k); return; } catch (NoSuchMethodException e) {}
    }
    static void boton(int id) throws Exception {
        for (Object o : new ArrayList<Object>((List<?>) campo(GuiScreen.class, "buttonList").get(mc.currentScreen)))
            if (((GuiButton) o).id == id)
                for (Class<?> x = mc.currentScreen.getClass(); ; x = x.getSuperclass())
                    try { Method m = x.getDeclaredMethod("actionPerformed", GuiButton.class); m.setAccessible(true); m.invoke(mc.currentScreen, o); return; } catch (NoSuchMethodException e) {}
    }
    static KeyBinding tec(String n) {
        GameSettings g = mc.gameSettings;
        switch (n) { case "forward": return g.keyBindForward; case "back": return g.keyBindBack; case "jump": return g.keyBindJump; case "sneak": return g.keyBindSneak;
            case "attack": return g.keyBindAttack; case "use": return g.keyBindUseItem; case "drop": return g.keyBindDrop; default: return g.keyBindInventory; }
    }
    static void orden(String s) throws Exception {
        String[] a = s.split(" "); String r = s.contains(" ") ? s.substring(s.indexOf(' ') + 1) : "";
        switch (a[0]) {
        case "key": KeyBinding.setKeyBindState(tec(a[1]).getKeyCode(), a[2].equals("1")); if (a[2].equals("1")) KeyBinding.onTick(tec(a[1]).getKeyCode()); break;
        case "tap": KeyBinding.onTick(tec(a[1]).getKeyCode()); break;
        case "look": mc.thePlayer.rotationYaw = Float.parseFloat(a[1]); mc.thePlayer.rotationPitch = Float.parseFloat(a[2]); break;
        case "slot": mc.thePlayer.inventory.currentItem = Integer.parseInt(a[1]); break;
        case "chat": mc.displayGuiScreen(new GuiChat(r)); break;
        case "keys": for (char c : r.toCharArray()) tecla(c, 0); break;
        case "kc": tecla((char) 0, Integer.parseInt(a[1])); break;
        case "btn": boton(Integer.parseInt(a[1])); break;
        case "text": System.out.println("REF text=" + ((GuiTextField) campo(GuiChat.class, "inputField").get(mc.currentScreen)).getText()); break;
        case "close": if (mc.currentScreen instanceof GuiContainer) mc.thePlayer.closeScreen(); else mc.displayGuiScreen(null); break;
        case "screen": mc.displayGuiScreen(a[1].equals("stats") ? new GuiStats(null, mc.thePlayer.getStatFileWriter()) : new GuiAchievements(null, mc.thePlayer.getStatFileWriter())); break;
        case "opts": mc.gameSettings.renderDistanceChunks = Integer.parseInt(a[1]); mc.gameSettings.language = a[2]; mc.gameSettings.saveOptions(); break;
        case "mount": { Entity b = null; for (Object o : mc.theWorld.loadedEntityList) { Entity e = (Entity) o; if (e != mc.thePlayer && e.canBeCollidedWith() && (b == null || e.getDistanceSqToEntity(mc.thePlayer) < b.getDistanceSqToEntity(mc.thePlayer))) b = e; }
            System.out.println("REF mount " + b); if (b != null) mc.playerController.interactWithEntitySendPacket(mc.thePlayer, b); break; }
        case "quit": mc.theWorld.sendQuittingDisconnectingPacket(); mc.loadWorld(null); mc.displayGuiScreen(new GuiMainMenu()); break;
        }
        System.out.println("REF " + s + " pos=" + (mc.thePlayer == null ? "-" : mc.thePlayer.posX + "," + mc.thePlayer.posY + "," + mc.thePlayer.posZ + " ride=" + mc.thePlayer.ridingEntity)
            + " screen=" + (mc.currentScreen == null ? "-" : mc.currentScreen.getClass().getSimpleName()));
    }
    static void mira() throws Exception {
        if (mc.ingameGUI == null || mc.thePlayer == null) return;
        if (mc.currentScreen == null) mc.inGameHasFocus = true; // la ventana puede no tener el foco de Windows
        List<?> l = (List<?>) campo(GuiNewChat.class, "chatLines").get(mc.ingameGUI.getChatGUI());
        List<String> n = new ArrayList<String>();
        for (Object o : l) { if (o == last) break; n.add(0, ((ChatLine) o).getChatComponent().getUnformattedText()); }
        if (!l.isEmpty()) last = l.get(0);
        for (String s : n) if (s.startsWith("#")) orden(s.substring(1)); else System.out.println("REF chat " + s);
    }
    public static void main(final String[] a) throws Exception {
        Thread t = new Thread() { public void run() { try {
            while ((mc = Minecraft.getMinecraft()) == null || mc.gameSettings == null) sleep(50);
            mc.gameSettings.pauseOnLostFocus = false;
            while (true) { sleep(15); mc.addScheduledTask(new Callable<Object>() { public Object call() { try { mira(); } catch (Throwable e) { e.printStackTrace(); } return null; } }); }
        } catch (Throwable e) { e.printStackTrace(); } } };
        t.setDaemon(true); t.start();
        net.minecraft.client.main.Main.main(a);
    }
}
