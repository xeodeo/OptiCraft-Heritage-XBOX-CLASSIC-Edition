# 241 Shader para la 1.7.10 (Xbox) - 26-12-2026

Pedido: shader completo (luz lo primero; viento, olas, color, niebla, brillo; sombras como opción) y que ayude la GPU.
Árbol: wt-1710-shader, rama port1710-shader. Compilar: compilar/bx1710-shader.ps1. Apagado por defecto (Opciones > Detalles > Shaders).

Referencias en `shaders-ref/` (Modrinth, sha1 comprobado). NO subir la carpeta al repo.
- MakeUp Ultra Fast 9.6b: LGPL-3.0. Base de la luz; citar al autor.
- Complementary, BSL, Sildur's, Super Duper Vanilla: mirar todos para el aspecto y las técnicas (pedido del usuario); el código se escribe propio.
Son GLSL moderno: ninguno corre tal cual en la NV2A, hay que rehacer cada efecto.

Fases
1. Luz (ShaderLight.*): escrita, SIN COMPILAR NI VER. Va en el lightmap 16x16, sin dibujos ni texturas extra.
2. Viento y olas: vertex shader. Falta saber qué vértices son hojas/pasto/agua (hoy el vértice no lo dice).
3. Color, niebla y brillo: sobre XboxPostFx (register combiners).
4. Sombras: dibujan el mundo dos veces; medir antes en consola.

Medir en la CONSOLA (xemu no vale para fps de GPU). No está medido cuánto margen le queda a la GPU.

Generación 1.7.10: el usuario exige terreno idéntico, ni un 0,1 % de cambio. Todo cambio se acepta solo con volcado de
bloques + metadatos igual byte a byte antes/después y contra el jar, en todas las zonas del 227.

## Aparte: "nextInt bound=0" en consola 1.7.10 (26-12)
Ráfagas de 8, 8 y 5, siempre pegadas a un genPop (decoración en el hilo principal). Decorate1710.cpp usa
nextInt(heightAt(x,z)*2): si la altura es 0 sale ese error. En Java una columna normal nunca tiene altura 0.
Además nextInt(0) devuelve 0 SIN gastar número: desde ahí toda la decoración de ese chunk se desvía de Java.
World::getHeightValue da 0 si el chunk no está cargado. Sospecha sin probar: al decorar falta uno de los 4 chunks o su
heightMap está a cero. Descartado: borde de mundo limitado (el jugador siguió hasta x=-664).
Siguiente: registrar x,z, chunk que se decora y si existe cada uno de los 4 en el momento del error.
