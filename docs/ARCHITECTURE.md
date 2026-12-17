# Arquitectura

## Forma

```
                      +---------------------------+
                      |  apps/launcher (Win32)    |  licencia + HWID + loader
                      +-------------+-------------+
                                    | HTTP /api/verify
                                    v
                             servidor del hub
                                    ^
                                    | HttpGet(loader)
+-------------------+      +--------+--------+
| apps/dumper (CLI) |      | modules/duels   |  Luau, DataModel
+---------+---------+      +-----------------+
          |
+---------v---------------------------------------------+
| libs/vnc-core — IReader, PE, firmas, offsets, SHA-256 |
+---------+------------------------------+--------------+
          |                              |
   FileReader (archivo)          ProcessReader (proceso)
                                         |
                              libs/vnc-live → driver/ (IOCTL)
```

`vnc-core` no conoce Windows ni el driver. `vnc-live` no conoce PE. Las apps
componen; ninguna implementa el parser.

## Capas y reglas

| Capa | Puede depender de | No puede |
| --- | --- | --- |
| `vnc-proto` | nada | todo lo demás |
| `vnc-core` | `vnc-proto` (solo tipos) | `vnc-live`, apps, driver |
| `vnc-live` | `vnc-core`, `vnc-proto`, Win32 | apps |
| `vnc-game` | `vnc-core` | apps |
| apps | capas inferiores | entre sí |
| driver | `vnc-proto`, ntoskrnl | usermode |

## Flujo de análisis

1. La app crea un `IReader`: `FileReader` (disco) o `ProcessReader` (proceso).
2. Para un proceso, `Driver::ModuleBase(pid, nombre)` resuelve la base y
   `ShiftedReader` convierte el módulo en una imagen desde 0.
3. `ReadPeInfo` valida cabeceras, layout y rangos, y devuelve secciones.
4. `ComputeFingerprint` resume el build; `BindOffsets` lo compara con el contrato
   y construye la tabla de offsets o falla con un motivo.
5. `vnc-game` navega con la tabla: `FakeDataModel → RealDataModel →
   VisualEngine`, hijos, nombres, jugador local, rig y posición.
6. `snapshot.hpp` produce una lista acotada y `aim.hpp`/`trigger.hpp` deciden
   sobre 2D puro, sin tocar el lector.

## Decisiones

### Un solo parser, dos lectores

Las entregas originales tenían `pe.cpp`, `offsets.cpp` y `patterns.cpp` dos
veces: una contra `Drv` y otra contra `FileReader`. Mantener ambas es garantizar
que divergen. Se eligió `IReader` porque:

- el parser se testea en Linux sin driver ni Windows;
- el driver solo aporta `Read`/`Write`/`ModuleBase`, no conoce PE;
- añadir otra fuente (volcado en memoria, red) es un lector más.

`ShiftedReader` cubre el caso "base de módulo" sin copiar ni parametrizar todo
el parser con una base.

### Layout explícito

`Size() >= SizeOfImage` no distingue un dump mapeado de un PE raw con padding.
`Layout::{Auto,Raw,Mapped}` deja decidir a quien conoce el origen; `Auto` queda
solo como comodidad y está documentado como heurística.

### Offsets como documento, no como clase del driver

`Offsets::Bind(const Drv&, pid, ...)` ataba el contrato al driver. Ahora
`BindOffsets(documento, reader, base, opciones, tabla)` es portable y se testea
offline. El driver solo aparece al construir el `ProcessReader`.

### Un formato JSON, con lector legado

`vnc-v0` guardaba `globals`/`offsets` con `{"value": n}`; la variante offline
usaba `verified`/`candidate` planos. Se adopta el segundo (mejor para diffs) y el
cargador pliega el primero. Esquema `schema: 1`, fingerprint obligatorio al
escribir, publicación atómica.

### GUI separadas por propósito

`pe-inspector` inspecciona datos reales; `overlay-demo` valida composición y
proyección con una escena sintética. Mezclarlas haría que un fallo de DComp
pareciera un fallo de parseo.

## Cómo extender

- **Campo de offset**: añadir al final de `OffsetId` y a `kFields` (nombre,
  global, requerido) y al `ORDER` de `modules/duels/src/offsets.luau`. Subir
  `schema` solo si cambia la forma del JSON, no al añadir un campo.
- **Fuente nueva**: implementar `IReader`, añadir test de límites, enlazarla en
  la app.
- **Campo de juego**: `OffsetId` + `kFields` + `ORDER` de `duels`; si es una
  estructura nueva, añadirla a `libs/vnc-game/types.hpp`, no a la app.
- **Comando del dumper**: opción en `Arguments`, rama en `main`, código de
  salida propio y documentarlo.
- **Página del launcher**: entrada en `Page`, rama en `Draw`/`OnClick`, rects en
  `layout`.

## Deuda asumida

- La UI del inspector y del launcher es GDI/ImGui inmediata: sin modelo de
  widgets ni accesibilidad.
- El driver no usa SDDL (ver `docs/SECURITY.md`).
- `vnc-core` depende de OpenSSL en Linux y BCrypt en Windows para SHA-256; no
  hay backend propio.
