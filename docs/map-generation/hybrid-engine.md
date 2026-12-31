# Motor híbrido local C++/Python y generación contextual

Base: v3.707, commit `5f8af061dfefd8d55f5caf1e7cba1ac6d0684488`. La fase experimental se conservó en hro_hybrid_engine; a partir de v3.708 se integra en main. El ZIP completo y el ZIP de actualización se producen bajo HRO_BrowEdit y conservan la revisión de seguridad. No requieren instalar Python, no hacen descargas al generar mapas y no usan servicios de IA ni APIs.

## Revisión del motor y decisiones

El repositorio aplica un parche y overlays sobre BrowEdit3 v3.639. C++ controla OpenGL, datos GND/GAT/RSW, topología, geometría, ensamblajes, objetos, luces, UV y escritura; Python no sustituye esos lectores ni toca el proyecto activo. Las guías [generación](generation-guide.md), [arquitectura](architecture-and-multilevel.md) y [validación](validation-and-roadmap.md) son la especificación de las siguientes fases. Las pruebas externas no equivalen a funciones integradas en el editor.

- **HroPlanStyle/Scene:** la búsqueda ferroviaria consulta cientos de miles de rectángulos sobre una máscara estable. Un índice acumulado de celdas no disponibles permite responder en O(1) por rectángulo. La selección, los rechazos, la semilla y el orden permanecen iguales. Cuando se comienzan a aceptar y marcar reservas vuelve a la comprobación nativa dinámica. No se usa un índice obsoleto.
- **HroPlanRock:** Python (SciPy) calcula la distancia Manhattan acotada sobre vértices compartidos mientras se muestra el plano previo. Solo se usa si el resultado ya está listo, la máscara/dimensiones/anchura coinciden y cada valor coincide con C++. Si no, C++ calcula inmediatamente. La comparación redundante es deliberada durante la etapa experimental. Si el usuario cambia el plano o crea antes de recibir respuesta, no espera ni usa datos antiguos.
- **HroPlanUI:** copia numérica del resultado final (alturas GND, presencia de caras +X/+Y, alturas y tipos GAT) a un worker aislado. Python usa NumPy/SciPy para validar conectividad de cuatro vecinos excluyendo última fila/columna, tipos, finitud, saltos GND sin cara, caras redundantes, interpolación por los dos triángulos del editor y aristas de marcha. Las diferencias de altura GND/GAT son avisos: las plataformas elevadas requieren evidencia del modelo. El informe en castellano añade tiempos, backend de laderas y diagnóstico de hardware. Se puede recuperar en Archivo > Ultimo informe de generacion.
- **Hardware:** CPU y memoria disponible controlan la decisión de lanzar el precálculo (mínimo 2 procesadores lógicos, 256 MiB disponibles); la auditoría necesita 128 MiB libres. Se informan adaptadores activos y se acotan pools numéricos a un hilo. No se usa GPU en esta etapa (no se justifica añadir CUDA ni descargar modelos). Un trabajo de cada clase como máximo, temporales únicos, timeout de 30 s, ejecución sin shell y sin acceso a los punteros del mapa. Una falta del runtime o fallo Python no invalida el resultado nativo.
- **Distribución:** Python 3.12 local, NumPy 2.3.5, SciPy 1.17.0, licencias y dependencias incluidas por CI. El intérprete se ejecuta con -I -B y ruta absoluta junto al ejecutable. El runtime se prepara durante la compilación, no durante el uso.

## Prueba comparativa inicial, 30-12-2026

Entorno de pruebas Linux del agente (9 CPU lógicas, ~9,7 GiB RAM), g++ -O2 y Python 3.12.16; no Windows ni cliente Ragnarok. Las cifras son de microbenchmarks, no FPS ni tiempo de generación del editor completo.

| Prueba | Referencia | Experimental | Calidad |
|---|---:|---:|---|
| 450.000 consultas de espacio, GAT 1024×1024, ejecución local | 76,36 ms | 4,09 ms construcción + 5,87 ms consultas | 335.506 aceptaciones idénticas, sin divergencias |
| Laderas GND 512×512, máscara sintética ~27 % suelo (máscaras RNG distintas de densidad comparable para tiempos) | C++ 11,44 ms mediana | SciPy 9,57 ms kernel; 1.247 ms mediana con proceso completo | equivalencia exacta probada en máscaras pequeñas aleatorias, vacías y llenas, anchuras 1/4/12; en editor se verifica cada resultado |
| Auditoría de mapa sintético 96×80 GND / 192×160 GAT | C++ scan 0,53 ms (solo conectividad) | Python 3,5 ms (auditoría más amplia); 849 ms mediana proceso completo bajo carga | 30.211 celdas, una región, mayor 30.211; sin errores ni avisos de geometría |

El microbenchmark de consultas varía con la carga. La mejora observada en esa operación (aprox. 7,7× en la ejecución citada) no puede extrapolarse a un mapa. Python añade análisis y extensibilidad, no garantiza acelerar el cálculo pequeño. Por eso se anticipa el cálculo en segundo plano y se mantiene C++ como ruta rápida. Los tests no usan recursos propietarios nuevos.

## Próximas fases basadas en las guías

1. **P1:** colisiones por huella de contacto RSM, máscaras de restricciones por objeto, evidencia de superficies elevadas y perfiles de navegación (no asumir dos niveles simultáneos en un GAT). Añadir pruebas sintéticas con escalera y aeronave, no abrir sólidos.
2. **P2:** familias y conjuntos arquitectónicos, reservas de accesos; perfiles de agua y lava con campos de distancia; elección contextual de texturas/UV y coste de bordes. No copiar geometría ni planos de mapas oficiales.
3. **P3:** auditoría binaria de índices, referencias, alias, lightmaps, Quadtree RSW (semiextensiones/centros/contención/jerarquía: corrección del puerto V6 confirmada por el usuario) y exportación transaccional. El nuevo worker actual no comprueba RSW ni agua.
4. **P3/P4:** metadatos de accesos y minimapas, conexiones regionales, perfiles de biomas, pruebas visuales y cliente/servidor. No modificar scripts ni cache del servidor automáticamente.
5. Medir tiempos de **captura, planificación, relieve, escena, horneado y exportación** de mapas representativos de igual semilla/dimensiones y comprobar memoria, hashes y render real antes de sustituir algoritmos existentes. Mantener el código nativo para las operaciones que gane.

## Repetir pruebas

```bash
python -m pip install -r hybrid/requirements.txt
g++ -O2 -std=c++20 tests/hybrid_core.cpp -o /tmp/hro_hybrid_core
HRO_HYBRID_TEST_EXE=/tmp/hro_hybrid_core python tests/test_hybrid.py
```

La CI Windows compila y comprueba el runtime incluido en ambos paquetes; después mantiene inspección ZIP y escaneo ClamAV. En main sólo se publica una versión nueva si la compilación, inspección y escaneo tienen éxito; no se sobrescriben versiones existentes. El resultado debe probarse con los recursos autorizados del usuario en el cliente real. No se garantiza una mayor calidad visual hasta esa comprobación.

## Ajuste ferroviario tras la primera prueba visual (30-12-2026)

La selección anterior aceptaba rectas de dos piezas, hasta 90 tramos y cruces independientes; el resultado podía llenar pasillos sin un propósito ferroviario. La búsqueda indexada de espacio no determina el sentido de una instalación.

- Presupuesto independiente: hasta el 60 % de la densidad de piezas de vía observada por celda transitable de referencia, escalado al suelo y a la densidad del destino; huella rectangular total de hasta el 8 % del suelo transitable (ambos límites se reducen con el control de densidad). Máximo de 10 trazados, con un trazado por cada 3500 celdas transitables (al menos uno si hay presupuesto).
- Rectas de al menos cuatro piezas y 50 unidades de recorrido entre centros; hasta 32 piezas por tramo. Los dos extremos deben quedar junto a un límite del suelo o disponer de espacio lateral para una posible zona de carga. Es una heurística geométrica, no una prueba de uso industrial.
- Separación mínima entre huellas de tramos independientes: no se colocan vías paralelas demasiado próximas ni cruces sin unión. Se mantienen los modelos de unión aprendidos, pero no se colocan hasta contar con un grafo de conexiones verificadas. Los accesorios ferroviarios reconocidos solo se colocan asociados a su vía.
- Se preservan las comprobaciones de huella, relieve, colisión, conectividad GAT y diferencia del plano. Las estructuras lineales no ferroviarias conservan su política anterior.

La prueba sintética `tests/plan_rail.cpp` verifica presupuesto, separación, longitud y extremos en pasillo estrecho y zona de carga. No sustituye una prueba visual de generación en Windows. Es deliberadamente conservador: puede dejar pocas vías o ninguna si el plano no admite trazados razonables. La siguiente mejora es un grafo de rutas que conecte estaciones, curvas, desvíos y plataformas con juntas reales; no se simula esa función con piezas aleatorias.


## Generación contextual y estructural (v3.708)

- C++ calcula una firma espacial de la máscara transitable (espacio abierto, estrecho, bordes y extremos). La usa para ordenar los candidatos del plano nuevo sin copiar fragmentos ni reducir la diferencia mínima solicitada. Para referencias de cobertura y apertura elevadas se exploran también candidatos de terreno abierto con obstáculos separados, en vez de limitarse a salas y corredores.
- Un campo de sumas acumuladas consulta en tiempo constante el contexto exterior de la huella de cada conjunto, objeto y lámpara: apertura y cuatro bandas direccionales. No interpreta nombres ni presupone un bioma. La huella interior se excluye para no confundir un objeto sólido con su entorno.
- Se priorizan conjuntos según contexto observado, con un máximo de 1800 posiciones por conjunto. Los accesorios se escogen entre seis muestras compatibles por posición y se favorecen asociaciones cercanas a conjuntos. Se descuenta el número de modelos estructurales del presupuesto de accesorios sueltos. Colisiones, pendiente, reservas y conectividad mantienen prioridad.
- Las luces asociadas a conjuntos conservan sus posiciones relativas; el resto se selecciona según entorno. Se anclan luces de vías en extremos y punto medio, en lugar de cada pieza. Las mejoras ferroviarias anteriores siguen vigentes.
- Python añade métricas independientes del suelo final: porcentaje con distancia Manhattan al obstáculo de hasta dos celdas GAT o de al menos cinco, y rango de alturas P90-P10. Son descriptores, no una calificación de calidad ni validación de niveles. No modifica datos del mapa.
- Pruebas: tests/plan_context.cpp (suelos abiertos, pasillos, huellas bloqueadas, afinidad, determinismo y conectividad); tests/test_hybrid.py (métricas, máscara vacía y auditoría interoperable). Se conservan las pruebas previas. En el entorno local Linux pasan ambas y los nueve ejecutables relacionados (incluido el puente híbrido). No equivale a compilar el editor Windows.
- Límites: no es una clasificación semántica de edificios, agua, vegetación o estaciones; no crea navegación real multinivel ni un grafo ferroviario conectado ni garantiza igualdad visual. El generador sigue creando distribuciones originales, no reproducciones de niveles existentes. Requiere validar en Windows mapas de campo, ciudad, interior y mazmorra, con los recursos autorizados del usuario y semillas guardadas.

## Perfil espacial y cobertura (v3.709)

La prueba en Windows de v3.708 mostró que el mapa de mina generaba 23.622 celdas conectadas, sin errores GAT/GND en la auditoría, pero aún con vías aisladas y sin vagonetas asociadas. C++ tardó 395 ms y la auditoría Python 37 ms (4.344 ms con el arranque y el intercambio de datos). Son medidas del usuario para un mapa, no un benchmark universal. La prueba de una referencia exterior con 98 % de suelo visible y 56 % transitable produjo 38 % transitable; se rechazó correctamente por cobertura. También se observó un fondo rosa en una referencia arquitectónica.

- Se propone un perfil espacial según suelo visible y evidencia de roca. El usuario puede elegir Cueva / mina, Arquitectónico / interior o Exterior / campo. La detección es heurística, no identifica biomas, ciudades ni niveles.
- Exterior: obstáculos independientes de tamaño, posición y proporción variables en particiones separadas por terreno conectado. Se eligen celdas hasta alcanzar la cobertura objetivo y se exploran 24 candidatos. No se generan salas y pasillos de mina. El suelo bloqueado sigue renderizado con materiales de referencia; la geometría GAT conserva su bloqueo.
- Arquitectónico: salas rectilíneas con profundidad variable y pasajes anchos, sin aplicar laderas por defecto. Los vacíos interiores conservan textura negra si existe o una superficie con tinte negro. El resultado visual de la alternativa de tinte requiere comprobación en Windows.
- El mínimo de diferencia no se reduce automáticamente. La tolerancia exterior es de seis puntos porcentuales; se muestran por separado los rechazos de cobertura y diferencia. El mando admite 20–80 % para que el usuario pueda ajustar explícitamente los casos en que la cobertura y la diferencia son incompatibles. Al no encontrar un candidato exterior válido se muestra preferentemente uno con cobertura correcta, pero no se permite crearlo hasta que cumpla las dos condiciones.
- No se activan lámparas por defecto si la referencia carece de luces puntuales. Se conserva el control manual de iluminación local.
- Pruebas sintéticas: referencia de campo de aproximadamente 56 % transitable, tres semillas con cobertura 54/56/50 % y diferencia 65/66/69 %, una región en todos los casos. Se comprueba también generación determinista, conectividad de obstáculos a diferentes tamaños y densidades y límite teórico de diferencia. No son datos de prt_fild08 ni prueban su aspecto visual.
- Pendiente: grafo ferroviario conectado, asociaciones de accesorios, arquitectura semántica, agua, navegación multinivel, mejor contraste de luz y persistencia del intérprete Python. No se presenta esta fase como solución completa de esos problemas.

## Generador unificado y biblioteca local (v3.710)

Archivo > **Generar mapa nuevo** reemplaza las dos entradas de generación. La fuente del plano y la fuente de estilo son independientes:

| Modo | Plano | Cambios permitidos |
|---|---|---|
| Exacto | Imagen BMP/PNG/JPG/WebP y su previsualización interpretada | Selección explícita de dimensiones, interpretación y pintura por el usuario; ninguna modificación automática de tipos GAT. |
| Adaptativo | Imagen interpretada | Reparaciones cortas explícitas (hasta 64 nuevas celdas por acción, solo cortes de acantilado), eliminación explícita de pequeñas regiones, decoración con presupuesto de colisiones hasta el 8 % del suelo transitable de entrada. |
| Libre | Semilla, perfil espacial y cobertura orientativa; opcionalmente estadísticas GAT del mapa abierto | Distribución nueva; con referencia se conservan los umbrales de diferencia/cobertura, sin copiar fragmentos. |

Los tres modos utilizan el constructor GND/GAT/RSW, relieve, bancos, acabados UV, escena contextual, comprobación de colisiones, auditoría Python local y registro en memoria del editor. Se verifica la igualdad exacta del vector de tipos GAT después de la decoración en Exacto y se aborta antes de registrar el mapa si cambia. El plano técnico conserva los tipos originales a resolución GAT nativa (excepto el borde reservado); imágenes artísticas, otras escalas y umbrales interpretan colores y pueden requerir corrección. La igualdad no se extiende a las alturas no presentes en la imagen. Se sigue requiriendo una sola región transitable y ningún color desconocido.

En el modo libre sin referencia, el objetivo de cobertura es orientativo: se exploran candidatos deterministas y se muestra la cobertura obtenida. No se debe confundir con una máscara exacta. La pista estadística opcional del mapa abierto solo afecta al modo libre. El perfil espacial (cueva, arquitectura, exterior) es independiente de los materiales: el usuario puede guardar, por ejemplo, un perfil de hielo o volcánico con cualquier distribución compatible.

### Biblioteca de conocimiento

Se inicia vacía y se guarda **localmente en HRO_BrowEdit/knowledge/**, junto al ejecutable, no en el GRF ni en los datos del cliente. Para crear un perfil, abre una referencia autorizada, deja renderizar los modelos, entra en el diálogo unificado, selecciona «Estilo del mapa abierto», indica un nombre único y pulsa «Guardar conocimiento local». El archivo HROKN1 (*.hrok) contiene paletas de texturas, UV por rol con frecuencias/color, perfil espacial, estadísticas de densidad de objetos y hasta 96 muestras pequeñas medidas, como máximo cuatro por archivo de modelo. No contiene mapas, geometría, imágenes ni componentes JSON arbitrarios.

Al elegir un perfil en otro inicio, se validan nombres y límites, se filtran texturas inexistentes y se comprueba cada modelo mediante la huella de su archivo cargado desde FileIO (detector de cambios, no firma criptográfica). Solo se reconstruyen componentes RswObject/RswModel de las muestras acotadas y compatibles; la colocación se vuelve a someter a las comprobaciones normales. No se restauran vías, conjuntos, sonidos, luz global o conexiones complejas desde el perfil persistente: estos siguen disponibles mediante el mapa abierto en la misma sesión, con las mejoras existentes. Los datos no son un modelo semántico neuronal ni una medición nueva de las mallas. No hay descargas, servicios ni APIs de pago. Una actualización ZIP no incluye la carpeta de perfiles, por lo que extraer encima de la instalación conserva esos archivos.

Las anotaciones agua/árbol/edificio de un plano ilustrado siguen bloqueadas y se representan con superficie visible protegida, con una textura opcional explícita y sin laderas. No equivalen a agua física o edificios generados ni a identificación automática de lava, hielo o ciudades. Los mosaicos GND que contienen parte transitable permanecen como suelo; los tipos GAT por subcelda se conservan.

Se elimina el menú duplicado, el selector duplicado de roca y el control redundante de altura de pared; los controles de reparación solo aparecen en Adaptativo, los parámetros de distribución y diferencia solo en Libre, y los controles de escena únicamente cuando corresponden. Se conserva la edición manual del plano y los formatos de importación.

Pruebas nativas en Linux: igualdad de GAT técnico con tipos especiales, presupuesto cero de Exacto, perfiles de generación sin referencia, determinismo, conectividad, zonas protegidas, roundtrip de biblioteca, rechazo de datos corruptos, perfiles duplicados y rutas inválidas, cambio de huella. Los tests previos de campo, roca, vías y auditoría se mantienen. La integración visual y la carga real de modelos desde el perfil requieren comprobar el ejecutable Windows y los GRF autorizados.

## Planificador semántico (v3.711)

Las pruebas visuales de v3.710 mostraron que la cobertura y la conectividad no bastan: el algoritmo exterior de parcelas rectangulares producía campos y ciudades prácticamente idénticos. El generador unificado ahora utiliza `HroPlanSemantic.h`, conservando los tres modos y el constructor nativo:

- **Libre / paisaje natural:** campo de ruido continuo a tres escalas, espina de acceso sinuosa y crecimiento por prioridad de una única región. Sin particiones rectangulares repetidas. Mantiene el objetivo de cobertura y la búsqueda acotada de originalidad; el umbral inicial sugerido para referencias exteriores es 55 % (antes 65 %), ajustable y nunca reducido automáticamente durante la búsqueda.
- **Libre / pueblo o ciudad:** plaza central, avenidas radiales, anillo irregular y crecimiento conectado. Los solares bloqueados tienen su propio rol y pueden albergar modelos medidos. La mezcla de suelos transitables se limita al material principal para no producir manchas urbanas incoherentes; el material de solar puede elegirse explícitamente.
- **Libre / interior o castillo:** salón central, alas y habitaciones de tamaño variable conectadas por corredores. Sigue sin generar una arquitectura completa con puertas, murallas, escaleras o cambios de planta funcionales.
- **Libre / mina y cueva:** mantiene el planificador de cavernas anterior y sus reglas de vías, con anotación de depresiones líquidas si hay material disponible. No se conectan vías automáticamente ni se generan puentes.
- **Exacto y adaptativo:** conservan la interpretación del minimapa. Ahora se pueden admitir explícitamente regiones independientes; en ese caso el presupuesto de modificación de GAT es cero. El validador exige preservar todas las celdas y el número de regiones. No se crean scripts de warp: deben configurarse y probarse en el emulador.
- El bioma es independiente. Templado permite zonas de vegetación; volcánico, helado y árido no añaden árboles por defecto. El material y la iluminación dependen de la referencia o de la selección del usuario. No es una red neuronal ni una clasificación infalible. La detección automática de ciudad y líquidos usa evidencia de nombres y geometría (incluidos algunos tokens coreanos); si no hay evidencia concluyente, se debe elegir la función y el material en el diálogo.
- El agua/lava es una **superficie estática texturizada**, bloqueada y deprimida, no el agua animada del RSW ni un fluido simulado. No transforma un modelo desconocido en una estructura real.

### Solares, vegetación y perfiles

Se capturan muestras adicionales de modelos estáticos grandes en suelo observado y aproximadamente nivelado, con evidencia de colisión, limitadas a una caja medida de hasta 180 × 180 unidades. Los nombres ayudan a identificar vegetación y edificios; las formas anchas y mayoritariamente bloqueadas sin nombre concluyente son candidatas de solar, no edificios certificados. La reserva exige que toda la huella, más margen, esté en una zona semántica bloqueada compatible; no consume presupuesto de GAT y se aplana la base antes de construir terreno. Se mantienen los límites de colisión, relieve y las comprobaciones de ensamblajes y vías anteriores. El informe indica cuántos modelos de solar se aprendieron y colocaron.

`HROKN2` amplía el perfil con función, bioma, textura líquida y hasta 32 observaciones de modelos de solar dentro del límite total de 96. Se leen también los archivos HROKN1 sin convertirlos ni sobrescribirlos. Se conserva la validación de rutas, límites, huellas y recursos montados. No almacena mapas, mallas ni posiciones de origen. Los conjuntos complejos, vías y luz global siguen requiriendo referencia abierta.

### Rendimiento y validación

El planificador emplea búsqueda heurística determinista en C++ (cola de prioridad y puntuación de candidatos), sin descargar pesos ni llamar a servicios. Python sigue auditando GAT/GND con NumPy/SciPy y detectando hardware. El informe separa tiempo de planificación del de construcción. En el ensayo sintético de 200 × 200 GND, una referencia de 56 % de cobertura produjo 54 % y 60 % de diferencia, con una región conectada, en unos 130–170 ms en el entorno Linux de desarrollo. No es una comparación de calidad visual ni una medida del PC del usuario. Las pruebas nuevas cubren determinismo, cobertura, conectividad, separación urbano/natural, roles, huellas bloqueadas, conservación de GAT en líquido y compatibilidad de perfiles. Queda por verificar el render, los modelos reales y la jugabilidad en Windows con recursos autorizados.

La IA neuronal gratuita local podría servir más adelante para clasificar materiales y modelos a partir de ejemplos etiquetados propios, pero se evita añadir un modelo sin datos de entrenamiento, licencia verificada ni evidencia de que reduzca el tiempo de generación; no se necesita GPU para esta fase.
