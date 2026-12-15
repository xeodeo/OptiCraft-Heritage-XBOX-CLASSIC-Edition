# Encargo 187 (agy) — Auditoría 1.5.2: qué difiere de Java (antes de saltar a 1.6.4)

## Para qué
El usuario quiere saber si la 1.5.2 está al 100 % frente a Java 1.5.2 para pasar a la 1.6.4. Necesitamos una lista
FIABLE de lo que falta o se comporta distinto. NO implementes nada en este encargo: solo audita y escribe el informe.

## Tu árbol
- `wt-agy-escudo`, rama `agy-auditoria-152` (contiene todo lo actual, incluido el portal). Solo lectura (no hace falta compilar).
- Fuente Java: `C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\mcp-diff\src152` (1464 clases).
- Nuestro código: `src\net\minecraft\src` (+ `src\mods`, `src\client`).

## Lo ya sabido (no lo repitas como hallazgo)
- 384 clases Java sin fichero del mismo nombre. Son a propósito: servidor dedicado, Realms (Mco*), demo, snooper,
  LAN, cripto, Rcon, Ban*. Comandos están en `commands/`, dispensador en `BlockDispenser.cpp`, pestañas del creativo
  en otro sitio. Solo una dimensión cargada a la vez (diseño).
- Faltas conocidas: Wither con tirones, opción "Legacy Creative" sin efecto.

## Qué auditar (por este orden, prioriza lo jugable)
1. Bloques: cada Block*.java de 1.5.2 (comparador, tolva, soltador, sensor de luz, bloque de redstone, cuarzo, raíles
   activadores, placas de peso, cofre trampa, yunque, faro, calaveras, macetas, etc.): ¿existe, se puede craftear,
   comportamiento (onBlockActivated, updateTick, redstone, drops)?
2. Ítems y recetas: CraftingManager/FurnaceRecipes/RecipesXxx de Java vs los nuestros: recetas que faltan o difieren.
3. Mobs y su IA: cada Entity*.java vivo (bruja, wither, murciélago, gólem, aldeano...): IA, drops, sonidos, spawn por bioma.
4. Generación: estructuras (templo del desierto/jungla, cabaña de bruja, fortalezas, minas, aldeas): ¿salen? cofres con su botín.
5. Mecánicas: encantamientos (todos, en mesa y yunque), pociones (todas, efectos), logros, comandos de 1.5.2,
   scoreboard, gamerules, hambre/XP, redstone (comparador resta/compara, actualizaciones de tolva).
6. Interfaz: pantallas de 1.5.2 (yunque, faro, tolva, soltador, libro…).
Para cada hallazgo: qué es, fichero Java:línea, nuestro fichero:línea (o "no existe"), gravedad (rompe / visible / menor).

## Método
- No te fíes de nombres: abre ambos lados. Para recetas y drops compara tablas, no solo que exista la clase.
- Si algo ya está marcado como probado por el usuario en `buzon-xbox\estado\*.json` (estado probado), no lo
  vuelvas a listar salvo que el código muestre una diferencia clara.

## Informe y señal
- `buzon-xbox\187-INFORME-auditoria-152.md`: resumen arriba (N faltas graves / visibles / menores) y luego la lista
  por secciones. Al final, tu recomendación: ¿se puede saltar a 1.6.4 ya o qué arreglar antes?
- Al acabar escribe en tu terminal: AUDITORIA 152 LISTA

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece con la marca de preguntas (PREGUNTA y AGY unidas por un guion, y dos puntos), y espera.
