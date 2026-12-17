# Worship Hub — monorepo

Ingeniería inversa de solo lectura sobre Roblox, empaquetada como una base de
código única: **un núcleo PE portable**, **un backend de proceso aislado tras el
driver**, **aplicaciones pequeñas con una sola responsabilidad** y un **módulo
Luau** que consume el resultado.

El repositorio nace de consolidar tres entregas (`vnc-v0`, `vnc-v0-offline-clean`
y `duels`). Los ZIP originales quedan intactos en
[`archive/original/`](archive/original) para trazabilidad.

## Mapa del repositorio

| Ruta | Qué es | Se compila |
| --- | --- | --- |
| [`libs/vnc-proto`](libs/vnc-proto) | Contrato binario usuario ↔ driver (IOCTL). | header-only |
| [`libs/vnc-core`](libs/vnc-core) | Núcleo portable: `IReader`, parser PE, firmas, contrato de offsets, SHA-256. | Linux/macOS/Windows |
| [`libs/vnc-live`](libs/vnc-live) | Backend Windows: cliente del driver y `ProcessReader` sobre `IReader`. | Windows |
| [`libs/vnc-game`](libs/vnc-game) | Resolver de DataModel/VisualEngine y estructuras de jugador, rig, aim y trigger. | todas |
| [`driver/`](driver) | Driver WDM `VncDrv`: `Read`, `Write`, `ModuleBase`. | Windows (WDK) |
| [`apps/dumper`](apps/dumper) | CLI: valida un PE, calcula fingerprint, exporta/revalida el JSON de offsets. | todas |
| [`apps/pe-inspector`](apps/pe-inspector) | Visor ImGui de un PE local o de un proceso vivo. | Windows |
| [`apps/overlay-demo`](apps/overlay-demo) | Overlay DirectComposition de referencia (escena sintética, sin driver). | Windows |
| [`apps/launcher`](apps/launcher) | Launcher Win32 "Worship": HWID + licencia + copia del loader. | Windows |
| [`modules/duels`](modules/duels) | Módulo Luau (ESP/aim/hitbox/UI) y su bundler. | executor |
| [`tests/`](tests) | Suite offline del núcleo + asserts del protocolo. | todas |
| [`docs/`](docs) | Arquitectura, build, protocolo, offsets, seguridad, migración, [capturas de UI](docs/UI.md). | — |

## Reglas de diseño

1. **Una sola fuente de verdad.** El conocimiento PE (validación, secciones,
   firmas, SHA-256, offsets) vive solo en `vnc-core` y se reutiliza vía
   `vnc::IReader`. Archivo y proceso son dos *implementaciones* del mismo
   contrato, nunca dos copias del parser.
2. **La plataforma se inyecta, no se asume.** Todo lo Windows está en `vnc-live`,
   `driver/` y las apps Win32. `vnc-core` compila y se testea en Linux.
3. **Contratos versionados.** El JSON de offsets lleva `schema: 1` y fingerprint;
   el IOCTL lleva `magic` + `ver`. Cambiar el layout exige subir la versión y
   documentarlo en [`docs/PROTOCOL.md`](docs/PROTOCOL.md).
4. **Apps finas, librerías gruesas.** Ninguna app reimplementa lógica: solo
   orquestación, presentación y políticas propias de la app.
5. **Fallar cerrado.** Todo rango se valida contra el tamaño del lector; todo
   parseo devuelve `bool` + mensaje, sin excepciones cruzando la API pública.

## Compilar

```bash
cmake --preset linux-core
cmake --build --preset linux-core
ctest --preset linux-core
```

En Windows: `cmake --preset windows-x64` y `cmake --build --preset windows-x64`.
Detalles, requisitos y opciones en [`docs/BUILD.md`](docs/BUILD.md).

## Estado

El árbol compila en Linux y las 9 suites pasan. La capa Windows se compiló de
forma cruzada con Clang/MinGW y el launcher enlaza completo; el driver aún no se
ha construido con MSVC/WDK real. Detalle honesto en
[`docs/STATUS.md`](docs/STATUS.md).

## Licencia

MIT — ver [`LICENSE`](LICENSE).
