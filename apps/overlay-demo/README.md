# overlay-demo

Overlay de referencia **sin driver y sin datos reales**: dibuja tres blancos
sintéticos, pero ejercita la ruta completa de producción:

- ventana click-through (`WS_EX_TRANSPARENT | WS_EX_NOACTIVATE`)
- swapchain de composición (`CreateSwapChainForComposition` + DComp)
- seguimiento de la ventana de Roblox y redimensionado
- self-test de la matriz mundo→pantalla al arrancar
- `INSERT` pausa el render, `END` cierra

Sirve para validar el *hosting* del overlay antes de conectar `vnc-live`; el
inspector cubre la parte de datos. Si vas a tocar proyección o composición,
hazlo aquí primero.
