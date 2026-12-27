# Graba la ventana de xemu con PrintWindow (funciona aunque este tapada por otras ventanas)
# y manda los fotogramas crudos a ffmpeg. Uso: grabar-xemu.ps1 -Out clip.mp4 -Seconds 15
param([string]$Out, [int]$XPid, [int]$Seconds = 15, [int]$Fps = 30)
$ff = "C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\video-tiktok\node_modules\ffmpeg-static\ffmpeg.exe"
Add-Type -ReferencedAssemblies System.Drawing @"
using System; using System.Drawing; using System.Drawing.Imaging; using System.Runtime.InteropServices; using System.Diagnostics; using System.IO;
public class XRec {
  public delegate bool EnumProc(IntPtr h, IntPtr p);
  [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc cb, IntPtr p);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] static extern bool IsIconic(IntPtr h);
  [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr h, int c);
  [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int cx, int cy, uint f);
  [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint f);
  public struct RECT { public int L,T,R,B; }
  public static IntPtr Find(uint pid){ IntPtr best=IntPtr.Zero; int ba=-1; EnumWindows((h,p)=>{uint wp; GetWindowThreadProcessId(h,out wp); if(wp==pid&&IsWindowVisible(h)){RECT r; GetClientRect(h,out r); int a=(r.R-r.L)*(r.B-r.T); if(a>ba){ba=a;best=h;}} return true;},IntPtr.Zero); return best; }
  public static string Run(uint pid, string ff, string outp, int secs, int fps){
    IntPtr h = Find(pid);
    if (IsIconic(h)) { ShowWindow(h, 4); SetWindowPos(h, (IntPtr)1, 0,0,0,0, 0x13); System.Threading.Thread.Sleep(800); }
    RECT r; GetClientRect(h, out r); int w=(r.R-r.L)&~1, hh=(r.B-r.T)&~1;
    var psi = new ProcessStartInfo(ff, "-y -loglevel error -f rawvideo -pix_fmt bgra -s "+w+"x"+hh+" -framerate "+fps+" -i - -c:v libx264 -preset veryfast -crf 16 -pix_fmt yuv420p \""+outp+"\"");
    psi.UseShellExecute=false; psi.RedirectStandardInput=true; psi.CreateNoWindow=true;
    var p = Process.Start(psi); var s = p.StandardInput.BaseStream;
    var bmp = new Bitmap(r.R-r.L, r.B-r.T, PixelFormat.Format32bppArgb); var g = Graphics.FromImage(bmp);
    byte[] buf = new byte[w*hh*4]; int frames = secs*fps; var sw = Stopwatch.StartNew(); int lost=0, mini=0;
    int written = 0;
    while (written < frames){
      if (IsIconic(h)) { mini++; ShowWindow(h, 4); SetWindowPos(h, (IntPtr)1, 0,0,0,0, 0x13); }
      IntPtr dc = g.GetHdc(); PrintWindow(h, dc, 3); g.ReleaseHdc(dc);
      var bd = bmp.LockBits(new Rectangle(0,0,w,hh), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
      for (int y=0;y<hh;y++) Marshal.Copy(bd.Scan0 + y*bd.Stride, buf, y*w*4, w*4);
      bmp.UnlockBits(bd);
      // keep real time: repeat this frame for every slot that has passed
      int target = Math.Min(frames, (int)(sw.ElapsedMilliseconds*fps/1000) + 1);
      if (target - written > 1) lost += target - written - 1;
      do { s.Write(buf,0,buf.Length); written++; } while (written < target);
      long next=(long)(written*1000.0/fps); long now = sw.ElapsedMilliseconds;
      if (now < next) System.Threading.Thread.Sleep((int)(next-now));
    }
    s.Close(); p.WaitForExit();
    return "ok "+w+"x"+hh+" frames="+frames+" late="+lost+" restored="+mini+" ms="+sw.ElapsedMilliseconds;
  }
}
"@
$p = Get-Process -Id $XPid
[XRec]::Run([uint32]$p.Id, $ff, $Out, $Seconds, $Fps)
