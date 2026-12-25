# Imágenes de prueba para ESP32-S3

Se graban en la dirección 0x0. Haz antes una copia del firmware de la placa.

- `s3-hito3.bin`: `examples/esp_idf`. Texto, memoria, errores y dos tareas. Termina con `BLOOD OK`.
- `s3-2pulgadas-hito4.bin`: `examples/esp32_s3_touch`, para la ESP32-S3-Touch-LCD-2.
- `s3-diagnostico-tactil.bin`: la app de pintar, que además escribe por el puerto serie cada lectura del táctil.
- `s3-tareas.bin`: `examples/esp32_tasks` (hito 6). Termina con `BLOOD OK`.
- `s3-2pulgadas-pintar-tareas.bin`: la app de pintar con una tarea para el táctil y otra para la pantalla.
