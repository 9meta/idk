# Contrato de offsets

## Forma

```json
{
  "schema": 1,
  "build": {
    "module": "RobloxPlayerBeta.exe",
    "size_of_image": 12345678,
    "timestamp": 305419896,
    "fingerprint": "3f…64 hex…a1"
  },
  "verified": {
    "FakeDataModel": 1234,
    "Children": 24
  },
  "candidate": {
    "Name": 5
  },
  "ambiguous": [
    { "name": "Position", "candidates": [16, 24] }
  ]
}
```

- `schema` debe ser `1`; otro valor es `UnsupportedSchema`.
- `fingerprint` es SHA-256 del build (ver `pe.hpp`); vacío solo en documentos
  provisionales.
- `verified` es la clave canónica. El cargador acepta `globals` y `offsets` con
  `{"value": n}` (formato de `vnc-v0`) y los pliega ahí.
- `candidate` no se usa salvo `allow_degraded`.
- `ambiguous` con más de un candidato bloquea el bind; con uno solo puede
  resolver en modo degradado.

La salida es determinista (claves ordenadas) y se publica con temporal + flush +
rename atómico en el mismo directorio.

## Campos

| Orden | Nombre | Global | Requerido |
| --- | --- | --- | --- |
| 0 | `FakeDataModel` | sí | sí |
| 1 | `RealDataModel` | sí | sí |
| 2 | `VisualEngine` | sí | sí |
| 3 | `Children` | no | sí |
| 4 | `Name` | no | sí |
| 5 | `Parent` | no | no |
| 6 | `ClassDescriptor` | no | no |
| 7 | `LocalPlayer` | no | no |
| 8 | `Character` | no | no |
| 9 | `Primitive` | no | no |
| 10 | `Position` | no | no |
| 11 | `Humanoid` | no | no |
| 12 | `Health` | no | no |

El orden es contrato: no reordenar, solo añadir al final. `modules/duels/src/offsets.luau`
repite la lista como documentación.

## Generar

```bash
vnc_dump --file RobloxPlayerBeta.exe --layout mapped --out offsets.json
```

Con proceso vivo (inspector o futuro dumper `--pid`), el fingerprint se calcula
sobre el módulo mapeado y el layout debe ser `mapped`.

Completar a mano `verified`/`candidate` tras el análisis; el dumper deja los tres
grupos vacíos a propósito.

## Validar

```bash
vnc_dump --file RobloxPlayerBeta.exe --revalidate offsets.json
```

Compara fingerprint, `SizeOfImage` y timestamp. Código 7 = no coincide. En
runtime, `BindOffsets` repite las tres comprobaciones y añade comprobación de
requeridos y ambigüedad:

| Estado | Significado |
| --- | --- |
| `ReaderError` | lector cerrado o cabeceras ilegibles |
| `TimestampMismatch` | `timestamp` difiere |
| `SizeMismatch` | `SizeOfImage` difiere |
| `FingerprintMismatch` | bytes distintos |
| `MissingRequired` | falta un campo `required` y no hay candidato usable |
| `AmbiguousField` | varios candidatos y ninguno elegido |

`BindReport::degraded` es `true` si se usó un candidato o si falta un campo no
requerido.

## Reglas de edición

1. Un valor es un offset o puntero **desde la base del módulo**, nunca una VA
   absoluta.
2. Documentar la fuente de cada cambio en el commit; sin fuente es un candidato.
3. Nunca "arreglar" un JSON editando el fingerprint: revalidar con el dumper.
4. Un build nuevo (timestamp cambia) invalida todos los valores: regenerar.
