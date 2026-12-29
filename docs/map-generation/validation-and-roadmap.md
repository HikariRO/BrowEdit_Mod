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
| V5/V6 | La región necesitaba un acceso creíble a la granja; un warp sobre césped junto al camino resultaba artificial. | Diseñar un ramal integrado y abrir únicamente las celdas necesarias; verificar que la entrada y el retorno estén conectados y que los modelos no obstruyan el paso. |
| V6.1/V6.2 | Rectángulos de textura diferente al final de caminos y contornos oscuros al sustituirlos. | Mantener el material local, prolongarlo hasta el borde y ajustar hombros, UV y tintes residuales en Rock Tunnel y Glacier Pass. Revisar también el lado opuesto de cada conexión. |
| V6.3 | Suelo volcánico oscuro, rojizo y poco diferenciado; minimapas sin puntos de salida. | Separar rol de roca seca/roca rugosa de ribera, moderar tintes GND y luz RSW, preservar animación/relieve; añadir marcadores con las coordenadas reales de activación. Comparación aproximada y validación de datos realizadas; falta evaluación dentro del cliente. |

### Métricas locales (no umbrales universales)

- V2: 557.247 celdas transitables.
- V3: 716.776 (+159.529, ~28,6 %). V4: 716.774 (−2 netas respecto a V3); se conservaron prácticamente las mejoras de navegación, sin prometer que las mismas dos celdas fueran las únicas cambiadas.
- V3/V4: 5.612 instancias RSW mantenidas en X/Z, orientación y escala, 4.296 contactos sólidos comprobados por aproximación geométrica, 12 conexiones bidireccionales y 1 salida al centro.
- V4: 12 GND, 12 GAT, 12 RSW y 12 BMP; validación binaria independiente superada. 1.592 caras verticales, ninguna discontinuidad de altura sin cara; ninguna textura problemática de sombra repetida en la superficie superior. Centros de GAT transitables no sumergidos en los casos probados.
- La pendiente mediana de celdas GND atravesadas por el nivel de agua pasó de aproximadamente 12,5–13,8 unidades en V3 a 3,3–6,2 en V4 según mapa con agua; el criterio era eliminar el resalte y ajustar el ancho al bioma, no minimizar la pendiente de cualquier terreno.
- El error interno RGB ponderado de bordes de las transiciones optimizadas pasó de 0,01651 a 0,00787 (~52 % de reducción). Es una comparación de la selección de UV inicial y optimizada, no un porcentaje de mejora visual global ni una comparación de FPS.

- V6: el ramal noreste para la granja de Greenleaf Meadow añadió 107 celdas transitables (de 109.835 a 109.942) manteniendo una sola componente, según la auditoría externa. Fue una modificación de geometría/colisión deliberada, no un simple repintado.
- V6.2: 26 accesos revisados (incluido el ramal de la granja en V6.1), 13 corregidos en siete mapas. Cambios en 770 baldosas superiores; GAT, geometría GND, lightmaps, caras verticales y RSW sin cambios. Minimap actualizado para los mapas modificados.
- V6.3: 8.267 baldosas superiores de Scorched Volcano cambiaron de material; se reutilizó una referencia nativa adicional. El RSW solo cambió en los seis valores de color direccional/ambiental; los modelos, quadtree, nivel/tipo/animación de lava y ángulo de luz se conservaron. Geometría, GAT y lightmaps idénticos. 14 BMP de 256 × 256 (12 mapas regionales, granja y establo) con 29 puntos rojos verificados contra la configuración real del servidor: 25 warps normales y cuatro puertas controladas por scripts. En 13 mapas se preservaron todos los píxeles exteriores a los marcadores; el volcán necesitó regeneración del acabado. La posición matemática y la presencia de los puntos se verificaron; falta comprobar su aspecto en el cliente.

La comparación V4 de antes/después fue una visualización diagnóstica a partir de GND, texturas y UV reales con luz/agua aproximadas, sin renderizar los objetos RSW. Las siguientes pruebas del usuario confirmaron una mejora visual y descubrieron problemas adicionales en las conexiones y el volcán. La previsualización V6.3 también es aproximada; **la prueba de cliente y la recarga de scripts quedan pendientes de aceptación definitiva**. La validación no certifica animación de agua, render exacto, contacto de todas las mallas ni navegación del servidor.

## 3. Pruebas que deben incorporarse

Evitar almacenar recursos propietarios en fixtures. Usar geometría/colores sintéticos reproducibles y, cuando proceda, ejecutar una comprobación local opcional contra recursos autorizados cargados en el editor. Los casos con modelos complejos deben poder expresar aproximación o aviso.

| Área | Caso de prueba | Criterio de aceptación |
|---|---|---|
| Colisión | Árbol de copa grande/tronco estrecho, raíces descentradas, escala no unitaria y rotación. | No bloquear la copa proyectada; bloquear el contacto y preservar paso junto a él. |
| Colisión | Arbusto bajo, roca, caja, grupo con huecos transitables, puente sobre vacío. | Conservar colisión útil y pasos respaldados por evidencia; clasificar ambiguos, no forzar desbloqueo. |
| Geometría | Desnivel +X, +Y y esquina; ladera con vértices comunes. | Caras reales orientadas correctamente, índices y UV válidos, sin discontinuidad descubierta ni cara redundante. |
| Material | Atlas de suelo periódico completo, incompleto y atlas de transición; borde oscuro incorporado. | No inferir recortes ausentes; evitar sombra repetida; elegir roles y subteselas válidos. |
| Material | Transición oblicua tierra/césped, diferentes giros y bordes incompatibles. | Coste de bordes no mayor que selección inicial; conservar forma y semántica; no introducir texturas. |
| Material y luz | Portal con parche extranjero y tinte oscuro residual; volcán con luz y color GND saturados. | Suelo continuo, transiciones de tinte sin contornos artificiales, iluminación moderada; preservar lightmaps y geometría ante un cambio solo de aspecto. |
| Región | Ramal nuevo con portal al final, dos salidas en un lateral, conexión entre biomas distintos. | Camino real y apertura GAT comprobados; no abrir ni modificar otros accesos; referencias de destino y orientación correctas. |
| Minimapa | Rejilla no cuadrada, invertida verticalmente, puerta de instancia y acceso cercano al borde. | Convertir coordenadas de activación con la transformación exacta; cada acceso declarado tiene un marcador y no hay marcadores inventados. Conservar centro al recortar y preservar píxeles no afectados. |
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
5. **Prueba real**: abrir en BrowEdit y en el cliente configurado; revisar cámara desde varios ángulos, caminos, agua/lava en movimiento, minimapa, colisiones y todos los accesos. Regenerar mapcache si cambió el GAT y probar movimiento real en rAthena antes de aceptar el mapa para despliegue.
6. **Integración regional**: comprobar los metadatos de acceso contra los warps y puertas del servidor, coordenadas de activación y retorno, ambos sentidos, minimapas, orientación de carteles y su diálogo. Si en el futuro se exportan scripts rAthena, comprobarlos con el parser del emulador: `switch/case` admite etiquetas enteras, no nombres de mapa como cadenas; usar comparaciones `if/else if` de strings o índices numéricos. La validación geométrica no detecta errores de sintaxis de NPC ni sustituye una recarga en un servidor de pruebas.

En el informe separar errores bloqueantes (datos inválidos, recursos obligatorios que faltan, accesos declarados inaccesibles, etc.) y avisos heurísticos (contacto aproximado, perfil con borde pronunciado, atlas no inferible, alias sospechoso). No prometer acabado visual por un `PASS` técnico.

## 5. Hoja de ruta (pendiente de integración)

| Prioridad | Trabajo | Resultado esperado |
|---|---|---|
| P1 | Huellas de contacto RSM y overlay de colisiones | Movimiento natural, sin obstáculos invisibles; huellas aproximadas y diagnósticos claramente identificados. |
| P2 | Perfil de agua/lava y regiones por bioma | Orillas continuas, sin escalones artificiales, GAT y minimapa sincronizados. |
| P2 | Clasificación de materiales y optimización de UV | Suelos sin sombras repetidas, transiciones coherentes y menor error de borde. |
| P3 | Auditoría binaria GND/GAT/RSW/BMP, referencias y alias | Evitar caras negras, colisiones desincronizadas y duplicados aparentes; exportar solo los componentes afectados. |
| P3 | Metadatos de accesos y capa de puntos de salida en minimapas | Marcadores con coordenadas GAT reales, incluyendo puertas de instancia; validación y conservación de la imagen base. |
| P4 | Planificación regional de biomas/conexiones y validación visual | Mapas originales interconectados, caminos y bifurcaciones creíbles, transiciones y luz naturales; comparación reproducible y pruebas de cliente. |

Implementar por fases, reutilizar los generadores y pruebas existentes sin eliminar funciones válidas. Aceptar cambios solamente tras pruebas de regresión y pruebas visuales representativas; no publicar una versión de ejecutable por el mero registro de estos aprendizajes.

Esta carpeta es documentación para el desarrollo, no un anuncio de nuevas funciones. Enlazar los nuevos trabajos a esta guía e ir actualizando el estado y la evidencia al integrar cada fase.
