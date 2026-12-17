# duels_mvs

Módulo Luau para Roblox (Murderers VS Sheriffs) que corre sobre un executor.
Todo es **DataModel**: no hay offsets ni memoria del proceso.

## Compilar

```bash
python tools/build.py          # dist/duels.luau
python tools/build.py --check  # valida sin escribir
```

El bundle es un solo archivo sin `require`. El orden está en
`tools/manifest.txt`; al añadir un módulo hay que declararlo ahí, y el script
falla si se duplica, falta o usa `require`.

El build imprime el SHA-256. Para fijarlo:

```bash
python tools/build.py
python tools/build.py --check --expect-sha <hash>
```

## Cargar

El launcher copia al portapapeles:

```lua
getgenv().WORSHIP_KEY = "<clave>"
loadstring(game:HttpGet("<servidor>/scripts/duels_mvs.luau"))()
```

También puedes pegar `loader.luau` cambiando `URL`. Compatibilidad: si no hay
`WORSHIP_KEY`, se acepta `VNC_KEY`.

## Licencia

`POST /api/verify` con `{"key","hwid","script":"duels_mvs"}`.
Respuesta esperada: `200 {"valid": true}` o `{"valid": false, "reason": "..."}`.
Si la licencia falla se construye la UI y se avisa; no se engancha el bucle.

## Módulos

| Archivo | Responsabilidad |
| --- | --- |
| `src/env.luau` | versión, endpoints, lectura de clave/HWID |
| `src/config.luau` | defaults, saneado y persistencia (`Worship/duels.json`) |
| `src/license.luau` | verificación HTTP |
| `src/drawing.luau` | envoltorio tolerante de `Drawing` |
| `src/esp.luau` | cajas, nombre, vida, distancia, trazadoras |
| `src/aim.luau` | selección de objetivo, visibilidad, suavizado, auto-ataque |
| `src/hitbox.luau` | escalado de partes con restauración |
| `src/ui.luau` | panel y keybind |
| `src/main.luau` | arranque, ciclo `RenderStepped`, `unload` |
| `src/offsets.luau` | orden histórico de campos (documental) |

Cada módulo es un `local` de nivel superior: sin globals compartidos y sin
dependencias circulares (el orden del manifest es el grafo).

## Límites conocidos

- La UI usa `Instance` + `UserInputService`: no requiere `Drawing`, pero el ESP
  sí (si falta, el ESP se desactiva solo).
- `aim` mueve `Camera.CFrame`; con `StreamingEnabled` hay que esperar a que el
  personaje cargue.
- El hitbox del servidor no cambia: ampliar `Size` local engaña al cliente, así
  que el daño depende de la réplica.
- `hitbox` reaplica como máximo cada 0.4 s y restaura al morir/recargar.
