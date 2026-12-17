# Protocolo usuario ↔ VncDrv — versión 1

Fuente de verdad: [`libs/vnc-proto/include/vnc/proto.h`](../libs/vnc-proto/include/vnc/proto.h).
Este documento y el header se cambian en el mismo commit.

## Transporte

- Dispositivo: `\Device\VncDrv`, symlink `\??\VncDrv` (usuario: `\\.\VncDrv`).
- `DO_BUFFERED_IO` + `METHOD_BUFFERED`: el gestor copia entrada y salida a
  `SystemBuffer`. Nada de MDLs.
- Cada petición copia como máximo `VNC_MAX_XFER` (0x1000). El cliente trocea.
- El driver no mantiene estado: no hay handle de proceso ni sesión.

## `VNC_REQ` (32 bytes, alineación natural)

| Offset | Tipo | Campo | Regla |
| --- | --- | --- | --- |
| 0x00 | `uint32` | `magic` | `VNC_MAGIC` (`'VNC1'`), o `STATUS_INVALID_PARAMETER` |
| 0x04 | `uint32` | `ver` | `VNC_VER` (1), o `STATUS_REVISION_MISMATCH` |
| 0x08 | `uint32` | `pid` | PID, no handle |
| 0x0C | `uint32` | `flags` | 0 en v1 |
| 0x10 | `uint64` | `addr` | VA remota en READ/WRITE; 0 en GET_BASE |
| 0x18 | `uint64` | `size` | bytes del payload que sigue (o del nombre) |

`sizeof(VNC_REQ) == 32` está asertado en C y C++: romperlo no compila.

## Operaciones

| IOCTL | `size` | Entrada | Salida | `Information` |
| --- | --- | --- | --- | --- |
| `IOCTL_VNC_READ` (`0x800`) | 1..0x1000 | header | `size` bytes | bytes copiados |
| `IOCTL_VNC_WRITE` (`0x801`) | 1..0x1000 | header + payload | — | bytes copiados |
| `IOCTL_VNC_GET_BASE` (`0x802`) | par, ≤ 0x200 | header + nombre UTF-16LE | `uint64` base | 8 |

`GET_BASE` exige además `size % 2 == 0` y un nombre de 1..256 caracteres.

### Ejemplo GET_BASE (`RobloxPlayerBeta.exe`)

```
req.magic = 0x564E4331  req.ver = 1  req.pid = 1234  req.size = 42  req.addr = 0
[ 'R' 0 'o' 0 … ]   // 21 WCHAR, sin NUL
```

Salida: 8 bytes little-endian con la base. `NOT_FOUND` si el módulo no está
cargado en ese PEB.

## Respuestas de error

`STATUS_BUFFER_TOO_SMALL`, `STATUS_INVALID_PARAMETER`, `STATUS_NOT_FOUND`,
`STATUS_REVISION_MISMATCH`, `STATUS_INVALID_DEVICE_REQUEST` (IOCTL desconocido) y
los que devuelva `PsLookupProcessByProcessId` / `MmCopyVirtualMemory`
(`STATUS_INVALID_CID`, `STATUS_PARTIAL_COPY`, …). DeviceIoControl los expone como
fallo y `GetLastError` da el código Win32 equivalente.

## Robustez del driver

- `GET_BASE` adjunta el proceso, recorre `InLoadOrderModuleList` con tope de 512
  entradas y `__try/__except`.
- `Read`/`Write` no validan la VA: la comprobación es de `MmCopyVirtualMemory`.
- El header se copia a una variable local antes de reutilizar `SystemBuffer` (el
  mismo buffer es destino de READ) para no reparsear bytes ya sobrescritos.
- Cualquier `size` fuera de rango se rechaza antes de asignar nada.

## Compatibilidad

- Añadir un campo: solo si cabe en los 32 bytes y se rellena con `ver` nueva.
- Cambiar semántica de un campo: subir `VNC_VER`, mantener el driver viejo en
  `archive/` y actualizar `kProtocolVersion` de `vnc-core`.
- Un driver v1 con cliente v2 (o al revés) debe fallar con
  `STATUS_REVISION_MISMATCH`, nunca comportarse distinto en silencio.

## Pares no obvios

- `Driver::Read` y `Driver::Write` trocean; el driver no recibe más de 0x1000 por
  llamada.
- `Driver::ModuleBase` construye `header + nombre UTF-16`; el `size` es el número
  de **bytes** del nombre, no de caracteres.
