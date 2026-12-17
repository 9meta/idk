# Roadmap

Sin fechas: el orden es la prioridad.

## Hecho

- [x] Un solo núcleo PE sobre `IReader` para archivo y proceso.
- [x] Layout explícito, fingerprint y binding con tolerancia controlada.
- [x] Contrato JSON `schema: 1` con publicación atómica y lector legado.
- [x] Driver con `IoCreateDeviceSecure` (SDDL) y rechazo entre sesiones.
- [x] `BlockCache` con LRU, invalidación por escritura y estadísticas.
- [x] `vnc_dump --pid --module` sobre el driver.
- [x] Resolver de DataModel/VisualEngine, hijos, nombres, clase, jugador, rig y
      posición, con límites.
- [x] Estructuras de jugador, rig, aim y trigger en una sola capa.
- [x] Tests de límites del resolver, snapshot, aim, trigger y caché.
- [x] SHA-256 del bundle en el build (`--expect-sha`) y verificación opcional en
      el loader.
- [x] Rutas de Windows SDK, WDK, MSVC e ImGui para IntelliSense
      (`.vscode/c_cpp_properties.json` + `compile_commands.json`).

## Ahora — cerrar la primera compilación

- [x] Compilar y pasar la suite en Linux con Clang/zig (9/9, `-Werror`).
- [ ] Repetir con GCC y con MSVC en CI, sin `continue-on-error`.
- [ ] Compilar todo en Windows y corregir avisos de MSVC con `/W4 /WX`.
- [ ] Cargar el driver en VM con testsigning y adjuntar un proceso real desde el
      inspector.
- [ ] Verificar ImGui `v1.91.5` y fijar el commit exacto.

## Corto plazo — deuda del núcleo

- [ ] Tests de `Driver` con un `IReader` falso para la capa de errores Win32.
- [ ] Validar en runtime que `module_base` cae dentro de un rango de módulo.
- [ ] Cachear por módulo con invalidación por timestamp (hoy la caché es por
      bloques y se invalida a mano).
- [ ] Limitar el tamaño de nombre y de lista en `snapshot` por configuración
      expuesta al usuario.
- [ ] Proyectar mundo→pantalla en `vnc-game` (matriz de vista) para alimentar
      `aim`/`trigger` sin depender de la UI.

## Medio plazo — producto

- [ ] Servidor de licencias de referencia (contrato documentado, sin depender de
      un proveedor).
- [ ] Firma EV del launcher y del driver; actualizador firmado.
- [ ] SLA de compatibilidad del contrato de offsets por build.
- [ ] Overlay real conectado a `vnc-live` y `vnc-game` (hoy el overlay es
      sintético y el inspector solo muestra metadatos).
- [ ] Catálogo de scripts remoto firmado, en lugar de `catalog.hpp`.
- [ ] Panel del inspector para ver y editar la tabla de offsets en caliente.

## Largo plazo — exploración

- [ ] Sustituir el executor: ESP/aim sobre `vnc-game` en lugar de DataModel Luau.
- [ ] Soporte ARM64 (driver y overlays).
- [ ] Métricas de bind por build para detectar ofuscación.
- [ ] Empaquetado reproducible (CPack) y canal beta/estable.

## No objetivos

- Inyección de DLL en el juego.
- Hooks de kernel (`SSDT`, `Ki` patching).
- Compatibilidad con macOS para las apps GUI.
