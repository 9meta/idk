# vnc-game

Resolución del DataModel y estructuras de juego derivadas, todas en una capa
sobre `vnc::IReader` y `OffsetTable`.

| Header | Contenido |
| --- | --- |
| `resolver.hpp` | cadena `FakeDataModel → RealDataModel → VisualEngine`, hijos, nombres, clase, jugador local, personaje, primitiva, posición |
| `rig.hpp` | lectura de un rig: humanoid, vida, root, cabeza, origen |
| `snapshot.hpp` | listado acotado de jugadores con nombre, rig y distancia |
| `aim.hpp` | selección de objetivo por FOV/distancia/visibilidad y suavizado |
| `trigger.hpp` | disparo por radio y cooldown |
| `memory.hpp` | lecturas seguras y vectores de punteros |
| `types.hpp` | `Vector3`, `Point2`, `Box2`, `RigSnapshot`, `PlayerSnapshot` |

## Supuestos de ABI

Se documentan aquí y no se esconden en el código:

- Los globales (`FakeDataModel`, `RealDataModel`, `VisualEngine`) son punteros
  leídos en `module_base + offset`.
- `Children` es un vector embebido con `begin`/`end` en `+0x8`/`+0x10` y
  elementos de 8 bytes (`VectorLayout`).
- `Name` y el nombre de `ClassDescriptor` son objetos SSO
  (`vnc/sso_string.hpp`), con `read_cstring` como reserva.
- `Health` es un `float` y `MaxHealth` está `max_health_delta` bytes después.
- `Primitive + Position` son tres `float`.

Si el build cambia el layout, se ajustan `RigLayout`, `VectorLayout` y los
offsets; el resto no depende de ello.

## Límites

`ResolverLimits` acota hijos por instancia, nodos totales, profundidad y tamaño
de nombre. `read_pointer_vector` marca `truncated` en vez de reservar de más.

## Sin dependencias de plataforma

Compila en Linux y se testea contra memoria sintética (`tests/game_tests.cpp`).
