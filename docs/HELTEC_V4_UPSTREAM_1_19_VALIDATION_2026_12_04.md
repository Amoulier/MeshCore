# Integración de MeshCore 1.19.0 en el fork Heltec V4

**Informe técnico del 4 de diciembre de 2026.** La matriz normal terminó correctamente: diez roles y veinte imágenes verificadas. Las pruebas físicas recibieron todos los paquetes conocidos: 32 durante el diagnóstico de sueño y 16 con el firmware BLE normal. Los registros globales de ambas pruebas conservan su resultado fallido por los motivos detallados más abajo. El corte completo de alimentación aprobó la comprobación de conservación y arranque. El usuario confirmó la comprobación final del teléfono y la pantalla.

## Fuentes y alcance

| Referencia | Commit |
| --- | --- |
| Base estable del fork, v1.2.0 | `8fa0f3730ab5f51a3b27c5cf56f8da91982b76b4` |
| [`main` oficial, commit integrado](https://github.com/meshcore-dev/MeshCore/commit/a2921870ce519bc05db29e1a8aa6d717ba19624c) | `a2921870ce519bc05db29e1a8aa6d717ba19624c` |
| Ancestro común | `65aa1138ae0506703cab74d5e94bb924bd4516b4` |
| Merge de la integración | `01365c855ccac53228389c48395bfe83bdaa71e1` |
| Corrección de las interfaces locales de servidor | `5a1225d49f782bc4d3f08be793bd436a3b01d6e8` |
| Árbol después de esa corrección | `432f16d3a4cf359db3a268bbf80ae40ef8abd796` |

La [publicación oficial Companion 1.19.0](https://github.com/meshcore-dev/MeshCore/releases/tag/companion-v1.19.0), del 3 de diciembre, apunta al commit integrado. Sus [notas oficiales](https://blog.meshcore.io/2026/12/03/release-1-19-0) describen las novedades y correcciones de esa base. Los tres enlaces se comprobaron durante esta integración.

La integración se preparó en `integrate/upstream-2026-12-04` y se incorpora a `main`. Se conservan los diez entornos Heltec V4 OLED del fork y sus imágenes de aplicación y completas. No se ha publicado una nueva versión estable durante esta etapa de integración.

La imagen diagnóstica utilizada se compiló desde el merge `01365c85` y se identifica como `v1.19-d01365c8`. La matriz normal se compiló desde `5a1225d4` como `v1.19-h5a1225d`. La corrección posterior al merge afecta a las interfaces de pantalla de los servidores. La procedencia y las huellas de cada imagen deben acompañar los resultados de su ensayo.

## Mejoras oficiales incorporadas

- La base de protocolo, contactos e interfaces incorpora MeshCore 1.19.0. Las preferencias de Companion pasan a `src/helpers/CompanionNodePrefs.h`, conservando las claves y extensiones locales.
- Repeater y Sensor incorporan una contraseña de administración de sólo lectura y las reglas de permisos oficiales. Los accesos con contraseña compartida se mantienen como sesiones transitorias, y la política de expulsión protege administradores y contactos persistentes. Los archivos ACL mantienen el guardado transaccional del fork y excluyen esas sesiones transitorias.
- El control de radio incorpora los comandos y límites oficiales, incluido el ajuste del ciclo de trabajo, los valores TX con signo y los intervalos AGC superiores a 255 segundos. Se conservan las validaciones locales de números completos, valores finitos y rangos.
- La pila GPS incorpora la separación entre proveedor y controlador, el modo periódico oficial, la adquisición puntual, la configuración del primer fix y las consultas de estado y diagnóstico. El tratamiento NMEA incluye espacio adicional para lecturas seguras, preferencia por un fix 3D reciente y sincronización de hora condicionada a mensajes recientes y fechas válidas.
- La infraestructura oficial de protección GPS contra posiciones u horas sospechosas queda disponible bajo su opción de compilación `GPS_GUARD`. Su presencia en el código no constituye una activación por defecto ni una validación física de esa protección en el Heltec utilizado.
- Se incorpora el sondeo alternativo INA219 en las direcciones `0x40` y `0x41`. Cada instancia conserva su callback de lectura para que dos dispositivos presentes no terminen consultando la última instancia inicializada.

## Protecciones y comportamiento del fork conservados

### Datos persistentes y actualización

El montaje seguro de SPIFFS se ejecuta antes de inicializar la radio y antes de cargar o crear la identidad. Un fallo de montaje de una partición con datos detiene el arranque normal y presenta un diagnóstico. La primera inicialización sólo puede formatear una partición verificada por completo como borrada, con lecturas correctas y permiso de escritura.

Las preferencias, contactos, canales, ACL y regiones conservan sus protecciones de escritura, archivos temporales y recuperación. La identidad mantiene la validación del par de claves y la búsqueda entre sus archivos principal, de respaldo interno y temporal. Las preferencias activas de Solar permanecen en `/repeater_prefs.json`, separadas de `/prefs.json` de Companion.

Las consultas `get ...` de radio y placa no guardan preferencias por el mero hecho de encontrar un objeto marcado como modificado. Los cambios de administración GPS usan el guardado específico que evita sustituir la posición estática del propietario por las coordenadas dinámicas del receptor.

La protección de montaje evita el borrado automático frente a ese fallo concreto. La recuperación de cualquier corrupción arbitraria y la interrupción eléctrica de una escritura siguen teniendo límites. Las pruebas locales de SPIFFS usan fallos simulados. La prueba física de pérdida total de alimentación realizada en noviembre pertenece a la versión anterior documentada y no califica automáticamente esta integración.

### GPS y energía

Las preferencias legadas `gps.cycle` y sus campos de activación, adquisición, descanso y espera de fix continúan guardándose. Su valor predeterminado mantiene desactivado el ciclo local. Configurar el ciclo conserva la solicitud independiente del propietario.

Cuando se activa el ciclo local, éste controla los tiempos y desactiva el segundo programador periódico del proveedor. Al desactivarlo se puede volver al período oficial guardado. La transición desde un receptor periódico en descanso inicia correctamente la adquisición local, y desactivar el ahorro global reanuda el receptor autorizado.

El arranque con GPS desactivado conserva la supresión de sondeo y de apertura UART. El controlador mantiene operaciones de encendido y apagado idempotentes, referencia compartida de VEXT y cierre UART al apagar. Las consultas de estado y telemetría conservan la posición cacheada durante el descanso, sin reabrir el receptor. El ciclo exige una secuencia nueva de fix y conserva el cálculo de antigüedad con el temporizador de 64 bits del ESP32.

La sincronización RTC conserva el paso de época de 32 bits sin signo para fechas posteriores a 2038. Los ensayos actualizados exigen mensajes NMEA frescos. También comprueban que una petición explícita de sincronización no reutilice la fecha del fix cacheado para una nueva secuencia GGA.

### Radio, BLE y pantalla

Se conserva la política FEM del fork para la potencia máxima configurada, el perfil de recepción y el receptor LoRa activo durante las ventanas de sueño MCU. Las cifras de salida FEM son estimaciones de la tabla de correspondencias. La integración no incluye una medición conducida de potencia.

Se mantienen las condiciones de sueño que consideran USB, BLE, Wi-Fi, GPS, pantalla, zumbador y trabajo pendiente. La suspensión y reconstrucción BLE conserva las protecciones locales de reconexión. La reconexión del firmware BLE normal se comprobó físicamente. La prueba de sueño corresponde a una imagen diagnóstica con una ventana de prueba USB y no acredita por sí sola el sueño en batería del firmware normal.

La refactorización oficial había dejado los servidores sin instancia `ui_task` y con una llamada incompatible a su interfaz local. El primer intento de Solar falló al compilar. La corrección `5a1225d4` restaura las instancias estáticas y las firmas originales de Repeater, Room y Sensor, junto con los archivos locales de Room/Sensor. Solar conserva su clase previamente auditada, incluida la recuperación con PRG y la visibilidad de aproximadamente 20 segundos. La interfaz Companion conserva su ruta nueva.

## Validación de software disponible

La ejecución `host-tests-attempt4.log` aprobó **262 de 262 casos** en los siete entornos nativos. La suite incluye el baseline local de 212 casos, pruebas oficiales adicionales y regresiones de integración para preferencias, GPS y protocolos.

Las regresiones GPS añadidas cubren la conservación conjunta de los campos oficiales y `gps.cycle`, los límites del nuevo parser de duración, la prioridad entre ambos programadores, las transiciones de energía y los requisitos de tiempo NMEA fresco. Se mantienen las 16 pruebas del montaje seguro SPIFFS y las pruebas de política de radio, colas, interfaces, paquetes, textos, telemetría y preferencias.

La modificación posterior `5a1225d4` se limita a los puntos de entrada y archivos de pantalla de servidores. Su validación de compilación está incluida en la matriz normal completa. El manifiesto acredita que los diez entornos terminaron correctamente y produjeron veinte imágenes.

| Entorno normal compilado | Función |
| --- | --- |
| `heltec_v4_solar_repeater` | Solar Repeater |
| `heltec_v4_expansionkit_repeater` | Repeater con accesorios |
| `heltec_v4_repeater_bridge_espnow` | Puente ESP-NOW |
| `heltec_v4_room_server` | Servidor de sala |
| `heltec_v4_terminal_chat` | Chat por terminal |
| `heltec_v4_companion_radio_usb` | Companion USB |
| `heltec_v4_companion_radio_ble` | Companion BLE |
| `heltec_v4_companion_radio_wifi` | Companion Wi-Fi |
| `heltec_v4_sensor` | Sensor |
| `heltec_v4_kiss_modem` | Módem KISS |

El manifiesto normal registra veinte imágenes verificadas, una de aplicación y otra completa por entorno. Los controles comprueban cabeceras ESP32-S3, checksum y huella incorporada, tabla de particiones, capacidad de los dos slots, aplicación en `0x10000`, igualdad de sus bytes dentro de la imagen completa, versión y fecha cuando el rol las incorpora, y ausencia de marcadores de prueba y del PM experimental. Las excepciones de versión de los roles que no la exponen están descritas en el manifiesto. Se utilizó el SDK normal; la matriz no accedió al hardware ni publicó archivos.

## Condiciones de las pruebas físicas

Se utiliza un **Heltec de pruebas nuevo**, alimentado sólo por USB, sin batería ni GPS conectado. El usuario no dispone de medidor de corriente. La referencia es el MuziWorks autorizado, con su firmware `v1.18-sb2-rc1` y su configuración existentes. El dispositivo de MeshMonitor queda excluido.

El usuario autorizó igualar la radio y los canales del Heltec con los de Muzi. El proceso de canales verificó cuarenta ranuras y obtuvo igualdad de los campos visibles del protocolo. Los nombres y el material de acceso sólo se trataron en memoria; el registro contiene únicamente conteo, igualdad y ausencia de cambios en la referencia. No se exportaron contenidos privados ni se crearon respaldos externos del Heltec. El sincronizador no vacía canales ajenos: el preflight se detiene antes de escribir si encuentra contenido del destino fuera del conjunto permitido.

La igualdad de canales está limitada por el protocolo: compara exactamente el nombre hasta su terminador y los 128 bits expuestos. El relleno no definido del nombre se normaliza para comparar; el protocolo no permite comprobar los bits superiores de un posible material de acceso de 256 bits. La sincronización no acredita una entrega autenticada de mensajes por esos canales.

### Instalación y enlaces Bluetooth

La instalación diagnóstica inicial escribió y verificó una imagen completa. Ese paso no acredita conservación de los datos que hubiera tenido el Heltec antes de preparar esta etapa. Un intento RF inicial terminó durante la conexión USB sin enviar sondas; se conserva como intento fallido, sin convertirlo en una prueba de radio.

El emparejamiento seguro del diagnóstico terminó correctamente y la reconexión sin un nuevo emparejamiento quedó verificada. Su parámetro temporal de autenticación se devolvió al valor anterior y no quedó una restauración pendiente. Esta prueba corresponde al diagnóstico `v1.19-d01365c8` y no sustituye la prueba del firmware normal.

Después de que el usuario alternara Bluetooth en Muzi, una comprobación de transporte de 36 segundos terminó correctamente con una sola conexión, usando el vínculo existente. El uptime pasó de 288.818 a 288.848 segundos sin un reinicio observado. La prueba no solicitó transmisiones RF ni modificó sus ajustes. El firmware y la radio de Muzi se mantuvieron durante esta etapa; no se instaló nada en ese dispositivo.

La instalación posterior del Companion BLE normal `v1.19-h5a1225d` terminó correctamente mediante escritura de aplicación. El registro acredita archivo verificado, particiones protegidas fuera de la aplicación sin cambios y cierre del puerto. El indicador de arranque del instalador continúa siendo falso porque ese programa no califica el arranque de aplicación: el arranque real se acredita por la lectura y la prueba BLE normal posteriores.

### Recepción durante el sueño: diagnóstico USB

Se completó una ventana diagnóstica de 120 segundos con BLE suspendido, pantalla desactivada y receptor GPS apagado. El puerto USB se cerró después de armar la prueba; el cable continuó alimentando el equipo. Muzi envió 32 paquetes sintéticos conocidos a intervalos de dos segundos.

El colector recibió **32 de 32 paquetes sin duplicados**. Se observaron **5.283 entradas en sueño y 105.939 ms dormido**. El enlace USB se recuperó automáticamente al terminar la ventana, el uptime continuó, los errores internos de sueño y BLE permanecieron en cero y se conservaron la identidad, radio, repetición, política TX, perfil RX y ajustes GPS observados.

El resultado global original permanece **FAIL**. De sus 24 comprobaciones, 22 fueron correctas y dos fallaron: los contadores globales de errores RX aumentaron uno tanto en Heltec como en Muzi. El bitmap completo demuestra la recepción de los 32 paquetes identificados, pero no demuestra ausencia total de errores de recepción en todo el tráfico observado.

Además, la restauración automática del programa de prueba falló por `UnboundLocalError`: el cierre Python asignaba la variable del DUT sin declararla `nonlocal`. Ese defecto pertenece al programa de pruebas; no demuestra un fallo del firmware. El registro original mantiene `settings_restored=false` y no se modificó. Un registro posterior independiente acredita la restauración de los controles temporales y enlaza con la huella del registro original intacto.

Se corrigió únicamente esa declaración en `sleep_usb_rx_diagnostic.py`. Su SHA256 después de la corrección es `b2e130d33e604dea1627aca262507dd63ae0e09bfa22231d304437b09e1d44d4`. El análisis sintáctico y cinco escenarios aislados con dobles de prueba aprobaron: DUT disponible, ausente, averiado, ausencia de estado previo y fallo de recuperación. No se repitió la prueba RF para validar esta corrección del programa.

Esta prueba acredita sueño MCU y recepción simultánea en la imagen diagnóstica durante la ventana USB. No acredita consumo, autonomía, funcionamiento en batería, suspensión de todo el equipo, adquisición GPS ni conservación durante una interrupción eléctrica.

### Companion BLE normal

Con el firmware normal se comprobaron ocho paquetes sintéticos por dirección, **16 de 16 entregados exactamente una vez dentro de la ventana de cinco segundos**. No hubo tramas de prueba malformadas. La desconexión y reconexión BLE sin repetir el emparejamiento aprobaron. Se conservaron la metadata, radio y repetición de ambos nodos, así como la política TX y el perfil RX del Heltec. Los uptimes continuaron y los enlaces terminaron sin errores de cierre.

El registro normal mantiene **FAIL** porque una sola comprobación de sus 17 resultó falsa: `dut_new_rx_errors_zero`. El contador global de errores RX del Heltec aumentó uno; el de Muzi no aumentó durante esta ejecución. Las otras 16 comprobaciones aprobaron. La recepción exacta de las sondas conocidas y la reconexión funcional están acreditadas; la condición global de cero errores RX no lo está.

En ninguna de las dos campañas se identificó un paquete de prueba perdido o duplicado. Tampoco se identificó la trama concreta que incrementó los contadores globales. Por tanto, no se atribuye ese incremento a ruido, CRC, sueño, al fork ni a una causa específica. Los ensayos RF emplean tráfico sintético RAW: no califican mensajes LoRa cifrados, alcance o sensibilidad del receptor.

### Corte total de alimentación

La prueba de corte completo de alimentación terminó **PASS** con el firmware normal `v1.19-h5a1225d`. El usuario confirmó el corte físico; el programa observó la desconexión y la reconexión posterior. El código de causa de reset fue **PowerOn, valor 1**, y el uptime pasó de 266 segundos antes del corte a 4 segundos después, acreditando un arranque nuevo.

La comprobación posterior conservó la identidad, los parámetros de radio y políticas TX/RX, las cuarenta ranuras de canales y el vínculo Bluetooth autenticado existente. Los campos de canales se compararon en memoria con los límites del protocolo indicados arriba. No se accedió a Muzi ni a puertos serie, no se enviaron setters ni órdenes de transmisión o de reset, y no se solicitó un nuevo emparejamiento. No hubo errores de cierre.

La duración del corte físico no se midió de forma independiente. Este ciclo acredita arranque y conservación de los campos lógicos observados después de un corte en reposo. No acredita la integridad de todos los archivos internos ni reproduce una interrupción durante una escritura o una corrupción SPIFFS. Los escenarios de fallo de montaje y escritura siguen cubiertos por simulación y revisión de código.

La sesión Bluetooth del computador también figura restaurada al estado original en `host-bluetooth-session.json`. El usuario confirmó la comprobación solicitada de conexión al teléfono, canales y pantalla. Es una observación manual, adicional a las comprobaciones instrumentadas.

## Auditoría final del mantenimiento periódico y CI

La comprobación final detectó una segunda llamada a `board.loop()` incorporada por la combinación de cambios locales y oficiales en Repeater, Room, Sensor y KISS. La corrección `13b9a674f5227edc52bee89e4b1b19f694de74d9` conserva la primera llamada y elimina la duplicada. El auditor de CI ahora cuenta también las llamadas con comentarios finales. Su bloque completo se ejecutó localmente con Git Bash: los seis puntos de entrada mantienen una llamada a mantenimiento, una a reposo y un montaje seguro. La regresión detecta las cuatro duplicaciones anteriores.

Tras esa corrección se recompilaron las seis variantes afectadas: Solar, ExpansionKit, Bridge ESP-NOW, Room, Sensor y KISS. Las seis aprobaron; sus doce imágenes adicionales verifican cabeceras ESP32-S3, checksum, digest, particiones, aplicación exacta en `0x10000`, tamaños y ausencia de hooks de diagnóstico y PM experimental. La versión de esta revalidación es `v1.19-h13b9a67`. Las veinte imágenes de la matriz inicial se conservaron intactas como evidencia histórica.

Los tres Companion y Terminal conservan exactamente sus fuentes de firmware respecto de `5a1225d4`; por eso las comprobaciones del BLE instalado `v1.19-h5a1225d` siguen correspondiendo a su código. La revisión estática de 619 includes en 153 archivos retenidos tampoco encontró discrepancias de mayúsculas en rutas locales.

GitHub rechazó el inicio de `heltec-v4-ci.yml` con HTTP 422: Actions está desactivado en `Amoulier/MeshCore`. No se cambió esa configuración. La validación descrita es local en Windows, incluido el bloque de auditoría ejecutado con Git Bash; no se declara una ejecución Linux ni un CI remoto aprobado.

## Evidencia local

| Evidencia | Resultado conservado |
| --- | --- |
| `host-tests-attempt4.log` | 262/262 aprobados. SHA256 `1a4d3a67fb0991460231f2d21703e9d04354c276facd842dccd330839d3b0959` |
| `normal/build-results.json` | PASS, diez roles y veinte imágenes. SHA256 `758d6f5db0e6fc34464d1af24dde9b71286e88eefd832ff1b2ddefd5a4a50099` |
| `new-heltec-install-1796436417050435100.json` | PASS de instalación normal; regiones fuera de la aplicación sin cambios. SHA256 `5251adb410d0338d99cefd386b595debd494e700b2a304c995f8cd69533570c6` |
| `channel-sync-attempt-1796436355603045500-00b3e7.json` | Cuarenta ranuras verificadas, igualdad verdadera y referencia sin cambios. SHA256 `daba76fed55f7622fb538626c236f60008f204521ae3d4e1cd074db807930621` |
| `debug-ble-pair-provision-1796435952163225400-276832.json` | PASS; autenticación temporal restaurada. SHA256 `634814d60e8ae7aa425fede510103dc559e93fd0f10feaff38158a9a47b27d9a` |
| `muzi-transport-readonly-36s-1796436072494096300-297d5c.json` | PASS, transporte estable y lectura sin modificar ajustes. SHA256 `9751a13d1ce6b072ddcdea1e375dd155c7062139cd227e5f02027769da451815` |
| `usb-sleep-rx-attempt-1796436111162589500-6dd2c1.json` | FAIL global conservado; 32/32 y duplicados cero, errores RX globales +1 en ambos nodos, restauración del programa fallida. SHA256 `98d939a072c661ac94f2246f0d72b5a9b92416a54cd73c01385ad70f5c35c562` |
| `sleep-controls-restored-1796436323641105800.json` | PASS de restauración posterior, con referencia al registro original. SHA256 `24a24214ae585b40c2cb0b6befb0153367d418e0b19f96dafd02698616c66e0d` |
| `ble-validation-normal-1796436494779041300-736a11.json` | FAIL global conservado; 16/16 exactos y reconexión correctos, error RX global nuevo en DUT. SHA256 `4f4e7e6fc3ca0941b91d60e2c238b3ecc5b0bccc611682be98dcb69cf73354d7` |
| `power-cycle-config-readonly-1796436705723331400-92f373.json` | PASS de corte completo, arranque nuevo y conservación lógica observada. SHA256 `0da1305b12cb75ec4f8c468b26af6cbdc85ddf688d0aa4ba17419302cdc67fb8` |
| `host-bluetooth-session.json` | Sesión del computador restaurada. SHA256 `6eab7873d60f5142aecaab46855c68a6d35e54c5b05acf1782756e59a3cc762b` |
| `postfix-loop-audit/build-results.json` | PASS, seis variantes recompiladas y doce imágenes posteriores al ajuste. SHA256 `476e13ba0e93241cc9757bca64d9fa60b95912b23330c2d3841fb70d4a8cee28` |
| `github-ci-unavailable-13b9a67.json` | Ejecución remota rechazada por Actions desactivado; alternativa local completada. SHA256 `24da189e3a452057fd40966102d4d2d53ee106a7f0b1cf06b8278abf99e52953` |

## Resultado y límites de la validación

La validación de software es **PASS: 262 pruebas host y diez roles con veinte imágenes verificadas**. La aceptación funcional de los paquetes conocidos es **32/32 durante el diagnóstico de sueño y 16/16 con el firmware BLE normal**, junto con reconexión correcta. El corte completo y la conservación lógica observada también aprobaron. Los resultados globales estrictos de las dos campañas de paquetes permanecen **FAIL** por los incrementos RX indicados, además del fallo de restauración del programa de sueño ya corregido y compensado mediante un registro separado. No se declara una campaña con cero errores globales de radio ni se atribuye una causa a esos incrementos.

El usuario confirmó la comprobación final del teléfono y la pantalla. La actualización del código y la instalación del firmware normal quedan documentadas con este alcance. Los resultados globales fallidos permanecen intactos; no se ha generado una nueva release en esta etapa.

Quedan fuera de la evidencia física actual el funcionamiento con batería, la descarga completa, el consumo y la autonomía, un fix GPS o UTC real, la potencia y sensibilidad RF medidas, el alcance, el enrutamiento controlado con tres nodos y un ensayo prolongado. Las compilaciones de Wi-Fi, ESP-NOW y roles de servidor no sustituyen sus ensayos físicos. El sueño del diagnóstico USB tampoco sustituye una prueba de la política de sueño de la imagen normal con batería.
