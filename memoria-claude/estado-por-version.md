---
name: estado-por-version
description: En el HTML de estado, lo probado en una versión y no en otra se marca con estado_152/estado_125 en la MISMA tarjeta
metadata:
  type: feedback
---
Si el usuario prueba algo en 1.5.2 pero no en 1.2.5 (o al revés), la tarjeta debe moverse a "probado" solo en la pestaña de esa versión: una tarjeta `"version":"ambas"` con `"estado_152"` / `"estado_125"` (y `"estado_PS2"`). No duplicar tarjetas ni dejar el estado general.

**Why:** 11-12 el usuario vio que lo probado en 1.5.2 seguía saliendo pendiente ("ojo con eso"). La plantilla ya soporta estado por versión (función est() en estado/plantilla.html).
**How to apply:** al apuntar "bien" de una prueba, preguntarse en qué versión fue y poner el estado_<versión>. Ver [[pagina-estado-local]].
