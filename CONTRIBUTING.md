# Contribuir

## Antes de abrir un cambio

- Un cambio, un motivo. Si toca más de una capa, justifícalo.
- Ejecuta `cmake --preset linux-core && ctest --preset linux-core` y
  `python3 modules/duels/tools/build.py --check`.
- En Windows, `cmake --preset windows-x64` con `/W4 /WX`.

## Estilo

- Código e identificadores en inglés. La documentación de `docs/` en español.
- Sin comentarios en el código: nombres explícitos, tests y `docs/` explican.
  La única excepción es `--!nonstrict` en Luau y `#pragma`/`#include`.
- `clang-format` para C/C++ (`.clang-format`), tabuladores en Luau.
- Sin `using namespace` en cabeceras y sin dependencias nuevas sin justificar.

## Reglas por capa

- `vnc-core` no incluye `windows.h`.
- `vnc-live` no parsea PE.
- Las apps no reimplementan lógica de librería.
- Toda función pública devuelve `bool`/`std::optional`, nunca lanza.
- Todo rango se valida antes de leer.

## Contratos

- Cambiar `VNC_REQ` o un IOCTL: subir `VNC_VER`, actualizar
  `docs/PROTOCOL.md`, driver y `vnc-live` en el mismo commit.
- Añadir un `OffsetId`: al final, con nombre, en `kFields` y en el `ORDER` de
  `duels`. Reordenar exige justificarlo.
- Cambiar la forma del JSON de offsets: subir `schema` y mantener el lector
  anterior.

## Tests

- Un test por límite nuevo: borde, cero, desbordamiento, lector cerrado.
- Los fixtures son sintéticos y deterministas; nada de red.
- Un fallo corregido lleva su test de regresión.

## Commits

`area: resumen en imperativo` (p. ej. `driver: reject cross-session pids`).
Cuerpo con el qué y el porqué; el cómo está en el diff.
