#!/usr/bin/env python3
import os, sys
root = sys.argv[1]
plat = sys.argv[2]
out = []
def add(d):
    pdir = os.path.join(root, d)
    if not os.path.isdir(pdir):
        return
    for n in sorted(os.listdir(pdir)):
        p = os.path.join(d, n).replace('\\','/')
        if n.endswith('.c'):
            out.append(p)
for d in ["src","src/atomic","src/audio","src/audio/disk","src/audio/dummy",
  "src/cpuinfo","src/dynapi","src/events","src/file","src/haptic",
  "src/hidapi","src/joystick","src/joystick/hidapi","src/joystick/virtual",
  "src/libm","src/loadso","src/locale","src/misc","src/power","src/render",
  "src/render/software","src/sensor","src/sensor/dummy","src/stdlib",
  "src/thread","src/timer","src/video","src/video/dummy","src/video/yuv2rgb"]:
    add(d)
if plat == 'linux':
    for d in ["src/audio/alsa","src/audio/pulseaudio","src/audio/dsp",
      "src/core/unix","src/filesystem/unix","src/haptic/dummy",
      "src/joystick/dummy","src/locale/unix","src/misc/unix","src/power/linux",
      "src/thread/pthread","src/timer/unix","src/video/x11"]:
        add(d)
    for n in ["src/core/linux/SDL_threadprio.c"]:
        if os.path.exists(os.path.join(root,n)): out.append(n)
    for n in ["src/loadso/dlopen/SDL_sysloadso.c"]:
        if os.path.exists(os.path.join(root,n)): out.append(n)
elif plat == 'windows':
    for d in ["src/audio/directsound","src/audio/wasapi","src/audio/winmm",
      "src/core/windows","src/filesystem/windows","src/haptic/windows",
      "src/hidapi/windows","src/joystick/windows","src/loadso/windows",
      "src/locale/windows","src/misc/windows","src/power/windows",
      "src/render/direct3d","src/render/direct3d11","src/render/opengl",
      "src/render/opengles2","src/sensor/windows","src/thread/windows",
      "src/timer/windows","src/video/windows"]:
        add(d)
elif plat == 'darwin':
    for d in ["src/audio/coreaudio","src/file/cocoa","src/filesystem/cocoa",
      "src/haptic/darwin","src/joystick/darwin","src/locale/macosx",
      "src/misc/macosx","src/power/macosx","src/render/metal","src/render/opengl",
      "src/sensor/coremotion","src/thread/pthread","src/timer/unix","src/video/cocoa"]:
        add(d)
    for n in ["src/loadso/dlopen/SDL_sysloadso.c"]:
        if os.path.exists(os.path.join(root,n)): out.append(n)
# dedupe keep order
seen=set(); res=[]
for p in out:
    if p not in seen:
        seen.add(p); res.append(p)
print('\n'.join(res))
