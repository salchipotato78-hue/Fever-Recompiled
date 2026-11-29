# Registro de progreso

Orden cronológico de lo que se hizo y qué enseñó cada paso.

1. **Identificación del disco.** `boot.bin`: ID `SOME01`, NTSC-U, título RHYTHM HEAVEN FEVER.
2. **Ejecutable.** `main.dol`: entrada `0x80004050`, secciones de código y datos, bases SDA
   `r13 = 0x80326EC0` y `r2 = 0x80320FE0` (verificadas contra las secciones de símbolos).
3. **Mapa de símbolos.** 22.017 símbolos, 8.103 funciones, todas dentro del código del DOL.
4. **Primer intento con DriftDroid (Mario Kart).** Traducción completa (8.141 funciones) y compilación.
   Bloqueos encontrados, en orden:
   - Entrada fijada a Mario Kart (`0x800060A4`). Corregida a `0x80004050`.
   - Registros de hardware bloqueados por diseño (`0xCC003004`, PI). Se resolvió con memoria compartida.
   - Lectura de DSP bloqueada, después espera infinita sin lecturas: el juego esperaba respuesta de IOS.
   - Conclusión: las emulaciones del runtime estaban registradas en direcciones de Mario Kart.
5. **Cambio de base al motor de Wii Party.** Su motor es genérico y las sustituciones se enlazan por nombre.
   Bloqueos resueltos, en orden:
   - `rfi` sin soporte en funciones de configuración de memoria. Se sustituyeron por funciones que devuelven cero
     (prefijo `HleZero_`). Pasó de 38 a 31 instrucciones sin soporte.
   - Nombres con `\` en el mapa (`__sinit_\ExScene_cpp`) rompían el código C++ generado. Se reemplazó `\` por `_`.
   - `SelectThread` era `OSSelectThread` para el motor. Se renombró, sin añadirlo a las sustituciones
     (el motor la llama como código del juego).
   - Resultado: **el juego abre en PC** (`rhf.exe`) y pasa la inicialización de IOS.
6. **Pendiente en PC.** Verificar que el menú responde al teclado y que el juego avanza sin cerrarse.
7. **Primera ejecución en Android (log del dispositivo, 51 s).** Lo que sí funciona:
   - Carga de datos desde la carpeta interna y lectura de disco (HomeButton, Riq, cellanim, layouts).
   - Audio: DSP y salida a 48 kHz sin frames perdidos.
   - Entrada: ~200 lecturas por segundo.
   - Carga de las capas del título y del menú de selección de archivo (`layout_title`, `layout_fileSelect`).
   Lo que no funciona:
   - GX: **0 draw batches, 0 vértices y 0 copias EFB** durante todo el log. La GPU nunca recibe comandos.
   - La hebra de GPU está al 0 %. El juego suena pero la pantalla no cambia.
   - Hipótesis: el renderizador de Android no está conectado (la ruta de GX sigue siendo la de Windows/D3D11).
     Verificar con `gx_render_gl.cpp` del motor antes de tocar nada más.
8. **Controles táctiles (Android).** `TouchOverlay.java` añade cruceta, A, B y `+`, y los envía al motor como
   eventos de gamepad con `SDLActivity.onNativeKeyDown/Up`. Asumido: el motor lee esos códigos de tecla.
   Pendiente de prueba en el dispositivo.
9. **Segunda ejecución y lectura del motor (commit dddb9ce, clonado desde GitHub).**
   - El log nuevo es igual al anterior: mismas lecturas de disco, el último evento es a los 22 s (`RFL_DB.dat` no existe, -106).
   - `fps` del log cuenta copias XFB de GX (`g_frames++` en `execute_copy`), no VI. Por tanto el juego sí emite comandos GX, unos 60 por segundo.
   - `copy_to_framebuffer` del renderizador GL llama primero a `initialize()`, que registra "OpenGL renderer" y, si falla, "cannot initialise the OpenGL renderer". Ninguna de las dos líneas aparece. Es una contradicción que el log por sí solo no explica.
   - Ramas posibles: (a) el backend de render no es el GL que se espera; (b) `initialize()` no termina de registrarse; (c) la ventana de SDL (`window_thread`) no se crea y `present()` no llega a dibujar.
   - Pendiente: log con `WP_LOG_GX=1` (ya activado en RhfActivity para la siguiente prueba).
10. **Barra de estado y de navegación ocultas.** `RhfActivity` oculta ambas barras al ganar foco (API 30+ con `WindowInsetsController`, API 29 con `SYSTEM_UI_FLAG_IMMERSIVE_STICKY`).
11. **Causa confirmada en el stderr (rhf_stderr):** `cannot create an OpenGL 4.1 context: Could not initialize OpenGL / GLES library`. En Android no hay contexto GL 4.1 core, y sin contexto el renderer no se inicializa. El juego sí dibuja: el log de GX muestra `draws=33 vertices=132` por frame.
12. **Port a GLES (overlay):** `video_sdl.cpp` pide ES 3.2 y luego ES 3.0 en Android. `gx_render_gl.cpp` cambia el encabezado de los shaders a `#version 320 es` (validado con glslang), divide `a_uv[8]` en ocho atributos y desactiva `GL_DEPTH_CLAMP`. Pendiente: el dispositivo debe tener `GL_EXT_blend_func_extended` (doble fuente de blend). Si no lo tiene, el shader TEV no compila y el error aparece en el stderr.
13. **Segunda prueba (files.zip, rhf_stderr):** `OpenGL ES 3.2 context created`, así que el contexto ya funciona. Siguiente fallo: `OpenGL function glClearDepth is missing`, porque es de escritorio. Corregido en overlay: en GLES se carga `glClearDepthf` y se usa en la limpieza del frame. Los demás punteros GL cargan bien. Pendiente de la siguiente prueba.
14. **Solo horizontal.** El manifest ya tenía `sensorLandscape`, pero SDL pide su propia orientación al crear la ventana. `RhfActivity` sobrescribe `setRequestedOrientation` y fuerza `SENSOR_LANDSCAPE`, así que el vertical no se permite. Pendiente de probar en el teléfono.
15. **Tercera prueba (filees.zip):** `glClearDepth` ya no falta. Nuevo error de shader: `Extension directive must occur before any non-preprocessor tokens`. Causa: en `adapt_glsl` las declaraciones `precision` iban antes de `#extension`. Corregido: `#version`, luego `#extension`, luego `precision`. Los shaders generados pasan glslang en ES 3.20. Pendiente: confirmar en el dispositivo que la extensión `GL_EXT_blend_func_extended` existe.
16. **Cuarta prueba (fileys.zip):** el dispositivo no tiene `GL_EXT_blend_func_extended`. Shader TEV falla con `Extension 'GL_EXT_blend_func_extended' not supported`. Solución en overlay: sin la extensión se genera el TEV solo con `out_color` (sin `out_blend` ni `index`), y los factores `TevColor/TevAlpha/InverseTevAlpha` pasan a `SRC_COLOR/SRC_ALPHA/ONE_MINUS_SRC_ALPHA`. Es exacto cuando `out_color` y `out_blend` son iguales; puede diferir en efectos que usen alpha forzado. Validado con glslang en ES 3.20. Pendiente de prueba.
17. **Renderer funcionando en Mali-G925 (filesrgy.zip).** OpenGL ES 3.2 creado, `OpenGL renderer: Mali-G925-Immortalis MC11`, y el juego se dibuja (408–759 batches por segundo). Sin fallos de shader. Pero el rendimiento es bajo: 5–10 fps, con ~1.5 ms de CPU por batch en "ms drawing". Causa sospechosa: `BufferData` del UBO de constantes en cada batch (reasignación). Cambio en overlay: anillo de 256 slots de constantes alineados a 256 bytes con `BufferSubData` + `BindBufferRange`. Pendiente medir con el siguiente log: si "ms drawing" baja, era la causa; si no, habrá que perfilar más (sincronización de `BufferSubData` del VBO, cambios de textura por batch).
18. **Pruebas filetts.zip:** (a) el ring de constantes no bajó el costo de dibujo (~900 ms/s), así que no era la causa principal. (b) Touch sin respuesta: el overlay enviaba `KEYCODE_BUTTON_*`, que SDL no traduce a teclas. Ahora A = Enter, B = Backspace, + = NumPadAdd (mismos que el motor). (c) Barra negra arriba: `titlebar::height` reservaba 32 px × escala aunque no se pinte en Android; ahora devuelve 0 en `__ANDROID__`.
19. **Input confirmado:** el touch ya inicia el juego desde el título (mapeo A=Enter, B=Backspace, +=NumPlus). Pendiente medir el rendimiento de esta prueba.
20. **Rendimiento: caché de estado GL por batch.** `flush_pending` repetía en cada batch llamadas idénticas (8 texturas y samplers, scissor, blend, depth, programa, VAO, VBO, framebuffer y viewport). Ahora se guarda el último valor aplicado (`GlStateCache`) y solo se llama a GL si cambia. Cualquier función fuera del batch que cambie estado llama `invalidate_gl_cache()`; revisado por script que ninguna quede sin invalidar. Referencia: en `aurora` (repo de Wario) hacen lo mismo con cachés de bind groups, samplers y pipelines. Pendiente medir "ms drawing".
21. **Ultrawide (pendiente).** El repo de Wario resuelve ultrawide ampliando frustum/culling de su cámara 3D (`wario_widescreen.cpp`, `gx_dynamic_aspect.h`), específico de ese juego. RHF es casi 2D, así que el enfoque no se copia directamente.
22. **Prueba fis.zip (caché de estado):** no mejoró. Sigue ~900 ms de dibujo por segundo con ~700 batches/s; luego baja a 1.3 fps (1500 ms). Las copias EFB no son el problema (0 write-backs). La memoria privada sube de 376 MB a 1028 MB en 21 s, y hay 176 frames lentos. La caché de texturas está acotada por dirección/tamaño/formato, así que no es un crecimiento obvio del renderer.
23. **Instrumentación (v13):** con WP_LOG_GX=1, cada 300 batches se escribe `gx profile:` con microsegundos promedio por batch en uniformes, estado (texturas, scissor, blend, depth, programa, VAO, VBO) y vértices+draw, más subidas de textura. Con eso se decide dónde está el costo antes de cambiar más código.
24. **Búsqueda de técnicas (fuentes consultadas):** `docs/DECOMP_PROGRESS.md` del motor (en D3D11 el envío de batches bajó de 550–830 ms/s a 5–20 ms/s al pasar a un anillo de vértices con `NO_OVERWRITE` y draws con offset); Mozilla bug 1826134 (en Mali, `glBufferSubData` intercalado con draws es muy lento; la solución fue `glMapBufferRange` con `GL_MAP_UNSYNCHRONIZED_BIT`); Khronos wiki "Buffer Object Streaming" (la sincronización implícita de `glBufferSubData` es el principal enemigo del streaming); Dolphin `StreamBuffer` y Citra `gl_stream_buffer` (mismo patrón: mapeo sin sincronizar y reasignación al dar la vuelta). ARM Mali blog 6 advierte que drivers Mali muy viejos ignoraban el bit unsync; nuestro driver es r49p1, reciente.
25. **Cambio (v14):** `stream_write` escribe vértices y constantes por batch con `glMapBufferRange(GL_MAP_WRITE_BIT | GL_MAP_UNSYNCHRONIZED_BIT | GL_MAP_INVALIDATE_RANGE_BIT)` + memcpy + unmap, con fallback a `BufferSubData`. Los rangos escritos nunca se solapan con los que la GPU aún lee; al dar la vuelta el anillo se reasigna (orfan). Pendiente medir con `gx profile:`.
26. **Prueba files_1 (streaming sin sincronizar, v14):** el envío de batches bajó de ~900 ms/s a 1–20 ms/s. La mayoría de los segundos corren a 60 fps. La memoria se estabiliza en ~400 MB (antes crecía a 1 GB). Quedan 91 frames lentos (mediana 64 ms, máximo 1177 ms). Los tirones coinciden con el hilo del invitado al 99 % y el idle al 3 %, mientras el GPU está al 4 %: el cuello de botella es trabajo del juego (cargas, subidas de texturas), no el renderer.
27. **Icono de la app:** `rhf.jpeg` en `mipmap-*` (ic_launcher y ic_launcher_round, de 48 a 192 px) y el manifest usa `@mipmap/ic_launcher` y `roundIcon`.
28. **Botones A, B y + con el arte de Wario:** `btn_a.png` y `btn_plus.png` tomados de Wario, con máscara circular para quitar el fondo cuadrado; `btn_b.png` generado con la misma textura que A y la letra B. `TouchOverlay` los dibuja; la cruceta sigue como círculos.
29. **Pendiente:** (a) mostrar los botones solo en gameplay y ocultarlos en menús. NSMB usa `nativePointer` y un estado de menú nativo; RHF no expone ese estado todavía. Los toques en los menús ya llegan como mouse y el motor los convierte en puntero IR (`input.cpp`), así que los menús responden al tacto, pero los botones siguen visibles encima. (b) Los tirones de carga: medir el tiempo de `texture_for` y el hashing de texturas en el hilo del invitado.
30. **Más FPS: interpolación de frames (experimental).** El juego sigue a 60 Hz porque su lógica y su audio van con el retrace; no se acelera. Lo que cambia es lo que se muestra: con `video.frame_interpolation` en 120, 180 o 240, cada frame nuevo se presenta N = destino/60 veces con mezclas intermedias (pesos k/N). Sustituye al `frame_blend` de 50/50 (que sigue funcionando como alias de 120). Referencias: NSMB (`settings_overlay.cpp`, interpolación 0/120/180/240 en Aurora) y WarioRecomp (120 FPS). No se portó la interpolación de Aurora de NSMB porque depende de su pipeline GX; aquí es una mezcla lineal, con fantasmas en objetos rápidos. Pendiente: probar en el dispositivo y medir si el ritmo de presentación es uniforme.
31. **Sin launcher y sin opciones por ahora.** Se eliminaron `LauncherActivity`, `OptionsActivity`, el engranaje y `GameSettingsPanel`. La app pide el selector del .zip solo la primera vez; después abre el juego directamente (`zip_id` en las preferencias y datos listos). `GameOptions` solo escribe `settings.ini` con valores fijos (escala 1, texturas HD on, interpolación 0, `video.wide_backdrop` 0, mando 1). El fondo difuminado de los bordes (`video.wide_backdrop`) queda en el motor, apagado por defecto, porque sospechamos que causaba la pantalla negra tras el aviso del Wii Remote; hay que confirmarlo en el dispositivo. `video_sdl.cpp` sigue llamando a `settings::reload_if_changed()` en `present()`. Las opciones volverán cuando haya un ultrawide real y buen rendimiento.
32. **Ultrawide: diagnóstico antes de tocar la escena.** El motor base (`wiiparty-recomp`, commit `dddb9ce` fijado en el CI) calcula la proyección en `engine/src/gpu/gx.cpp`: `project()` convierte la matriz de la XF a coordenadas de pantalla normalizadas a 640×528. Ampliar el ultrawide para mostrar más escena requiere dos cosas: (a) en perspectiva, abrir el frustum (Hor+) y el EFB más ancho, como hacen Wario, NSMB y DriftDroid; (b) en ortográfica, que el juego tenga arte fuera de su marco 4:3, algo que no sabemos aún. Overlay `gx.cpp` (copia del base con un cambio): `log_projection_extent()` escribe en `rhf_stderr.txt` cada proyección distinta: `[proj] ortho visible W x H units` o `[proj] persp a=… c=…`. Con ese log se decide. Lo que la guía de Dolphin (gametechwiki) confirma: en 2D, sprites y HUD se deforman o desplazan al ampliar, y los objetos fuera del 4:3 aparecen de golpe.
33. **Rendimiento: audio del DSP en nativo.** El log del dispositivo (`rhf_log.txt`) muestra `DSP microcode loaded, 8192 bytes, checksum bc128f9d, interpreted` y `DSP … using 43.7% of the CPU thread`. Al mismo tiempo, `threads CPU thread busy 99% (guest idle 91%)`: casi todo el hilo de CPU es trabajo del host, no código del juego. La causa: el CI nunca generaba `dsp_ucode.csv` ni traducía el microcódigo, así que `recomp_dsp.py` no se ejecutaba. Cambios en el workflow: `tools/find_dsp_ucode.py` localiza el AX en el DOL por su checksum (probado con un DOL sintético: encuentra el offset exacto), `recompiler/dsp/recomp_dsp.py` lo traduce a C++ nativo, y la clave de caché incluye el script nuevo para que no se reutilice una traducción sin DSP. Si la traducción falla, el build no se cae: avisa y usa el intérprete. Pendiente: medir en el dispositivo (`DSP … recompiled` en el log) y, si hay ruido en el audio, usar `WP_DSP_SELFTEST` en un build de escritorio para comparar traducido e intérprete.
34. **Toque corto de A y B no llegaba al juego.** `TouchOverlay.java` enviaba el key-up en el mismo instante que el dedo se levantaba. El motor lee el teclado una vez por fotograma, así que un toque más corto que un fotograma se perdía y el aviso de la correa de la Wii Remote no avanzaba (la pantalla quedaba en negro). Ahora cada tecla táctil dura al menos 80 ms (`MIN_HOLD_MS`); si se vuelve a pulsar antes, se cancela el key-up pendiente. Pendiente probar en el dispositivo.
35. **Salto de avisos apagado por defecto.** `system.skip_notices` pasa a 0. Con 1, `input.cpp` inyectaba A cada 500 ms durante el aviso de la correa de la Wii Remote, lo que saltaba la pantalla de forma no natural y, según el vídeo, dejaba la pantalla en negro. Ahora el aviso se comporta como en el juego original y responde a cualquier botón real. Pendiente probar en el dispositivo.
36. **Diagnóstico de pantalla negra.** En `gx.cpp`, `draw_primitive` registra (máx. 60 líneas `[fade]`) las llamadas con proyección ortográfica de ~1 unidad: color, alfa, geometría y blend. Sirve para confirmar si ese cuadro oscurece toda la pantalla. Solo diagnóstico, no cambia el render.
37. **Prueba de pantalla negra (WP_SKIP_FADE).** Con `WP_SKIP_FADE=1`, `gx.cpp` omite los dibujos de ~1 unidad. Sirve para ver si hay escena debajo que el cuadro tapa. Por defecto no cambia nada. Hallazgo en los logs: el cuadro aparece tras pulsar B y se repite idéntico cada fotograma; la escena queda estática desde ~3 s.
38. **Layout táctil según la referencia.** En `TouchOverlay.java`, B y A se colocan en las esquinas inferiores con radio grande (parte del botón queda fuera de pantalla, como en la imagen) y + en la esquina superior derecha. Cruceta y menú sin cambios.
39. **Prueba WP_SKIP_FADE como ajuste.** La prueba de la entrada 37 pasa a ser el ajuste `video.skip_fade` (también variable `WP_SKIP_FADE`). Los logs de la sesión anterior no la tenían activa.
40. **Ajuste de prueba en la app.** `video.skip_fade=1` se escribe en `games/rhf/settings.ini` al importar el zip (`GameOptions.java`) y el valor por defecto del repo también es 1. Esto solo es para el diagnóstico de pantalla negra; hay que volver a 0 cuando se cierre el caso.
41. **Pantalla negra al salir de la app y al apagar el celular.** Los logs (files_1, sesión larga) muestran que el juego deja de correr unos 9 s (pausa de la app) y al volver el audio va con retraso; luego sigue renderizando. El contexto solo se enlazaba al volver de segundo plano (`DID_ENTER_FOREGROUND` / `WINDOW_RESTORED`). Ahora `WINDOW_SHOWN` y `WINDOW_EXPOSED` también piden re-enlazar, y un `SDL_GL_SwapWindow` fallido se registra (`[surface] swap failed`) y pide re-enlace. Pendiente probar en el dispositivo.
42. **Logs de stderr cortados.** `rhf_stderr.txt` se escribía con búfer de 4 KB tras `freopen`, así que el final de cada sesión (y los `[surface]` posteriores a la pausa) se perdía. Ahora `setvbuf(stderr, _IONBF)` en `main.cpp`. Además, `[surface] swap failed` se limita a los primeros mensajes y luego uno de cada 300, para no saturar el log en segundo plano. Hallazgo en la sesión files_22ee2e: el swap falla con `EGL_BAD_SURFACE` en cuanto `focused=0`, y no se pudo ver si se recupera al volver.
43. **Se quita el filtro de skip del fundido.** `gx.cpp` vuelve a dibujar todo; se mantiene solo el diagnóstico `[fade]`. Se quita `video.skip_fade` de `settings.cpp` y de `GameOptions.java`. Las sesiones con el negro inicial no tenían el skip activo: el skip no era la causa de ese negro, y dejarlo era un parche global innecesario.
44. **Log de causa del negro al salir de la app.** Tres fuentes en la misma carpeta que `rhf_log.txt`: (a) `rhf_lifecycle.txt` (Java: onStart/onResume/onPause/onStop/onDestroy con `isFinishing`, pantalla encendida/apagada, desbloqueo, memoria, con hora y PID); (b) `rhf_stderr.txt`: `[lifecycle] …` por cada evento de SDL (background, foreground, ventana oculta/ocluida/minimizada/restaurada, foco); (c) `[surface] rebind ok|FAILED flags= size=` al re-enlazar, y `[surface] swap failed flags=` / `swap recovered` en el swap. Con esto se ve el orden exacto entre Android y el render.
45. **Revisión del repo de Wario (ultrawide y arranque) y aplicación en RHF.**
    - *Ultrawide sin estirar en Wario.* La proporción de la imagen nunca se toca: el aspecto se decide al
      arrancar (`DisplaySettings`, `SCGetAspectRatio`), y en "Fill" el juego dibuja más escena en vez de
      estirar la imagen: la cámara 3D se ensancha por proyección (`gx_dynamic_aspect.h`, Hor+), los culls y
      los límites de sala se escalan (`wario_widescreen.cpp`) y los paneles 16:9 se ocultan. En RHF esto no
      aplica tal cual: el EFB es fijo (640×528) y el juego es casi 2D, así que no hay escena fuera del marco.
    - *Lo que sí se aplica:* el fondo difuminado (`video.wide_backdrop`) rellena los lados sin estirar nada.
      Antes estaba apagado porque se sospechó que causaba la pantalla negra (entrada 31), pero el análisis del
      código no encuentra ningún estado de GL que lo provoque (`plain_state()` desactiva scissor, blend y
      depth antes de dibujarlo). La pantalla negra de aquellas sesiones coincide con el aviso que no avanzaba
      por las pulsaciones cortas (entrada 34). **Cambio:** `GameOptions` escribe `video.wide_backdrop=1` en
      cada arranque (`SetupActivity` llama a `writeSettingsFile` siempre), así que también aplica a
      instalaciones existentes. Pendiente probar en el dispositivo en un teléfono 20:9.
    - *Arranque en Wario.* Aviso de la correa → `StrapScene__CheckInput_Skip` acepta la entrada en cuanto
      el juego lo permite → `NotifyStrapInputAccepted` levanta la cubierta de inicio 60 fotogramas después,
      y la cubierta espera además a que los shaders de arranque estén compilados (hasta 3 min). Así el
      usuario nunca ve los fotogramas de transición ni los tirones de compilación. RHF no tiene ese gancho
      (no hay direcciones de función ni cubierta), y la cubierta por sí sola no arregla un negro si la
      transición del juego no avanza. Por eso el plan de pruebas abajo mide primero si el aviso avanza.
    - *Aclaración en `games/rhf/game.cpp`:* `notice_module` ("boot") e "inst"/"mg" son nombres de Wii Party.
      RHF no tiene módulos REL, así que `skip_notices` no puede activarse aunque se encienda. Se documenta.
    - *Seguridad:* `android/rhf-release.jks` está versionado. El CI ya recibe el keystore por secreto
      (`RHF_KEYSTORE_BASE64`). Se añade `*.jks` a `.gitignore`. No se borró el archivo: si la app ya está
      instalada con esa clave, cambiarla impide actualizarla. Recomendado: sacarlo del historial (`git rm
      --cached` y, si el repo alguna vez fue público, rotar la clave).
    - *Plan de prueba en el dispositivo (una sola sesión):* (a) abrir la app y tocar A en el aviso de la
      Wii Remote; (b) mirar `rhf_stderr.txt`: deben aparecer `input buttons=0x…` con el bit de A, y después
      el título; (c) si la pantalla queda negra, buscar `[fade]` en el mismo archivo: el número de llamadas
      indica si el juego sigue dibujando; (d) en un 20:9 comprobar que los lados muestran el fondo difuminado
      y que la imagen no se deforma (`[proj] ortho visible` da la proporción real del 2D).
46. **Logs de la sesión files.zip (pantalla negra).** Hechos verificados en `rhf_stderr.txt` y `rhf_log.txt`:
    - El juego corre a ~60 fps durante toda la sesión: el frame no se congela, el renderer sí dibuja.
    - Las primeras pulsaciones son B (`0400`), alternadas con A (`0800`) y A+B (`0C00`). El primer cuadro de
      pantalla completa (`[fade]`, proyección ortográfica de 1 u) aparece justo después de esa secuencia.
    - Desde entonces el cuadro se repite cada fotograma con los mismos vértices y color; el juego sigue
      dibujando debajo (cambian los canvas 832 u y 608 u y los draw batches).
    - Entre los segundos 36 y 44 el número de vértices es idéntico (58 680) cada segundo: la escena de abajo
      está congelada en un bucle de dibujo, no el renderer.
    - `RFL_DB.dat` no existe (-106) a los 2,8 s. Es un error no fatal en el flujo de logs; por sí solo no
      explica el negro. Las recomps de Wario y NSMBW siembran `RFL_Res.dat` desde `RFLRes01.arc`, que sí existe
      en la carpeta extraída; `RFL_DB.dat` es otro archivo y no se siembra en ninguna de ellas.
    - Audio: 254 arranques tardíos y 79 % de la CPU en el DSP entre 10 y 11 s, con un frame de 677 ms. Es un
      tirón de rendimiento, probablemente no la causa del negro.
    - **Límite del diagnóstico:** los logs `[fade]` (60) y `[proj]` (200) tenían tope y se cortaron antes del
      final de la sesión, así que no se sabe si el cuadro sigue al final. Ese tope se reemplaza en esta entrega
      por un resumen por segundo (`[diag]`) y la luminancia del frame (`video.diag_luma`).
    - **Hipótesis principal (sin confirmar):** un pulso de B durante el aviso dispara un fundido a negro que el
      juego no termina. Prueba: repetir la sesión sin tocar B (solo A y +) y mirar si aparece el cuadro.

    **Ultrawide "lleno sin estirar" (nuevo, `video.ultrawide_fill`).** Se siguió el enfoque de NSMBWiicompiled
    (21:9 "sin deformación") y el de MKW (`gx_dynamic_aspect.h`): el canvas 2D de 832 u (16:9) se ensancha por
    `factor = aspecto_superficie / 16:9`, dividiendo la escala X de la proyección (`begin_projection`). El EFB
    sigue siendo de 640 px, así que el contenido no se estira: se ve más escena. Solo se tocan los canvas de
    832 u y 608 u; los cuadros de ~1 u (fundidos) siguen cubriendo la pantalla. La presentación usa el aspecto
    real de la superficie (`update_fill_mode`), y el mapeo del puntero (`image_point`) también, así que el puntero
    sigue al dedo en la pantalla completa. Con 2772x1280 (19,5:9) el factor es ~1,22.
    - Límite: en RHF la escena extra solo aparece si el juego dibuja fondos más allá de 832 u. Eso hay que verlo
      en una captura (`WP_SAVE_FRAME` o la pantalla del móvil). Si el fondo termina en el borde 16:9, quedará
      vacío a los lados; en ese caso NSMBW muestra el mismo comportamiento y compensa con el HUD en los bordes,
      que aquí no está implementado.
    - Verificación: `gx.cpp`, `video_sdl.cpp` y `settings.cpp` compilan con `g++ -std=c++20 -Wall -Wextra`
      contra los headers del motor (commit `dddb9ce`) sin advertencias. No se ha probado en el dispositivo.
47. **Corrección del build de CI (fallo de enlace).** El run del workflow falló al enlazar `libmain.so`:
    `ld.lld: error: undefined symbol: wp::gx::g_ultrawide_factor`. Causa: los globales de la entrada 46 se
    definieron dentro del `namespace {}` anónimo de `gx.cpp`, así que tenían enlace interno, mientras que
    `video_sdl.cpp` los declara `extern` en `wp::gx`. La verificación de sintaxis de la entrada 46 no lo
    detectó porque no enlaza. Corrección: `g_ultrawide_factor` y `g_diag_*` se definen fuera del namespace
    anónimo. Comprobado con `nm`: `gx.o` define `wp::gx::g_ultrawide_factor` (símbolo D) y `video_sdl.o` lo
    referencia (U). Es el único símbolo indefinido del log.
    - Lección: para cambios en el overlay hace falta compilar objetos y revisar con `nm`, no solo `-fsyntax-only`.
