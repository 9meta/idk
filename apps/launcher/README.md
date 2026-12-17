# Worship Launcher

Launcher Win32 de un solo propósito: **identificar el equipo, validar una
licencia y entregar el loader de un módulo**. No inyecta nada ni escribe el
script en disco; lo único que produce es texto en el portapapeles.

## Flujo

1. `MachineHwid()` deriva un pseudónimo estable de `MachineGuid` + serial del
   volumen C: (FNV-1a, no es una primitiva criptográfica).
2. El usuario elige un módulo del catálogo y pega su clave.
3. `LicenseClient` hace `POST /api/verify` en un hilo aparte con
   `{key, hwid, script}`.
4. Si el servidor responde `200 {"valid":true}`, se copia al portapapeles:

   ```lua
   getgenv().WORSHIP_KEY = "<clave>"
   loadstring(game:HttpGet("<scripts_base>/<id>.luau"))()
   ```

   El módulo lee `WORSHIP_KEY` (con `VNC_KEY` como compatibilidad).

## Endpoints

Precedencia: argumento > entorno > defecto compilado.

```bat
WorshipLauncher.exe /api:https://hub.example/api/verify /scripts:https://hub.example/scripts/
```

| Variable | Argumento | Defecto |
| --- | --- | --- |
| `WORSHIP_API` | `/api:URL` | `http://127.0.0.1:8080/api/verify` |
| `WORSHIP_SCRIPTS` | `/scripts:URL` | `https://tu-servidor.example/scripts/` |

`/api:host:8080/ruta` o `https://…` son válidos. El cliente exige HTTPS si la
URL lo declara y negocia TLS 1.2/1.3.

## Contrato de respuesta

```json
{ "valid": true }
{ "valid": false, "reason": "clave expirada" }
```

Cualquier código distinto de 200 se muestra como error de transporte; una
respuesta 200 sin `valid` booleano también es error. El cliente **nunca** acepta
la licencia solo por el código HTTP.

## Estructura

| Archivo | Responsabilidad |
| --- | --- |
| `app.cpp` | estado, enrutado de mensajes, dibujo y hit-testing |
| `theme.hpp` | paleta y primitivas GDI |
| `platform.cpp` | HWID, UTF-8, JSON, portapapeles, parseo de URL |
| `licensing.cpp` | POST WinHTTP en hilo propio |
| `settings.cpp` | preferencias en `%LOCALAPPDATA%\Worship\launcher.ini` |
| `config.cpp` | endpoints y URL del loader |
| `catalog.hpp` | módulos publicados |

## Límites conocidos

- HWID es identificable, no infalsificable: se puede *spoofear* con un hook.
- Sin firma Authenticode ni actualizador.
- El launcher solo copia el loader: quién lo pega en el executor es el usuario.
