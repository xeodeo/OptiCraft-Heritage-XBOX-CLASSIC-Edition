# 208 — 1.6.4 FASE 9: red nativa 1.6.4 (protocolo 78)

Regla del usuario (15-12): cada versión habla SU red real (1.2.5=29, 1.5.2=61, 1.6.4=78).
Modelo a seguir: cómo se hizo la 61 en la 1.5.2 — 197-ANALISIS.md (análisis 29->61), 197/199 encargos e informes
(fase A nativo + puente; fase B+C todos los traductores emiten 61 directo). Árbol wt-164 (port164).

Lo que falta en 61 y la 1.6.4 necesita (lista ya recogida en 204-INFORME parte B y 206-INFORME):
- Packet19EntityAction con auxData (acción 6 = fuerza de salto x100, 7 = abrir inventario del caballo).
- Packet27PlayerInput (strafe/forward/salto/agacharse montado: en 1.6.4 el servidor mueve al caballo).
- Packet100OpenWindow tipo 11 (inventario de caballo con id de entidad + AnimalChest).
- Packet44UpdateAttributes (velocidad/salto/vida del caballo y atributos en general).
- Packet39AttachEntity con byte de correa; Packet23 tipo 77 (nudo de correa); quitar los guardas MP de
  EntityLiving::interactFirstLeash y EntityLeashKnot::interact.
- Packet8 vida float, Packet133TileEditorOpen, chat en JSON (ChatMessageComponent) en Packet3 en los dos sentidos
  (esto cierra también la fase 8).
- Metadatos: disposición 1.6.4 nativa (hoy se remapea 61->1.6.4 en la fase 1: con 78 nativo ese remapeo solo debe
  aplicarse a lo que siga llegando como 61). Caballo: huecos 16 y 19-22.
- Todo lo demás que cambie entre 61 y 78 (comparar Packet*.java de mcp-diff/src152 y src164 uno por uno).

## Fases
A) Análisis escrito en 208-ANALISIS.md (paquete por paquete 61 vs 78, qué toca en el cliente, en el puente y en
   cada traductor) ANTES de tocar código. B) Cliente nativo 78 contra servidor 1.6.4 + que los traductores sigan
   funcionando (o emitan 78). Si no da tiempo a todo, cierra A + B con un servidor 1.6.4 y deja C en el informe.

## Pruebas
- Servidor 1.6.4 vanilla de prueba: bájalo de Mojang (oficial) a una carpeta nueva servidor-1.6.4-prueba, puerto
  25574, online-mode=false, op xeobox en creativo. NO toques los servidores del usuario (25569-25571) ni otros.
- xemu con BUILD.lock: entrar, caballo (montar, saltar, inventario), correa a valla, etiqueta, chat, muerte y
  reaparecer, cofre; medir freeKB, nan, [X87], watchdog. Apaga tu servidor al acabar.
- Regresión: al menos 1.5.2 nativo (servidor-1.5.2 si existe, puerto propio) y un moderno por traductor.
Reglas de siempre (git add por fichero, comentarios con el porqué, sin push, nunca /fp:fast). Cuidado con jstring
comparado con nullptr (strlen(NULL)). Informe 208-INFORME.md.
