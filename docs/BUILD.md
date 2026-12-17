# Compilar

## Núcleo y tests (Linux/macOS)

Requisitos: CMake ≥ 3.24, Ninja, compilador C++20, OpenSSL (solo `libcrypto`).

```bash
cmake --preset linux-core
cmake --build --preset linux-core
ctest --preset linux-core
```

Salida en `out/build/linux-core`. Con ASan/UBSan:

```bash
cmake --preset linux-core -DVNC_SANITIZE=ON
```

## Windows

Requisitos: Visual Studio 2022 (C++ de escritorio), CMake ≥ 3.24. El inspector,
el overlay y el launcher usan DirectX 11 y Dear ImGui (FetchContent, tag fijado
en `VNC_IMGUI_TAG`); la primera configuración necesita red.

```bat
cmake --preset windows-x64
cmake --build --preset windows-x64 --config Release
ctest --preset windows-x64 -C Release
```

Solo consola, sin GUI ni red:

```bat
cmake -S . -B out/build/min -G "Visual Studio 17 2022" -A x64 -DVNC_BUILD_GUI=OFF
cmake --build out/build/min --config Release
```

## Driver

Requiere WDK y Developer Command Prompt:

```bat
cmake --preset windows-driver
cmake --build --preset windows-driver
driver\scripts\sign_load.bat
```

`testsigning` exige reinicio. Sin WDK, `VNC_BUILD_DRIVER` queda en `OFF` y el
resto compila igual.

## Opciones

| Opción | Defecto | Efecto |
| --- | --- | --- |
| `VNC_BUILD_TESTS` | `ON` | suite CTest |
| `VNC_BUILD_APPS` | `ON` | `vnc_dump` |
| `VNC_BUILD_GUI` | `ON` | inspector, overlay, launcher (solo Windows) |
| `VNC_BUILD_DRIVER` | `OFF` | `VncDrv` (MSVC + WDK) |
| `VNC_STRICT_WARNINGS` | `ON` | `/W4` o `-Wall -Wextra -Wpedantic -Wconversion…` |
| `VNC_WERROR` | `OFF` | warnings como errores |
| `VNC_SANITIZE` | `OFF` | ASan + UBSan (no MSVC) |

## Sin toolchain nativo

Con CMake y `zig` instalados se puede validar el núcleo en Linux:

```bash
CC="zig cc" CXX="zig c++" cmake -S . -B out/build/zig -G Ninja \
  -DVNC_BUILD_GUI=OFF -DVNC_WERROR=ON
cmake --build out/build/zig
ctest --test-dir out/build/zig
```

No sustituye a MSVC para la capa Windows.

## Problemas frecuentes

- **`cc1plus` ausente**: el GCC del sistema no trae frontend C++ (`gcc-c++`).
- **`FindOpenSSL` falla**: instala `libssl-dev` / `openssl-devel`.
- **ImGui tarda**: es una clonación superficial; en CI se cachea `_deps`.
- **`WDKContentRoot` no definido**: abre el Developer Command Prompt, no
  PowerShell normal. También puedes pasar `-DWDKContentRoot=...` y
  `-DWDK_VERSION=...`.
- **`MoveFileExW` falla al guardar offsets**: el JSON destino está abierto con
  bloqueo total por otro proceso.

## Verificado

Ver `docs/STATUS.md`: el árbol se escribió sin toolchain C++ en la máquina de
autoría; Linux/Windows deben confirmarse con los comandos de arriba.
