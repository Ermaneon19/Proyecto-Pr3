# Analisis de requisitos de Programacion 3

## Proposito del documento

Este informe compara los requisitos recibidos del profesor con el estado actual
de **Codigo Critico** y propone como avanzar usando estructuras de datos de
**DeSiGNAR** de forma justificada.

El analisis distingue entre:

- **Implementado:** existe en el codigo actual.
- **Parcial:** hay una base util, pero falta que la estructura resuelva la
  operacion solicitada.
- **Propuesto:** es trabajo futuro; todavia no se debe presentar como
  implementado.

Este documento es un analisis, no una confirmacion de que las propuestas ya se
encuentren programadas.

## 1. Resumen ejecutivo

| Requisito | Estado actual | Evaluacion |
|---|---|---|
| A. Mejoras excluyentes por sesion | Arbol general de DeSiGNAR con ramas, requisitos y elecciones excluyentes | **Parcialmente cubierto.** La estructura y el bloqueo existen; falta formalizar mejor el alto impacto porcentual y comprobar que la informacion de cada nodo coincida con su efecto real. |
| B. Aparicion y escalado de enemigos | `RandomizedTree` almacena variantes desbloqueadas; otro codigo elige la variante con pesos fijos | **Parcialmente cubierto.** El arbol no controla las probabilidades dinamicas. |
| C. Objetos pasivos por categoria | Hay experiencia, nucleos y curacion; no hay catalogo de objetos pasivos ni inventario de objetos | **Pendiente.** Se puede agregar con un catalogo indexado, jerarquia de categorias y un inventario de pasivas activas. |

El proyecto ya utiliza DeSiGNAR en varias tareas reales: `MTreeNode` para el
arbol de mejoras, `RandomizedTree` para las variantes desbloqueadas, `QuadTree`
para consultas espaciales, `DynArray` y `merge_sort` para el ranking, y
`HashMap` para el indice de estadisticas de jugadores.

La idea del requisito central no deberia interpretarse como "usar un arbol para
todo". Cada estructura debe corresponder a las operaciones necesarias. Por
ejemplo, las entidades que se actualizan en cada frame se benefician de estar
en arreglos contiguos; convertir cada lista en un arbol no mejoraria
automaticamente el juego ni haria mas correcta la solucion.

## 2. A. Mejoras por sesion con decisiones excluyentes

### Estado actual

El juego construye un arbol general con tres categorias:

- Armamento
- Chasis
- Sistemas

Las mejoras se conectan mediante un identificador de padre. El arbol se
construye con `Designar::MTreeNode<int>` en `Game::build_skill_tree()`. La
interfaz recorre esa estructura para mostrar los nodos y sus relaciones.
`Game::skill_unlocked()` comprueba los requisitos de los padres y
`Game::skill_branch_closed()` determina si una alternativa fue cerrada.

Algunas mejoras forman grupos excluyentes. Si el jugador compra una alternativa
de un grupo, las otras alternativas de ese grupo dejan de estar disponibles.
Las mejoras del arbol pertenecen a la partida actual y no se guardan como
progreso permanente.

### Que cumple y que falta

**Ya esta presente:**

- Hay una jerarquia visible y no una lista plana de mejoras.
- Algunos nodos requieren completar un nodo anterior.
- Las alternativas de una afinidad pueden bloquearse de forma irreversible
  durante la partida.
- Varias mejoras combinan una ventaja con una penalizacion.

**Conviene mejorar o verificar:**

- El requisito pide que las primeras mejoras de cada rama tengan aumentos
  porcentuales. Por ejemplo, la mejora inicial actual de Chasis aumenta la vida
  maxima en una cantidad fija por nivel, no en un porcentaje.
- El requisito enfatiza decisiones de alto impacto. Algunas mejoras actuales
  son aumentos acumulativos pequenos; las decisiones principales deberian
  expresar estilos de juego distintos, con sacrificios evidentes.
- El arbol de DeSiGNAR representa la jerarquia, pero no aplica automaticamente
  las exclusiones. Las reglas se encuentran en la logica de `Game`. Esto puede
  ser correcto, pero hay que explicarlo y comprobar que la estructura y esas
  reglas no se contradigan.
- Los textos descriptivos y los efectos del jugador se definen en lugares
  distintos. Conviene verificar que cada descripcion explique fielmente el
  cambio numerico aplicado.

### Como trabajaria este requisito

1. Definir para cada rama una mejora inicial porcentual y comun.
2. Despues de completar esa base, ofrecer dos o mas afinidades de alto impacto.
3. Cada afinidad debe dar una ventaja y una penalizacion cuantificables.
4. Elegir una afinidad debe cerrar sus alternativas y todos sus descendientes
   alternativos hasta que termine esa sesion.
5. Registrar la decision en el estado de la partida; no reconstruirla a partir
   del texto de la interfaz.
6. Mostrar en el arbol que nodos estan disponibles, adquiridos o cerrados, y
   documentar los requisitos de cada uno.

Por ejemplo, una afinidad de armamento podria priorizar mucho el dano y reducir
la cadencia; otra podria priorizar la cadencia y reducir el dano por proyectil.
El ejemplo solo ilustra el tipo de trade-off: los valores definitivos se
deberian ajustar y probar en el juego.

### Por que `MTreeNode`

`MTreeNode` es un arbol general: cada nodo puede tener cero, uno o varios hijos.
Eso corresponde naturalmente a ramas con requisitos y bifurcaciones. Permite
recorrer descendientes para construir la interfaz, presentar el progreso y
consultar que nodos siguen dentro de una rama.

Un arbol binario de busqueda no seria una mejor eleccion aqui: no se necesita
ordenar las mejoras por una clave ni buscar rangos numericos. Lo importante es
la relacion padre-hijo y la posibilidad de tener varias alternativas, que es
precisamente lo que expresa un arbol general.

La estructura no reemplaza las reglas del juego: el codigo debe seguir
comprobando los requisitos, el costo, el nivel maximo y los bloqueos antes de
aceptar una compra.

## 3. B. Aparicion y escalado de enemigos

### Estado actual

El juego tiene dos decisiones relacionadas, pero distintas:

1. `spawn_enemy()` elige un tipo base de enemigo, como avispa, escarabajo o
   escupidor, usando condiciones y probabilidades dependientes del tiempo.
2. `unlocked_variants` registra las variantes desbloqueadas. Al alcanzar ciertos
   puntajes se insertan variantes en un `Designar::RandomizedTree<int>`. Luego
   `choose_enemy_variant()` hace un sorteo ponderado por separado.

El peso actual de la variante normal es 6 y el de cada variante adicional es 2.
Si se desbloquea una sola variante, los pesos implican 75% normal y 25% de esa
variante. Con dos variantes desbloqueadas, son 60% normal y 20% para cada una.
Con las tres desbloqueadas, son 50% normal y aproximadamente 16,7% para cada
variante.

Los desbloqueos se basan en puntajes de 250, 500 y 750. Como el puntaje tambien
incluye el tiempo sobrevivido, no son umbrales de tiempo puros: las bajas, los
enemigos elite y el nivel tambien pueden hacer que se alcancen antes.

El tiempo ya afecta el juego de otras maneras. Por ejemplo, modifica la vida
base, la velocidad de los enemigos, la cantidad por oleada y el intervalo de
aparicion. Estos escalados estan en la logica de oleadas y de `spawn_enemy()`;
no los calcula el `RandomizedTree`.

### Una distincion importante sobre el arbol aleatorizado

Un `RandomizedTree` no hace que cada llamada a `select(i)` sea aleatoria. La
estructura mantiene un arbol binario de busqueda balanceado en promedio y
permite seleccionar el elemento de posicion ordenada `i`. El indice `i` debe
elegirse aleatoriamente por separado si se quiere un resultado aleatorio.

En la implementacion actual, el arbol registra que variantes existen. El sorteo
y sus pesos estan en una rutina aparte. Por eso es mas preciso describir la
integracion actual como **arbol para variantes desbloqueadas y sorteo ponderado
separado**, no como un arbol que ya calcula las probabilidades dinamicas.

### Estructura recomendada

Para satisfacer literalmente el requisito, se recomienda un **arbol
aleatorizado ponderado**, basado en el `RandomizedTree` de DeSiGNAR y aumentado
con el peso acumulado de cada subarbol.

Cada nodo guardaria, conceptualmente:

- La variante o nivel de dificultad que representa.
- El peso propio de esa opcion.
- La suma de pesos de todos los nodos de su subarbol.

Para elegir un enemigo:

1. Calcular el peso total almacenado en la raiz.
2. Sortear un entero uniforme entre cero y ese total menos uno.
3. Comparar el numero con la suma del subarbol izquierdo y el peso del nodo
   actual.
4. Descender a la izquierda, seleccionar el nodo o continuar a la derecha.

Asi, si una variante tiene peso `w` y el peso total es `W`, su probabilidad es
`w / W`. Una variante dificil puede tener un peso que crezca mas rapido con el
progreso y, por lo tanto, aumentar su probabilidad de aparicion.

Como ejemplo ilustrativo —no como balance ya decidido— se podria definir un
progreso `p` entre 0 y 1:

```text
p = limitar(puntaje / puntaje_maximo, entre 0 y 1)
peso_normal = 100
peso_veloz = 10 + 10 * p       si esta desbloqueada; de lo contrario, 0
peso_resistente = 6 + 18 * p   si esta desbloqueada; de lo contrario, 0
peso_fuerte = 3 + 25 * p       si esta desbloqueada; de lo contrario, 0
```

Los valores son solo un ejemplo para mostrar como expresar una progresion.
Habria que probarlos y ajustarlos. Se puede usar tiempo, puntaje, nivel u otra
medida de avance, pero conviene elegir una medida principal y explicar por que.
El progreso puede actualizar los pesos al comenzar una oleada o cuando se
alcanza un hito, en lugar de reconstruir el arbol cada frame.

La probabilidad y las estadisticas son dos partes separadas:

- **Probabilidad:** que variante se selecciona.
- **Escalado:** cuanta vida, velocidad o dano tiene esa variante cuando aparece.

Se puede almacenar en el arbol una opcion que combine `tipo + variante + nivel`
si se quiere que tambien decida un rango de crecimiento, o se puede seleccionar
la variante y despues aplicar una formula de estadisticas. La segunda opcion
suele ser mas sencilla de explicar y balancear.

### Por que un arbol ponderado y cuando no conviene

Con `n` opciones, la seleccion y actualizacion de un arbol balanceado con suma
de pesos puede realizarse en `O(log n)` esperado y requiere `O(n)` nodos. Es
util cuando el catalogo de enemigos crece, se desbloquean opciones durante la
partida o sus pesos cambian con el progreso.

DeSiGNAR ya ofrece `RandomizedTree` y `Treap`, pero sus tipos disponibles no
mantienen directamente sumas de pesos acumulados por subarbol. Para obtener la
seleccion descrita se tendria que ampliar una de esas estructuras con esa
metadata y actualizarla correctamente en inserciones, eliminaciones y
rotaciones/uniones.

Con solo cuatro variantes, un arreglo y un sorteo lineal por pesos seria mas
simple y probablemente mas rapido en la practica. Si el profesor exige que el
arbol tenga un papel funcional central, el arbol ponderado es la propuesta mas
clara para justificar. Una alternativa inicial usando el `RandomizedTree`
existente es insertar varias copias de cada variante segun su peso y seleccionar
una posicion aleatoria; la probabilidad seria proporcional a la cantidad de
copias, pero el espacio crece con la suma de pesos y resulta menos adecuado
cuando hay muchas opciones o pesos grandes.

La decision que se debe explicar en la revision es, por tanto:

- **Solucion simple para pocos tipos:** arreglo con sorteo ponderado.
- **Solucion orientada al requisito y escalable:** arbol aleatorizado
  ponderado con suma de pesos de subarbol.
- **Lo que ya existe:** conjunto de desbloqueos en `RandomizedTree` y sorteo
  lineal con pesos fijos.

## 4. C. Objetos de partida con pasivas

### Estado actual

El juego recoge experiencia, nucleos y curacion. Estos elementos son valores
distintos de `Pickup`, pero no forman un catalogo de objetos pasivos. Las armas
y mejoras de nivel aumentan estadisticas o activan habilidades, pero no hay una
coleccion de objetos adquiridos con rarezas, categorias y acumulaciones.

Por tanto, el sistema de objetos que pide el profesor aun no esta implementado.

### Diseno de datos recomendado

#### Catalogo: `HashMap<ItemId, ItemDef>`

El catalogo puede indexarse por un identificador estable de objeto. La
definicion podria contener nombre, categoria, rareza, efecto, magnitud, limite
de acumulacion y condiciones de aparicion.

`Designar::HashMap` permite encontrar la definicion por identificador con costo
promedio cercano a `O(1)`. Esto resulta util cuando se recoge un objeto: el juego
puede consultar rapidamente que efecto representa su ID sin buscar en todo el
catalogo.

El catalogo es la fuente de definiciones; no debe confundirse con el inventario
de un jugador. Guardar la definicion una sola vez evita duplicar nombres y
efectos en cada partida.

#### Categorias y rangos: `MTreeNode`

Otra estructura `MTreeNode` puede organizar el catalogo de forma jerarquica,
por ejemplo:

```text
Objetos
|-- Ataque
|   |-- Comun
|   |-- Raro
|   `-- Epico
|-- Defensa
|   |-- Comun
|   |-- Raro
|   `-- Epico
`-- Utilidad
    |-- Comun
    |-- Raro
    `-- Epico
```

Las hojas pueden referirse a IDs del catalogo. El arbol sirve para representar
las relaciones de categoria y rareza; el `HashMap` sigue siendo el indice para
recuperar la definicion concreta.

Esta separacion es util porque la jerarquia se recorre para elegir o mostrar
grupos, mientras que la busqueda de un objeto individual se hace por ID. Un
arbol ordenado por ID no representaria tan claramente las categorias.

#### Seleccion del objeto

El origen del botin puede restringir las categorias elegibles. Despues se
selecciona la rareza y finalmente el objeto de esa categoria/rareza. Si la
probabilidad de rareza depende del progreso o hay muchas opciones, se puede
reutilizar el arbol ponderado descrito para los enemigos.

Por ejemplo, una fuente de defensa podria elegir solo objetos defensivos; la
probabilidad de rareza rara o epica podria crecer al avanzar la partida. Los
pesos y restricciones deben estar definidos en datos y ser comprobables, no
escondidos en varios condicionales.

#### Inventario activo: `HashMap<ItemId, InventoryStack>`

Para pasivas que se acumulan, el inventario puede guardar el ID y la cantidad o
nivel de acumulaciones. Un `HashMap` permite comprobar rapidamente si el jugador
ya tiene un objeto, aumentar sus acumulaciones y respetar el limite definido.
Para objetos unicos, se puede usar un conjunto o representar la presencia con
un valor booleano.

Al recoger un objeto, el flujo seria:

1. Buscar su definicion en el catalogo por ID.
2. Validar que la categoria y la rareza sean correctas.
3. Consultar el inventario y verificar el limite de acumulacion.
4. Registrar el objeto adquirido.
5. Aplicar su pasiva o recalcular las estadisticas a partir del inventario.

Si la interfaz necesita mostrar los objetos en el orden en que se obtuvieron,
una secuencia como `Designar::DynArray` puede guardar ese orden, mientras el
`HashMap` se mantiene como indice de acceso. No hace falta esa secuencia si el
juego solo necesita comprobar efectos y no muestra un inventario ordenado.

## 5. Otras mecanicas y estructuras existentes

| Mecanica | Estructura actual | Por que es apropiada |
|---|---|---|
| Buscar enemigos cercanos, apuntar y consultar zonas | `Designar::QuadTree` | Divide el plano en regiones y permite descartar zonas que no intersectan la consulta. Es util para consultas espaciales locales sin comparar siempre contra todos los enemigos. |
| Backend espacial alternativo | Grilla propia | Permite comparar el arbol con una solucion mas simple. Una grilla puede ser mas rapida en distribuciones regulares, pero depende de elegir celdas y mantenerlas. |
| Ranking | `Designar::DynArray` y `merge_sort` | El ranking necesita ordenar resultados completos usando varios criterios. Merge Sort da complejidad `O(n log n)` y permite expresar un comparador personalizado. |
| Estadisticas por jugador | `Designar::HashMap` hacia indices de un vector | La clave es el nombre normalizado y la operacion frecuente es localizar rapidamente su registro. El vector conserva los registros; el HashMap evita recorrerlos para cada consulta. |
| Arbol de mejoras | `Designar::MTreeNode` | Las decisiones tienen padres, descendientes y multiples ramas, no una secuencia lineal. |
| Proyectiles, enemigos, pickups y efectos | `std::vector` | La simulacion recorre estas colecciones continuamente. El almacenamiento contiguo favorece el acceso secuencial y en varios casos se eliminan elementos con compactacion por intercambio. Un arbol no seria mejor para recorrer todos los elementos en cada frame. |
| Guardados y partidas | Vectores y archivos JSON | El numero de perfiles suele ser pequeno y se recorren para mostrar o seleccionar partidas. Un indice adicional podria ser innecesario hasta que el volumen de perfiles lo justifique. |
| Oleadas actuales | Temporizadores y formulas | Hay pocos eventos programados. Una cola de prioridad tendria sentido si se incorporaran muchos eventos futuros independientes que deban ejecutarse en orden de tiempo; no es necesaria solo para un temporizador de oleada. |

El uso de `QuadTree` es especialmente facil de justificar porque el juego realiza
consultas locales: enemigo mas cercano, impactos, explosiones, drones y busqueda
de espacio para la brecha. La estructura identifica candidatos; el codigo aun
comprueba la distancia exacta antes de aplicar el efecto.

El uso de vectores tambien es justificable. En una actualizacion por frame se
debe visitar gran parte de los enemigos o proyectiles, por lo que un indice de
busqueda ordenada no aporta necesariamente una mejora. La estructura correcta
depende de la operacion dominante, no de que sea un arbol.

## 6. Plan sugerido de trabajo

### Etapa 1: formalizar el arbol de mejoras

- Documentar las ramas, los requisitos, los costos, las penalizaciones y las
  condiciones de cierre.
- Definir cuales son las decisiones principales de alto impacto.
- Asegurar que la primera mejora de cada rama tenga el aumento porcentual
  solicitado.
- Verificar cada descripcion contra el cambio real de estadisticas.
- Probar que una eleccion excluyente no se pueda revertir dentro de la partida.

### Etapa 2: hacer que el arbol controle el sorteo de enemigos

- Decidir si el progreso sera tiempo, puntaje, nivel o una combinacion explicita.
- Definir umbrales de desbloqueo y pesos de las variantes.
- Separar probabilidad de aparicion de los multiplicadores de estadisticas.
- Elegir entre el arreglo simple y el arbol ponderado segun el requisito de
  evaluacion.
- Si se elige el arbol, implementar y probar las sumas de peso por subarbol,
  manteniendo correctamente el balanceo aleatorizado de DeSiGNAR.
- Comprobar experimentalmente que las probabilidades observadas se aproximen a
  las definidas y que la participacion de enemigos dificiles aumente con el
  progreso.

### Etapa 3: disenar objetos pasivos

- Definir categorias, rarezas, efectos y limites de acumulacion.
- Construir el catalogo indexado por ID y su jerarquia de categorias.
- Definir que fuentes de botin pueden producir cada categoria.
- Implementar el inventario de objetos activos y la aplicacion de sus pasivas.
- Verificar que recoger el mismo objeto respete el limite de acumulacion y no
  aplique accidentalmente el efecto mas veces de las permitidas.

### Etapa 4: documentar y validar

- Para cada estructura, escribir que operacion resuelve y por que se eligio.
- Diferenciar con claridad las estructuras actuales de las propuestas.
- Agregar pruebas centradas en los requisitos: bloqueo irreversible, distribucion
  de probabilidades, crecimiento con progreso, limites de acumulacion y efectos
  de pasivas.
- Medir rendimiento solo donde exista una comparacion relevante, como
  `QuadTree` frente a grilla o sorteo lineal frente a arbol ponderado con un
  catalogo suficientemente grande.

## 7. Conclusion

Codigo Critico ya aplica estructuras de DeSiGNAR a problemas concretos: un
arbol general para mejoras, un arbol aleatorizado para el conjunto de variantes,
un QuadTree para consultas espaciales, Merge Sort para el ranking y un HashMap
para el indice de estadisticas.

Para cumplir plenamente los nuevos requisitos, el cambio conceptual principal
esta en la generacion de enemigos: actualmente el `RandomizedTree` registra
variantes, pero no calcula sus probabilidades dinamicas. La propuesta mas
completa es un arbol aleatorizado ponderado con sumas de subarbol, dejando claro
que esa capacidad tendria que anadirse a DeSiGNAR o implementarse como una
extension basada en sus arboles.

El sistema de objetos pasivos seria una mecanica nueva. Un catalogo con
`HashMap`, una jerarquia de categorias con `MTreeNode` y un inventario de
acumulaciones con `HashMap` asignan una estructura distinta a cada operacion:
buscar definiciones, recorrer categorias y consultar/actualizar posesiones.

La meta no es colocar arboles por todas partes, sino demostrar que cada
estructura resuelve una necesidad real del juego y que su costo y sus
operaciones estan tecnicamente justificados.

## Referencias del proyecto

- [Logica del juego](./src/game.cpp)
- [Tipos, estado y estructuras de la partida](./src/game.h)
- [Datos, ranking e indice de estadisticas](./src/game_data.cpp)
- [Definiciones de datos persistentes](./src/game_data.h)
- [Interfaz del arbol de mejoras](./src/hud.cpp)
- [Implementacion DeSiGNAR de RandomizedTree](./DeSiGNAR/include/randomizedtree.hpp)
- [Implementacion DeSiGNAR de Treap y RankedTreap](./DeSiGNAR/include/treap.hpp)
- [Implementacion DeSiGNAR de MTreeNode](./DeSiGNAR/include/mtreenode.hpp)
