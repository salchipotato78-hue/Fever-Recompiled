# Hoja de ruta

## Fase 1: jugable en PC
- [ ] Verificar que el menú responde al teclado.
- [ ] Identificar la siguiente función que se detenga (el motor muestra el nombre en `run_log.txt`).
- [ ] Revisar si el audio (DSP) y el vídeo (GX) se comportan bien.

## Fase 2: Android (con el motor de Wii Party)
- [ ] Compilar el motor con el NDK de Android. Revisar los 12 archivos con código de Windows.
- [ ] Cambiar el renderizador: OpenGL ES en lugar de Direct3D 11 (`gx_render_gl.cpp` como base). Bloqueo actual: 0 draw batches en el log de Android.
- [x] Entrada: controles táctiles (cruceta, A, B, +) en `TouchOverlay.java`. Pendiente de probar en el dispositivo.
- [~] Ultrawide lleno sin estirar (canvas 2D ensanchado, como NSMBWiicompiled y MKW; `video.ultrawide_fill`, entrada 46).
  Pendiente: confirmar en una captura en 20:9 que hay fondo más allá de 832 u; HUD en los bordes no implementado.
- [ ] Icono y nombre de la app.
- [ ] Compilar la APK en GitHub Actions. El juego lo importa el usuario desde su propio disco.
- [ ] Arranque: aviso de la Wii Remote → título → jugar sin negro. Ver PROGRESS 46 (hipótesis: B dispara un fundido que no termina).

## Notas
- El repositorio de Wario y el motor de Wii Party usan GPL-3. Al reutilizar código, conservar los avisos de autor.

## CI en GitHub Actions
- `.github/workflows/android-rhf.yml` descarga el DOL desde el secreto `RHF_DATA_URL`, verifica su SHA-256,
  traduce el juego con el motor, cachea la traducción y compila para arm64 (NDK 27).
- El juego no está en el repositorio: el código traducido solo existe dentro del runner y en la caché del repositorio privado.
- Al principio fallará: el motor tiene código de Windows (12 archivos) que hay que portar.
  Cada error del log es una tarea concreta de la Fase 2.
