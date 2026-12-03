# Código Crítico (C++ / GDExtension)

Arena survivor incremental en 3D, estilo Vampire Survivors. Todo el juego está
escrito en **C++ puro** con **godot-cpp** (GDExtension): no hay ni un script GDScript.
Las escenas `.tscn` solo contienen un nodo raíz cuyo tipo es una clase C++.

## Cómo abrirlo

1. Abre **Godot 4.3 o superior** e importa `project/project.godot`.
2. Pulsa **F5**.

Las librerías ya están compiladas en `project/bin/` para Linux y Windows (x86_64).
Los algoritmos y estructuras de datos de DeSiGNAR se incluyen como submódulo:
clona el repositorio con `git clone --recurse-submodules` o ejecuta
`git submodule update --init --recursive` antes de compilar.

## Cómo compilar

Requisitos (ya instalados en este WSL): `scons`, `g++` y `g++-mingw-w64-x86-64-posix`.

```bash
./build.sh            # Linux, debug
./build.sh windows    # Windows .dll, debug
./build.sh all        # Linux + Windows, debug + release
```

`godot-cpp/` es la rama `godot-4.3-stable`; la extensión funciona en Godot 4.3 y posteriores.

## Flujo de pantallas

| Escena | Clase C++ | Qué hace |
|---|---|---|
| `scenes/main_menu.tscn` | `MainMenu` | Inicio: **Crear partida**, **Cargar partida**, ranking |
| `scenes/register.tscn` | `RegisterScreen` | Crea una partida con nombre o alias propio |
| `scenes/load_game.tscn` | `LoadGameScreen` | Carga o elimina una partida guardada |
| `scenes/game.tscn` | `Game` | La partida |
| `scenes/game_over.tscn` | `GameOverScreen` | Fin del juego, puntaje total, **Reintentar** / **Menú Principal** |
| `scenes/ranking.tscn` | `RankingScreen` | Los 10 mejores: nombre + puntaje |

Al morir en la arena, `Game::on_player_died()` llama a `GameData::add_run_result()`, que empareja
el nombre registrado con el puntaje final, lo inserta ordenado en el ranking y lo
guarda en `user://ranking.json`, compartido por todas las partidas. Los récords e
historial personal se guardan por separado en `user://save_slot_<id>.json`;
`user://save_slots.json` mantiene el listado de partidas. Los núcleos solo existen
dentro de la partida: cada partida nueva empieza con cero, las compras usan solo
los núcleos recogidos en esa partida y el saldo sin gastar se pierde al morir.
El campo de núcleos de los archivos de guardado antiguos se ignora y se elimina
cuando el archivo se vuelve a guardar. Las mejoras elegidas al subir de nivel
también pertenecen solo a esa partida y se reinician al morir. Perder contra el
jefe elimina los núcleos reunidos en la partida actual y devuelve al jugador con
la mitad de vida.
El ranking solo conserva la mejor partida de cada jugador; al eliminar una partida
también se elimina su entrada del ranking. Las posiciones mantienen el orden por
puntaje, tiempo, nivel y bajas.
El guardado anterior `user://save.json` se migra automáticamente a una partida.
El ranking usa `merge_sort` de DeSiGNAR al cargar, ordenando por puntaje, tiempo,
nivel y bajas. Las estadísticas históricas por jugador se indexan con
`HashMap<std::string, size_t>` y se muestran en la pantalla de ranking.
Al crear una partida con un nombre ya guardado (sin distinguir mayúsculas),
se pide confirmación antes de reiniciar ese progreso; cancelar conserva la partida
y sobrescribir no elimina sus resultados del ranking compartido.

**Puntaje** = bajas × 10 + élites × 150 + segundos × 2 + (nivel − 1) × 25.

## Controles

- **WASD / flechas**: moverse
- **Espacio / Shift**: impulso (invulnerable un instante, 2,5 s de recarga)
- **Esc / P**: pausa
- **1–9** o ratón: elegir una mejora al subir de nivel; también se puede omitirla
- Disparo automático al enemigo más cercano

## Árboles de mejoras (al subir de nivel)

Cada subida muestra las ramas **Armamento**, **Chasis** y **Sistemas**. Todas las
mejoras, incluidas las base y los desbloqueos, dan una ventaja y aplican una
penalización leve a otro atributo. Por ejemplo, aumentar el daño puede reducir la
vida máxima, y reforzar el chasis puede reducir la velocidad. La descripción de cada
nodo aparece al pasar el cursor e incluye el nombre, los efectos, el precio y el nivel
actual. Al completar las mejoras base se abren afinidades excluyentes. Se ampliaron
las ramas con afinidad de precisión y munición especializada en Armamento, armadura
reactiva y placas de absorción en Chasis, y una red de misiles con carga mejorada
en Sistemas. Cada nodo aplica su ventaja y penalización al jugador. Las compras
cuestan núcleos de la partida; se pueden comprar varias mejoras seguidas y pulsar
**Terminar compras** para cerrar el árbol. Si no alcanza el saldo, las compras
quedan deshabilitadas y se puede terminar la selección. Cada núcleo recogido
muestra un aviso; el HUD enseña solo el saldo disponible de la partida. La ventana
muestra el árbol y sus controles sin desplazamiento con la rueda del ratón.

## Enemigos

Insecto (básico), **avispa** (rápida y frágil), **escarabajo** (lento y blindado),
**escupidor** (dispara ácido a distancia) e insecto **élite** cada minuto.
El puntaje desbloquea variantes adicionales en 250, 500 y 750 puntos: veloz,
blindada y demoledora. DeSiGNAR `RandomizedTree` mantiene el conjunto desbloqueado;
la selección de cada aparición se pondera explícitamente. Las variantes modifican
estadísticas, escala y tinte del modelo existente, también para élites y el jefe.
Al llegar a 1000 puntos se abre una brecha en una zona sin enemigos cercana. Entrar
teletransporta al jugador a un duelo aislado contra el jefe y detiene las oleadas.
El duelo ocurre dentro de una arena cuadrada de aproximadamente 38 x 38 unidades
jugables, rodeada por muros luminosos. Los limites restringen el movimiento del
jugador y del jefe, incluido el impulso, para evitar que salgan del area. La
victoria entrega 100 nucleos y devuelve al jugador a la arena principal.

## Código (`src/`)

| Archivo | Contenido |
|---|---|
| `register_types.cpp` | Punto de entrada: registra las clases en Godot |
| `game.h/.cpp` | Mundo, oleadas, árboles de mejoras, variantes, brecha/jefe, armas y render |
| `batch.h/.cpp` | Dibujo por lotes con MultiMesh |
| `player.h/.cpp` | Soldado: modelo, animación, vida, escudo, impulso |
| `hud.h/.cpp` | Interfaz en partida, subida de nivel y pausa |
| `screens.h/.cpp` | Menú, creación/carga de partidas, game over y ranking |
| `game_data.h/.cpp` | Guardado, núcleos, ranking y teclas |
| `ui_util.h/.cpp` | Tema y piezas de interfaz compartidas |
| `mesh_util.h/.cpp` | Primitivas y materiales |

## Rendimiento

En la versión GDScript cada enemigo era un nodo con ~20 `MeshInstance3D`.
Ahora enemigos, balas, cristales y efectos son structs en vectores contiguos y se
dibujan con 7 MultiMesh (una llamada de dibujo cada uno), con un grid espacial
reconstruido cada frame para las colisiones. El límite subió de 180 a 320 enemigos.
La búsqueda espacial usa el `QuadTree` de DeSiGNAR. Para comparar la grilla de
referencia con el árbol, inicia el juego con `CC_SPATIAL_INDEX=grid`; el valor
predeterminado es `quadtree`. Usa el profiler de Godot bajo la misma escena y
duración para comparar ambos backends.

## Balance rápido

- Oleadas, variantes y jefe: `Game::update_spawning()`, `Game::spawn_enemy()` y `Game::update_breach()`
- Mejoras: `Game::SKILLS` y `Game::apply_skill()`

## Modo demo (para pruebas)

`CC_AUTOPLAY=1 godot --path project res://scenes/game.tscn` hace que el soldado
camine solo, compre las mejoras que puede pagar, omita las que no y entre
automáticamente a la brecha; con `CC_AUTOPLAY=god` además no muere.
