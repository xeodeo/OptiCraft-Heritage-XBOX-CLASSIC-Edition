; Terrain with moving leaves, plants and water (Shaders option). Same result as the fixed
; pipeline for a vertex whose tag is 0, plus the lightmap coordinate straight through.
;   v0 position (short3, 1/1024 block)  v1 colour (alpha = 255 - tag)  v2 lightmap  v3 uv
;   c0-c3 clip matrix rows    c4 (1/1024, 1, 255, 0.5)    c5, c6 the two waves (turns per block, time)
;   c7 (2, -1, 4, 1)          c8, c9 direction of each wave          c10 + tag  amplitude, w = shine
;   c16 camera in section space   c17 reflected sky colour   c18 direction to the sun or moon
;   c19 its colour                c20 (ripple tilt, 1, 0, 2) c21 (1, 0, 0, shine power)
xvs.1.1
mul r0, v0, c4.xxxy
dp4 r1.x, r0, c5
dp4 r1.y, r0, c6
expp r2.y, r1.x
expp r3.y, r1.y
mov r2.x, r3.y
; frac 0..1 -> -1..1, then 4 y (1 - |y|): a sine near enough, without a table
mad r2.xy, r2, c7.x, c7.y
max r3.xy, r2, -r2
add r3.xy, c7.w, -r3
mul r2.xy, r2, r3
mul r2.xy, r2, c7.z
add r4.x, c4.y, -v1.w
mad r4.x, r4.x, c4.z, c4.w
mov a0.x, r4.x
mul r5.xyz, r2.y, c8
mad r5.xyz, r2.x, c9, r5
mad r0.xyz, r5, c[a0.x + 10], r0
dp4 oPos.x, r0, c0
dp4 oPos.y, r0, c1
dp4 oPos.z, r0, c2
dp4 oPos.w, r0, c3
; clip w is the eye distance here, which is what the fixed pipeline hands to the fog table
dp4 oFog.x, r0, c3
mov oD0.xyz, v1
mov oD0.w, c4.y
; Water: sky reflection growing towards grazing angles, plus the sun's glint, added after the
; texture. Scaled by sky light so cave water does not reflect a sky.
add r6.xyz, c16, -r0
dp3 r6.w, r6, r6
rsq r6.w, r6.w
mul r6.xyz, r6, r6.w
mad r7.xyz, r5, c20.xzx, c20.zyz
max r8.x, r6.y, c20.z
add r8.x, c20.y, -r8.x
mul r8.x, r8.x, r8.x
mul r8.x, r8.x, r8.x
add r10.xyz, r6, c18
dp3 r10.w, r10, r10
rsq r10.w, r10.w
mul r10.xyz, r10, r10.w
mov r11, c21
dp3 r11.y, r7, r10
lit r11, r11
mov r9, c[a0.x + 10]
sge r9.x, r6.y, c20.z
mul r9.w, r9.w, r9.x
mul r9.w, r9.w, v2.y
mul r8.xyz, r8.x, c17
mad r8.xyz, r11.z, c19, r8
mul oD1.xyz, r8, r9.w
mov oT0.xy, v3
mov oT1.xy, v2
