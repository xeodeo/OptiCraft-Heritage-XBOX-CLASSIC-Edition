# 202 — ENCARGO agy: 1.6.4 FASE 1 — EntityLivingBase + atributos (vida float)

Plan: `buzon-xbox/196-PLAN-1.6.4.md` (punto 1 y "Reglas del usuario"). Fases 0 y 2 hechas (rama `port164`:
título, partidas propias 0xFFFF4F46, bloques 159/170-173 en 953571a4, informe 201).
Tu árbol: **`wt-agy-164`**, rama **`agy-164-atributos`** (desde port164 58d92768; ANTES de empezar haz `git merge port164` para traer 4e80ac8c y lo que haya). NO toques wt-agy-escudo (el 199
lo termina un subagente de Claude), ni wt-164, wt-xbox-igualada, wt-opti30.

## Qué (Java 1.6.4 = `mcp-diff/src164`, comparar con `mcp-diff/src152`; C++ de referencia: LCE TU19
## `lce-tu19/Minecraft.World` — Attribute*.cpp, SharedMonsterAttributes.cpp, LivingEntity)
1. Partir EntityLiving en **EntityLivingBase** + EntityLiving como Java 1.6.4 (qué va en cada una: mira la 1.6.4).
2. **Atributos**: Attribute, RangedAttribute, AttributeInstance/ModifiableAttributeInstance, BaseAttributeMap,
   ServersideAttributeMap, AttributeModifier, SharedMonsterAttributes (maxHealth, followRange,
   knockbackResistance, movementSpeed, attackDamage). Cada mob usa `applyEntityAttributes()` con los valores de
   1.6.4 (vida, velocidad, daño). Las pociones/efectos que en 1.6.4 van por modificadores (velocidad, fuerza…).
3. **Vida float** (getHealth/setHealth float, DataWatcher índice 6 float como 1.6.4), absorción (campo, sin HUD:
   el HUD es la fase 7).
4. **OJO (15-12): la 1.6.4 COMPARTE partidas con 1.5.2 y 1.2.5** (mismo title id, decisión del usuario). Un mundo
   guardado por la 1.6.4 debe seguir abriéndose en la 1.5.2: escribir también "Health" short como Java 1.6.4, y comprobar
   que la 1.5.2 abre ese mundo (bloques 159/170-173 desconocidos sin crash).
   **Guardado NBT** como 1.6.4 ("HealF", "Attributes" lista, "AbsorptionAmount") y CARGA de mundos 1.5.2
   ("Health" short) → convertir. Nunca romper un mundo 1.5.2 abierto en 1.6.4.
5. Red: por ahora la 1.6.4 sigue hablando 61 (la red 78 es la fase 9): adapta lo necesario para que Packet8
   (vida) y los metadatos de vida sigan funcionando en servidores 1.5.2 y en los traductores (vida float↔short).
6. NO perder nada de la 1.5.2: mods (ChocoCraft, Herobrine, admin, NewFeatures mobs…) deben compilar y funcionar con
   EntityLivingBase. Revisa TODAS las subclases de EntityLiving (grep) incluidas las de src/mods.

## Pruebas (xemu, con BUILD.lock; compilar wt-agy-164 presets xbox-release y xbox-release-exp; data dir
## `wt-164/build/port164-data`; el PC va justo de memoria: un Java como mucho, ciérralo al acabar)
- Mundo nuevo: vida de jugador/mobs, daño de armas, caída, pociones de velocidad/fuerza/curación, muerte y respawn.
- Abrir un mundo 1.5.2 (copia) en 1.6.4: vida correcta, nada roto; guardar y volver a abrir.
- Servidor 1.5.2 (copia propia, NO :25570/:25571 del usuario) y 26.2 (:25568): vida y daño bien.
- ChocoCraft y Herobrine siguen funcionando. freeKB, nan/[X87], watchdog; fps contra 60 de referencia.

## Reglas
Comentarios con el porqué (origen Java 1.6.4 / LCE). Nunca /fp:fast. `git add <ficheros>`, commits pequeños.
Informe `buzon-xbox/202-INFORME.md` (qué, dónde, pruebas con números, paridad PS2/1.2.5 = no aplica salvo nota).
Señal de fin: ATRIBUTOS y LISTO seguidas del commit (palabra espacio palabra espacio commit).

## SI TIENES DUDAS: PREGUNTA ANTES DE SEGUIR
Línea que empiece por la marca PREGUNTA y AGY unidas por un guion, y dos puntos; espera en el prompt.

## ANTES DE EMPEZAR (Claude, 15-12 21:40)
En wt-agy-164: `git merge port164` (ya trae tu 199 integrado c8f3e85d, bloques 1.6.4, NewFeatures->Java 61096d8e,
caballos parte A 3c2cb6e9 con IHorse/ModelHorse/RenderHorse). Si cambias EntityLiving* por EntityLivingBase*, ajusta
también ModelHorse::setLivingAnimations, RenderHorse::preRenderCallback/renderModel y drawEntityOnScreen (204-INFORME).

## TRASPASO (Claude, 15-12 22:10): agy SIN CUOTA ~135 h
agy dejó 5ecc4646 (Attribute*, SharedMonsterAttributes) y un trabajo a medias sin commit (EntityLivingBase separado
de EntityLiving, 371 ficheros tocados) que Claude guardó como commit WIP en agy-164-atributos. SIN COMPILAR.
Lo termina un subagente de Claude en este mismo árbol (wt-agy-164). Si agy vuelve antes: NO hacer reset; seguir
desde el último commit y leer 202-INFORME.md.
