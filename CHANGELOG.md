# Changelog

## 1.0.0

Consolidación de `vnc-v0`, `vnc-v0-offline-clean` y `duels` en un monorepo.

### Núcleo

- `IReader` único con `FileReader`, `ShiftedReader` y `ProcessReader`.
- `BlockCache` LRU con invalidación por escritura y estadísticas.
- Parser PE con layout explícito (`Auto`/`Raw`/`Mapped`) y errores estables.
- Contrato de offsets `schema: 1`: lector estricto, formato legado aceptado,
  publicación atómica, fingerprint y binding con timestamp y tamaño.
- `vnc-game`: resolver de DataModel/VisualEngine, hijos, nombres, clase, jugador,
  rig, posición, snapshot, aim y trigger.

### Driver y Windows

- `IoCreateDeviceSecure` con SDDL (sistema/administradores total, usuarios
  interactivos lectura/escritura).
- Rechazo de PIDs de otra sesión (`VNC_ALLOW_CROSS_SESSION` para desactivarlo).
- `Driver::ModuleBase` corregido: envía el nombre UTF-16 que el driver esperaba.
- `ProcessReader` sobre `IReader` y lecturas troceadas a `VNC_MAX_XFER`.
- `vnc_dump --pid --module`.

### Apps

- Launcher dividido en app, tema, plataforma, licencia, ajustes y catálogo.
- Endpoint configurable (`/api:`, `WORSHIP_API`), TLS 1.2/1.3 y parseo de
  `valid`/`reason` en JSON.
- HWID desde `MachineGuid` + serial con hash; preferencias persistentes; idioma.
- Inspector con archivo o proceso vivo y caché de bloques.

### Luau

- `WORSHIP_KEY` (con `VNC_KEY` de compatibilidad) y escape JSON.
- Limpieza de ESP, hitbox con intervalo y restauración, saneado de configuración,
  formato de sliders corregido.
- Bundler en Python con manifest, comprobación de `require` y pin SHA-256.
- UI traducida al inglés.

### Repositorio

- CMake por capas, presets Linux/Windows, warnings estrictos y sanitizers.
- 9 suites de test (100 % en Linux con Clang/zig), CI y rutas de IntelliSense
  para SDK/WDK/MSVC/ImGui.
