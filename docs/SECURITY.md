# Seguridad y modelo de amenaza

Nada de esto es un sandbox: el driver y los scripts se ejecutan con los permisos
del usuario y del juego.

## Driver

**Qué confía:** cualquier proceso que abra `\\.\VncDrv` puede leer/escribir en la
memoria de cualquier PID y resolver bases de módulos.

**Riesgos y estado:**

| Riesgo | Estado |
| --- | --- |
| Cualquier usuario abre el dispositivo | Mitigado: `IoCreateDeviceSecure` con SDDL (SY/BA total, IU lectura/escritura). |
| PID reciclado entre lookup y copia | Ventana pequeña; `PsLookupProcessByProcessId` + `ObDereferenceObject` la acotan. |
| PID de otra sesión | Rechazado con `STATUS_ACCESS_DENIED` salvo `VNC_ALLOW_CROSS_SESSION=1`. |
| VA inválida | La valida `MmCopyVirtualMemory`; el error se propaga. |
| Buffer enorme | Tope de 4 KiB por IOCTL y comprobación de longitudes. |
| Puntero de usuario en `GET_BASE` | Se copia antes a local y se camina el PEB bajo `attach` con `__try`. |
| Firma | Solo test signing; sin cadena de producción. |

**Endurecimiento pendiente** (ver ROADMAP):

1. Endurecer el SDDL si el despliegue deja de necesitar usuarios interactivos.
2. `MiProcessIsFrozen`/`PsIsProcessCritical` no son necesarios hoy, pero sí
   documentar que una escritura en `.text` no respeta protecciones.
3. Firma EV/WHQL y política de actualización.

## Licencia

El launcher y el módulo son **client-side**: todo se puede parchear.

| Ataque | Mitigación actual | Límite |
| --- | --- | --- |
| Clave compartida | `hwid` en la petición | HWID falsificable con un hook |
| Replay | El servidor decide, la clave no caduca en el cliente | Sin nonce ni firma de respuesta |
| MITM | HTTPS + TLS 1.2/1.3 cuando la URL es https | Por defecto es `http://127.0.0.1` |
| Salto del chequeo | `if valid then` en Luau | Parche trivial del bundle |
| Robo de clave en tránsito | Ninguna credencial en logs | El loader copiado contiene la clave |
| Servidor comprometido | El bundle se sirve por `HttpGet` | Sin pin de hash |

Recomendaciones:

- Servir siempre por HTTPS y fijar el host en el binario distribuido.
- Firmar el bundle y publicar su SHA-256; fijarlo en `env.luau` cuando el módulo
  sea estable.
- Rate-limit por clave/HWID y revocación en servidor; el cliente no puede.
- No reutilizar la clave como secreto de nada más.

## Módulo Luau

- **ESP/aim** solo leen el DataModel; el aim mueve `Camera.CFrame`, que el juego
  puede sobrescribir.
- **Hitbox** modifica `Size` y `CanCollide` de partes locales y los restaura; un
  `unload` a medias deja tamaños alterados hasta respawn.
- **Auto-ataque** usa `mouse1click` o `VirtualInputManager`; algunos juegos
  distinguen entrada sintética.
- La UI vive en `gethui()`/`PlayerGui` y no captura el input del juego salvo el
  keybind configurado.

## Datos

- Configuración en `Worship/duels.json` (executor) y
  `%LOCALAPPDATA%\Worship\launcher.ini` (launcher). Sin secretos.
- El portapapeles contiene la clave dentro del loader: cuidado al compartir
  capturas.

## Reportar

Un fallo de seguridad debe incluir versión, build (`git rev-parse HEAD`), pasos y
el efecto observable. Si toca el driver, añade `!analyze -v` si hubo bugcheck.
