# VncDrv

Driver WDM de superficie mínima: `Read`, `Write`, `ModuleBase`. Sin callbacks de
notificación, sin hooks, sin archivos.

- Contrato: [`libs/vnc-proto/include/vnc/proto.h`](../libs/vnc-proto/include/vnc/proto.h)
- Cliente: [`libs/vnc-live`](../libs/vnc-live)

## Compilar

Con CMake + WDK (recomendado, requiere Developer Command Prompt):

```bat
cmake --preset windows-driver
cmake --build --preset windows-driver
```

El driver se emite como `out/build/windows-driver/driver/VncDrv.sys`.

Alternativa: abrir `VncDrv.vcxproj` en Visual Studio con el WDK instalado. El
`.vcxproj` es de conveniencia; la plantilla "Empty WDM Driver" del WDK es la
fuente fiable si tu instalación no lo carga.

## Firmar y cargar

```bat
scripts\sign_load.bat
```

El script activa `testsigning`, crea un certificado de desarrollo, firma,
confía el certificado y registra el servicio. **El reinicio tras activar
testsigning es obligatorio.**

## Límites de diseño

- `VNC_MAX_XFER` (4 KiB) por IOCTL; el cliente trocea. Así el driver nunca
  asigna memoria proporcional al tamaño pedido.
- `METHOD_BUFFERED`: nada de MDLs ni buffers de usuario mapeados.
- El driver **no** valida que `pid` sea de confianza ni que `addr` esté mapeada;
  `MmCopyVirtualMemory` devuelve el error del sistema y se propaga.
- Sin sincronización global: varias instancias/hilos pueden llamar en paralelo.
- `GET_BASE` recorre el PEB bajo `KeStackAttachProcess` y compara nombres con
  `RtlUpcaseUnicodeChar`, con tope de 512 entradas para listas corruptas.

## Pendiente conocido

- Sin control de acceso al symlink (`IoCreateDeviceSecure` / SDDL): hoy cualquier
  usuario puede abrir `\\.\VncDrv`. Ver [`docs/SECURITY.md`](../docs/SECURITY.md).
- Sin firma de producción (WHQL/EV); solo test signing.
