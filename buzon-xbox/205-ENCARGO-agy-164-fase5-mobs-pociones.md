# 205 — 1.6.4 FASE 5: mobs, combate y pociones nuevas (agy, Claude Opus 5.5 medio)

Para qué: OptiCraft 1.6.4 en Xbox clásica (64 MB) debe comportarse como Java 1.6.4. Ya hechas: fase 1 vida float +
atributos (LEE `202-INFORME.md`), bloques (201/203), caballos parte A (204; la parte B la hace AHORA un subagente de
Claude en wt-164: NO toques EntityHorse, RenderHorse, ModelHorse, GuiIngame barra de salto, cofres de mazmorra,
SpawnerAnimals de llanuras).
Plan: `196-PLAN-1.6.4.md` punto 5 y reglas del usuario al final (sacar de NewFeatures lo que ya trae Java, textos en
TODOS los idiomas con `wt-164/scripts/port164/merge_lang_164.py` si faltan claves).

## Tu árbol
`C:\Users\xeodeo\Desktop\Minecraft en xboox clasico\wt-agy-164`, rama `agy-164-atributos` (ya está en port164 =
f064350e). Ahí y solo ahí. No toques wt-164, wt-xbox-igualada, wt-opti30, wt-agy-escudo.

## Qué hacer (como Java 1.6.4: `mcp-diff\src164`, comparar con `mcp-diff\src152`; C++ de referencia `lce-tu19`)
1. Zombis: refuerzos (atributo zombie.spawnReinforcements), bebés y aldeanos zombi en grupo (EntityZombieGroupData),
   probabilidad de recoger objetos, curación de aldeano zombi como 1.6.4.
2. Arañas: efectos en difícil (SpiderEffectsGroupData: velocidad, fuerza, regeneración, invisibilidad) y jinete
   esqueleto.
3. Bruja, esqueletos, Wither y dragón: lo que cambie en 1.6.4 (atributos, IA, botín).
4. Pociones nuevas: Absorción (22) y Mejora de salud (21) con su efecto en la vida máxima/absorción (fase 1 ya guarda
   AbsorptionAmount), manzana dorada encantada da Absorción como 1.6.4. Corazones amarillos de absorción en el HUD
   en LAS DOS interfaces (Java GuiIngame y Legacy): SOLO la parte de corazones, no la barra de salto del caballo.
   Iconos de poción y nombres en todos los idiomas.
5. Aldeanos: cambios de 1.6.4 en comercio/IA si los hay.
6. Si NewFeatures o los mobs 1.16.5 duplican algo de esto, que gane lo de Java 1.6.4 sin romper mundos (ver cómo se
   hizo en 61096d8e).

## Reglas
- Compilar SOLO con el candado `buzon-xbox\BUILD.lock` (esperar si existe, crearlo, borrarlo al acabar). Script:
  copia `C:\Users\xeodeo\AppData\Local\Temp\claude\s\931063037882\scratchpad\bx164.ps1` y cámbialo para que use
  wt-agy-164 y NO copie al ClassicXboxLoader. Presets xbox-release y xbox-release-exp, los dos exit 0.
- Nunca /fp:fast. Comentarios con el porqué (origen Java 1.6.4). `git add <fichero>` (nunca -a), mensajes en
  inglés, última línea `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Sin push.
- xemu: sí puedes probar en xemu (con el candado) un mundo nuevo en difícil: zombis/arañas, poción de absorción,
  manzana encantada. Mide freeKB, nan, [X87], watchdog. NO cierres el emulador si lo está usando el usuario.
- No apagues ni cambies servidores Java que no hayas arrancado tú.
- Memoria: nada de estructuras por mob que crezcan; 64 MB.

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Escribe una línea que empiece por PREGUNTA y AGY unidas por un guion, y dos puntos, con la duda, y espera.

## Al acabar
Informe `buzon-xbox\205-INFORME.md` (español: commits, qué hace cada uno, compilación, pruebas, qué probar en consola,
qué falta para PS2/1.5.2). Luego escribe en la terminal: MOBS164 LISTO seguido del hash del último commit.
