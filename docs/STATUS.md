# Estado de verificación

## Comprobado

### Linux (Clang 22 vía `zig cc`, CMake 4.5, Ninja)

- Configuración completa con `-DVNC_WERROR=ON`.
- Compilación sin warnings de `vnc-core`, `vnc-game`, `vnc_dump` y las 9 suites.
- `ctest`: **9/9 en verde**, incluidos límites de lector, PE, firmas, JSON,
  caché, SSO, resolver, rig, snapshot, aim, trigger y protocolo C.
- `modules/duels`: `tools/build.py --check` y build real; 0 `require`, 0
  `return` de nivel superior, pin SHA-256 funcionando.

El árbol no tiene toolchain MSVC/WDK en esta máquina, así que el compilador se
sustituyó por Clang/zig. Es una validación real de tipos y enlazado, **no** de la
capa Windows.

### Windows (Clang 22 cross, MinGW headers)

No sustituye a MSVC, pero valida tipos y enlaces de la capa Windows:

- `vnc-live`, `vnc_dump --pid`, `pe-inspector`, `overlay-demo` y las seis
  unidades del launcher compilan sin warnings con `-Wall -Wextra -Wconversion`.
- El launcher enlaza completo (`launcher.exe`); el inspector solo queda a falta
  de `d3dcompiler` en el sysroot de MinGW, no de código.
- Dear ImGui `v1.91.5` compila con los backends Win32/DX11 usados.

### Otros

- Revisión manual de rangos, desbordamientos y ciclos de vida.
- `VNC_REQ` de 32 bytes, asertado en C y C++.
- Contrato JSON: esquema, duplicados, fingerprint, atomicidad.

## Sin compilar

| Pieza | Motivo | Qué falta |
| --- | --- | --- |
| `vnc-live`, driver | sin MSVC/WDK | build x64, firma y carga en VM |
| `pe-inspector`, `overlay-demo`, `launcher` | sin Windows/DirectX | build y prueba manual |
| ImGui (FetchContent) | sin red en configure local | verificar `v1.91.5` |

## Riesgos de primera compilación Windows

1. **ImGui `1.91.5`**: se usan `ImGuiChildFlags_Borders`, `SeparatorText` e
   `InputTextMultiline`; confirmar firmas contra ese tag.
2. **`/W4 /WX`**: el código apunta a cero warnings, pero MSVC suele señalar
   conversiones `size_t`→`DWORD` y `COLORREF`. Es esperable algún cast.
3. **WDK**: `driver/CMakeLists.txt` resuelve `wdm.lib` desde `WDKContentRoot`; el
   `.vcxproj` es de conveniencia y puede requerir la plantilla del WDK.
4. **`std::jthread`** y `std::span`: soportados por MSVC 2022 con C++20.

## Orden sugerido

1. `cmake --preset linux-core && ctest --preset linux-core` con GCC del sistema.
2. `cmake --preset windows-x64 && cmake --build … --config Release`.
3. VM con testsigning: `driver\scripts\sign_load.bat`, luego `vnc_pe_inspector`
   adjuntando un PID real.
4. Extremo a extremo: servidor local, clave válida, loader en portapapeles,
   módulo cargado en el executor.

Cualquier fallo de 1–4 actualiza este documento en el mismo commit que la
corrección.
