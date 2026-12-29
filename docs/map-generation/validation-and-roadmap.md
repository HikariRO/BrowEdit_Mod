# Validación, regresiones y hoja de ruta

[Volver al índice](../README.md) · [Guía de generación](generation-guide.md) · [Incidencia #1](https://github.com/HikariRO/BrowEdit_Mod/issues/1)

## 1. Estado de partida del editor

BrowEdit Mod v3.707 ya distingue usos de suelo, borde, pie de roca, pendiente y caras según orientación; aprende UV y colores, limita atlas periódicos a muestras completas, mezcla por zonas continuas y construye caras verticales tras las correcciones de relieve. Versiones anteriores incorporaron comprobación de conectividad, reserva de estructuras, huellas parciales, plataformas y aprendizaje de modelos. El validador general (introducido en v3.673) evalúa componentes cargados y ofrece errores/avisos; no es una auditoría binaria completa.

Puntos de integración a estudiar, no cambios realizados:

- [HroPlanSurface.h](../../overlay/HroPlanSurface.h): perfiles por función, UV, atlas y acabados contextuales. Ampliar la evidencia con roles de ribera y suelo repetible, firmas de bordes, clasificación de sombra y elección compatible.
- [HroPlanScene.h](../../overlay/HroPlanScene.h): captura de geometría renderizada RSM y muestras de objetos. Separar reserva de colocación y huella sólida, manteniendo las reglas de ensamblaje/estructuras y ferrocarriles.
- [HroPlanUI.h](../../overlay/HroPlanUI.h): opciones de generación, informe, controles y diagnóstico. Exponer resultados y reservas sin convertir cada heurística en un ajuste obligatorio.
- [tests/](../../tests/): ampliar pruebas sintéticas y casos de regresión; reutilizar el validador y las comprobaciones existentes.

## 2. Aprendizajes de pruebas de campo externas (29-12-2026)

Conjunto de 12 mapas originales (9 campos y 3 pasos de transición). Las pruebas se realizaron fuera del generador actual; las observaciones del cliente proceden de las pruebas del usuario. No se incluyen mapas, capturas, modelos ni texturas del cliente en este repositorio.

| Iteración | Observación de prueba | Acción y evidencia |
|---|---|---|
| V1/V2 | Caras negras en desniveles y mapas existentes que seguían mostrando duplicados. | Revisar orientación real de caras GND, índices de material/lightmap y alias efectivos. El usuario corrigió `resnametable.txt` y confirmó que se resolvió el problema de mapas antiguos. |
| V2/V3 | Colisión excesiva alrededor de copas, difícil acercarse a árboles y moverse. | Ajustar contactos inferiores RSM y rasterización; conservar bloqueo real de objetos sólidos y las rutas. |
| V2/V3 | Agua con borde escalonado antinatural. | Campo de distancias continuo e intersección de plano RSW con laderas GND, sincronización GAT y minimapa. |
| V3/V4 | Bandas diagonales oscuras en cuevas y pasos rocosos. | Material con sombra incorporada repetido sobre suelo. Sustituir ese rol por suelo repetible; auditar las superficies superiores. |
| V3/V4 | Orillas altas, roca alternada, playa con apariencia de acantilado. | Descenso gradual sin resalte seco, materiales por bioma y selección vecinal de UV compatibles. |

### Métricas locales (no umbrales universales)

- V2: 557.247 celdas transitables.
- V3: 716.776 (+159.529, ~28,6 %). V4: 716.774 (−2 netas respecto a V3); se conservaron prácticamente las mejoras de navegación, sin prometer que las mismas dos celdas fueran las únicas cambiadas.
- V3/V4: 5.612 instancias RSW mantenidas en X/Z, orientación y escala, 4.296 contactos sólidos comprobados por aproximación geométrica, 12 conexiones bidireccionales y 1 salida al centro.
- V4: 12 GND, 12 GAT, 12 RSW y 12 BMP; validación binaria independiente superada. 1.592 caras verticales, ninguna discontinuidad de altura sin cara; ninguna textura problemática de sombra repetida en la superficie superior. Centros de GAT transitables no sumergidos en los casos probados.
- La pendiente mediana de celdas GND atravesadas por el nivel de agua pasó de aproximadamente 12,5–13,8 unidades en V3 a 3,3–6,2 en V4 según mapa con agua; el criterio era eliminar el resalte y ajustar el ancho al bioma, no minimizar la pendiente de cualquier terreno.
- El error interno RGB ponderado de bordes de las transiciones optimizadas pasó de 0,01651 a 0,00787 (~52 % de reducción). Es una comparación de la selección de UV inicial y optimizada, no un porcentaje de mejora visual global ni una comparación de FPS.

La comparación V4 de antes/después fue una visualización diagnóstica a partir de GND, texturas y UV reales con luz/agua aproximadas, sin renderizar los objetos RSW. **Falta confirmar V4 en el cliente real**. La validación no certifica animación de agua, render exacto, contacto de todas las mallas ni navegación del servidor.

## 3. Pruebas que deben incorporarse

Evitar almacenar recursos propietarios en fixtures. Usar geometría/colores sintéticos reproducibles y, cuando proceda, ejecutar una comprobación local opcional contra recursos autorizados cargados en el editor. Los casos con modelos complejos deben poder expresar aproximación o aviso.

| Área | Caso de prueba | Criterio de aceptación |
|---|---|---|
| Colisión | Árbol de copa grande/tronco estrecho, raíces descentradas, escala no unitaria y rotación. | No bloquear la copa proyectada; bloquear el contacto y preservar paso junto a él. |
| Colisión | Arbusto bajo, roca, caja, grupo con huecos transitables, puente sobre vacío. | Conservar colisión útil y pasos respaldados por evidencia; clasificar ambiguos, no forzar desbloqueo. |
| Geometría | Desnivel +X, +Y y esquina; ladera con vértices comunes. | Caras reales orientadas correctamente, índices y UV válidos, sin discontinuidad descubierta ni cara redundante. |
| Material | Atlas de suelo periódico completo, incompleto y atlas de transición; borde oscuro incorporado. | No inferir recortes ausentes; evitar sombra repetida; elegir roles y subteselas válidos. |
| Material | Transición oblicua tierra/césped, diferentes giros y bordes incompatibles. | Coste de bordes no mayor que selección inicial; conservar forma y semántica; no introducir texturas. |
| Agua | Curva, canal estrecho, playa, piscina de lava, nieve/hielo. | Vértices compartidos, intersección interior con el plano RSW, perfil sin resalte artificial, camino seco protegido y GAT coherente. |
| Navegación | Conexiones de entrada/salida, zona estrecha y modelo que podría cortar acceso. | Llegadas y activaciones alcanzables, región transitable preservada, respetar topología de referencia y excepciones de puente. |
| Archivos | GND/GAT/RSW/BMP exportados; alias obsoleto; ruta no ASCII y recurso faltante. | Lectura, dimensiones/versión, referencias, índices, alturas y minimapa correctos; aviso ante alias sin modificarlo. |
| Regresión | Misma semilla, presupuesto de bloqueo, distribución nueva o revisión de acabado. | Resultado determinista; en generación original exigir diferencia real; en revisión preservar trazado y posiciones declaradas. |
| Recuperación | Error de validación tras preparar un archivo de salida, cancelación o nombre existente. | No sobrescribir fuente; restaurar archivos previos y retirar temporales; informe claro. |

## 4. Validación en etapas

1. **Datos**: versiones soportadas, dimensiones coherentes, valores finitos, índices válidos, rutas de recursos y minimapa, integridad de archivos realmente exportados.
2. **Geometría**: vértices compartidos, caras por eje, altura y UV; correspondencia de las cuatro alturas de cada GAT con el GND. Distinguir paredes/laderas intencionadas y excepciones.
3. **Movilidad**: reglas GAT de rAthena, borde reservado, componentes y tamaño de componente principal, huellas sólidas, no aumentar bloqueos sin motivo, accesibilidad de entradas/llegadas especificadas. No tratar todos los puentes sobre vacío como errores.
4. **Acabado**: usos de materiales, evidencia de UV, bordes, periodicidad/sombras pintadas; capas de luz, agua, relieve; diagnóstico de coincidencias, fallbacks y límites.
5. **Prueba real**: abrir en BrowEdit y en el cliente configurado; revisar cámara desde varios ángulos, caminos, agua/lava en movimiento, minimapa, colisiones y todos los accesos. Regenerar mapcache y probar movimiento real en rAthena antes de aceptar el mapa para despliegue.

En el informe separar errores bloqueantes (datos inválidos, recursos obligatorios que faltan, accesos declarados inaccesibles, etc.) y avisos heurísticos (contacto aproximado, perfil con borde pronunciado, atlas no inferible, alias sospechoso). No prometer acabado visual por un `PASS` técnico.

## 5. Hoja de ruta (pendiente de integración)

| Prioridad | Trabajo | Resultado esperado |
|---|---|---|
| P1 | Huellas de contacto RSM y overlay de colisiones | Movimiento natural, sin obstáculos invisibles; huellas aproximadas y diagnósticos claramente identificados. |
| P2 | Perfil de agua/lava y regiones por bioma | Orillas continuas, sin escalones artificiales, GAT y minimapa sincronizados. |
| P2 | Clasificación de materiales y optimización de UV | Suelos sin sombras repetidas, transiciones coherentes y menor error de borde. |
| P3 | Auditoría binaria GND/GAT/RSW/BMP, referencias y alias | Evitar caras negras, colisiones desincronizadas y duplicados aparentes. |
| P4 | Planificación regional de biomas/conexiones y validación visual | Mapas originales interconectados y transiciones naturales; comparación reproducible y pruebas de cliente. |

Implementar por fases, reutilizar los generadores y pruebas existentes sin eliminar funciones válidas. Aceptar cambios solamente tras pruebas de regresión y pruebas visuales representativas; no publicar una versión de ejecutable por el mero registro de estos aprendizajes.

Esta carpeta es documentación para el desarrollo, no un anuncio de nuevas funciones. Enlazar los nuevos trabajos a esta guía e ir actualizando el estado y la evidencia al integrar cada fase.
