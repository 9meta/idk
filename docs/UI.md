# Interfaz

Capturas reales de los binarios compilados, ejecutados bajo Wine + Xvfb. No son
mockups. Tamaño de cliente: 1000×650 el launcher, 1100×760 el inspector.

Artefactos de Wine, no del código: los glifos del menú lateral salen como cajas
(falta `Segoe UI Symbol` en el prefix), el guion del título aparece como `?`
(falta fuente de sistema) y el render D3D usa `llvmpipe`.

## Launcher

### Licencia

![Launcher, página de licencia](ui/launcher.png)

### Licencia válida

Servidor local respondiendo `{"valid":true}`; el loader se copia al portapapeles.

![Licencia aceptada](ui/license-success.png)

### Scripts

![Selección de módulos](ui/scripts.png)

### Visuales

![Intensidad y paleta](ui/visuals.png)

### Opciones

![Preferencias e idioma](ui/settings.png)

### Acerca de

![Acerca de](ui/about.png)

## Inspector PE

Archivo cargado (fixture mapeado): metadatos, SHA-256, secciones y hex.

![Inspector PE](ui/inspector.png)
