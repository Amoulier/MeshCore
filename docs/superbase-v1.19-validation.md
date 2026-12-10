# SuperBase: integración de MeshCore 1.19 y validación

Estado: **en revisión interna; publicación detenida**. Esta matriz pertenece a
la rama existente `feature/superbase-companion-ble`. No reutiliza como prueba
física de esta versión los resultados de `v1.18-sb2-rc1`.

## Fuentes y alcance

- Main oficial: `0ec908371c9e3e6c9244edff323990cfcf794a88`.
- Último SuperBase publicado: `59b6896a07a571ef6ce445290417ac5945d9fbf3`.
- Integración existente al comenzar esta revisión:
  `2d9bd3f484dbce84a626fe5a14de122c50b0ea27`.
- Versión preparada: `v1.19.0-sb1`, Companion Bluetooth para Muzi Works SuperBase
  Base Uno/Super IO, nRF52840/SX1262.

Se conservan las páginas LEDs/Buzzer y sus iconos aprobados, seis controles,
Atrás para apagar pantalla y centro para despertarla, emojis, Bluetooth/BAS,
las cinco políticas de audio, preferencias persistentes y actualización con
vínculo. El GPS depende exclusivamente del interruptor físico: Mode 1 apagado,
Mode 2 encendido, incluso al arrancar. Las órdenes de software, preferencias
anteriores y modos de adquisición no pueden sustituir esa decisión. El apagado
normal del equipo sí corta la alimentación de los periféricos.

## Validación de software

| Comprobación | Resultado de esta revisión |
| --- | --- |
| Pruebas nativas de protocolo, serialización, preferencias y KISS | PASS: 95/95 en Windows. |
| Regresiones específicas SuperBase y errores simulados | PASS en Windows y Linux: batería, cargador, seis botones, políticas de sonido, persistencia, recuperación RX, protección TX/CRC y preparación DFU. |
| UI real: controles, persistencia, temporizadores y alertas | PASS: 15/15 escenarios en Windows y con ASan/UBSan. Compila métodos reales con entradas/salidas simuladas; verifica que los cuatro bitmaps aprobados siguen intactos. |
| GPS: proveedor/controlador reales y todas las rutas de software | PASS: parser MicroNMEA 2.0.6, controlador, proveedor, gestor y preferencias reales. SuperIO con/sin GPS_GUARD y control genérico; preferencias antiguas, comandos, adquisición única/periódica, sentencias incompletas, fix anterior, rollover y rebotes en ambas direcciones. |
| Guardado incompleto, reintentos y protección del bucle DFU | PASS: 29 posiciones de escritura incompleta, 27 antes inadvertidas; fallo de apertura/temporal/renombrado, recarga JSON, reintentos y cancelación junto al CAS atómico. |
| Corte de periféricos antes de SYSTEMOFF por protección | PASS del método real con GPIO/tono simulados: cuatro motivos, alimentación cortada antes de SYSTEMOFF, despertar conservado, sin acceso a flash/I²C antes de inicializar almacenamiento. |
| Ejecución con ASan/UBSan en Linux/WSL | PASS de las cuatro suites específicas. |
| Compilación ARM de producción | PASS: aplicación de 494.392 bytes; RAM estática informada de 148.240 bytes. CAS de byte sin bloqueo, sin dependencia externa de operaciones atómicas. |
| Coincidencia de aplicaciones UF2/DFU y límites flash/RAM | PASS: aplicación desde 0x26000, RAM reservada para DFU excluida y misma carga útil en los dos instalables. |
| Ausencia de diagnósticos/trazas internas en el instalable | PASS de la inspección del ELF de producción. |
| Revisión independiente de las correcciones | PASS de revisiones cruzadas de UI, guardado/DFU y GPS; los hallazgos de cancelación, reentrada y rebote quedaron corregidos y cubiertos por regresiones. |

Los binarios de producción auditados tienen estas sumas SHA-256:

- DFU ZIP: `2cf75b650ec0089707172f06a4d76c10f3b4714c10ef05de20c1170d8c2d42b8`.
- Aplicación UF2: `335351eb7a82962ca154139930544b85c48a23cb2cbba8a2d2c8af6eab9a29dd`.
- ELF: `f438e22b593b48fe3cd50eb85457661d60de834fc16da9511cbeeb6b2bdf76e4`.

Tras la prueba interna por USB se restauró la aplicación exacta de producción.
El ZIP de restauración, regenerado del mismo código, tiene SHA-256
`38a0e9094d30c22b6326086591f2c28411d460293f976aef715a6ba9aa1dd770`:
los metadatos del contenedor difieren, pero UF2 y ELF coinciden con las sumas
anteriores y la aplicación binaria tiene SHA-256
`2eb351f256bf614d1def9afb4eeaf75c64592163412fc62ebd88ef8a2b2b2ed4`.
La reproducción se hizo desde las fuentes, sin leer ni respaldar el firmware
del nodo. La imagen temporal de pruebas USB ya no está instalada.

La huella normalizada de entradas del repositorio, excluidos los documentos
Markdown, es `7405a6273fc57d90d7d364f201c9ef4cc51aea3ec2cf6b34a0ae8405cee9ec27`.
Se comprobó que permaneció constante durante compilación y pruebas. La
instalación USB exige coincidencia con esa huella y con el hash del ZIP auditado.
Los registros detallados son internos; no contienen respaldos del dispositivo.
Los casos de GPS aíslan la política de alimentación y el ciclo de adquisición;
no certifican el algoritmo de aceptación de posiciones de GPS_GUARD ni la
precisión/sincronización del RTC.

El flujo de GitHub quedó preparado para ejecutar las mismas suites con una
copia aislada del parser 2.0.6. No se ha enviado esta revisión ni se han ejecutado
sus comprobaciones remotas.

## Correcciones adicionales de esta revisión

Se corrigieron el tiempo de apagado configurado al arrancar, refrescos y
heartbeat al desbordarse el reloj, contador inicial de mensajes y coherencia
entre las cinco políticas de buzzer y el indicador de silencio. Las órdenes
`buzzer off/on` se corresponden con Off/All; la página conserva los cinco modos.
Seleccionar un modo en la página Buzzer actualiza la política y el estado de
silencio en el mismo manejador de entrada, antes de guardar preferencias:
**el cambio se aplica sin reiniciar**. Los RESET de la validación comprueban
por separado la persistencia y la melodía de arranque; no son pasos de uso.
Atrás corto apaga pantalla, centro la despierta y largo/triple mantienen sus
funciones. Doble Atrás no añade un bloqueo nuevo al SuperBase.

El GPS ahora impide el control por software en el proveedor, controlador y
preferencias. Reconcilia también una transición omitida por rebote, sin recursión,
y descarta el cursor de sentencias incompletas al cambiar de ciclo físico.
La protección DFU contempla cancelaciones y solicitudes durante el bucle de
mantenimiento. El guardado detecta escrituras parciales antes del renombrado.
La protección por batería baja corta buzzer, GPS y pantalla sin vaciar flash
cuando el sistema de archivos aún no está listo.

## Validación física de esta versión

| Comprobación | Estado |
| --- | --- |
| Instalación solo de aplicación por USB y retorno automático | PASS: programación y activación verificadas; USB normal regresó en 0,26 s en la instalación inicial y 0,27 s al restaurar la misma aplicación de producción, sin RESET manual ni reconectar. Cargador de arranque/SoftDevice intactos. El retorno USB no certifica por sí solo la pantalla. |
| Reinicio normal y contacto persistente | PASS con la imagen interna USB: reinicio por la orden normal de MeshCore, respuesta del protocolo tras arrancar, identidad comprobada sin exportarla, contacto del Heltec y parámetros de radio conservados. No certifica arranque a batería ni la persistencia de todos los ajustes. |
| Pantalla, seis controles, Atrás/centro e iconos | PASS por observación del usuario tras la OTA: cuatro direcciones, Atrás/centro, joystick del nombre e iconos LEDs/Buzzer correctos; sin aviso de cargador. No sustituye la comprobación exhaustiva de otros emojis. |
| LEDs y cinco políticas de buzzer | PASS: verde apagada con LEDs Off; DM/canal audibles en All y Messages, silenciosos en Off y System, solo DM audible en DMs Only. Todos se comprobaron también después de cambiar el modo sin RESET. Guardado/arranque de All, Off, Messages y System comprobados; All y LEDs Off se conservan al finalizar. |
| GPS: interruptor exclusivo y arranque | PASS: Mode 1 Off/no fix y Mode 2 On, centro no altera el estado y ambos modos arrancan correctamente a batería. El usuario confirmó expresamente que GPS es funcional y correcto y dio por cerrada su validación; la adquisición exterior no se repitió por su indicación. |
| Bluetooth Companion y vínculo existente | PASS: MeshCore Android conectó con el vínculo previo, leyó batería, versión `v1.19.0-sb1` y fabricante `Muzi Works SuperBase`, sin nuevo PIN. Su lista de chats mostró el marcador sintético recibido del Heltec. Reconectó también después de la OTA sin otro emparejamiento. |
| BAS estándar: lectura y suscripción tras la OTA | PASS acotado: tres contextos independientes desde páginas locales nuevas en Chrome. En cada uno: lectura de un byte válido, notificación inicial, diez segundos sin eventos tras desuscribirse y notificación al resuscribirse. La reconexión en la misma página falla en la prueba controlada; ver limitación más abajo. |
| DFU desde la aplicación Nordic existente, retorno y vínculo | PASS de una reinstalación de esta misma aplicación exacta: Nordic detectó el servicio con intercambio de vínculo, completó las cuatro etapas y el USB regresó solo. MeshCore reconectó sin nuevo PIN/emparejamiento y volvió a leer versión/fabricante. Sin RESET ni reconectar cable; sin sustituir cargador/SoftDevice. |
| Heltec V4 de referencia: arranque USB y protocolo | PASS: versión estable `v1.3.0-4dd9ea32`, fabricante, protocolo y parámetros de radio comprobados. Es un perfil Companion USB. |
| DM de aplicación bidireccionales con imagen interna USB | PASS acotado: cuatro mensajes consecutivos, dos por dirección, con ACK coincidente en 557–559 ms. También se confirmó un DM SuperBase→Heltec por flood en 602 ms. No aumentaron los contadores de errores durante los cuatro mensajes consecutivos. |
| DM bidireccionales en la aplicación exacta de producción | PASS: tras restaurarla, Heltec→SuperBase obtuvo ACK en 625 ms. Después, a batería, SuperBase→Heltec desde MeshCore quedó Delivered, con incremento RX/TX del Heltec; otro Heltec→SuperBase obtuvo ACK en 558 ms y apareció en MeshCore. |
| Avisos audibles y canal privado | PASS para los cinco modos: todos los marcadores DM/canal aparecieron en MeshCore y el usuario confirmó sonido/silencio esperado. Canal temporal retirado de ambos nodos; Heltec slot vacío, SuperBase volvió de ocho a sus siete canales originales y la sesión de clave terminó. |
| Funcionamiento a batería | PASS: 1.842 s de uptime continuo (30 min 42 s) desde el arranque a batería confirmado por el usuario. Dos consultas separadas por 552,031 s mostraron un incremento de 552 s y errores en cero. MeshCore permaneció como cliente habitual entre las consultas; no se afirma una conexión BLE sin ninguna interrupción durante todo el intervalo. |

El usuario conectó después ambos nodos y autorizó cambiar el firmware del
Heltec V4. Se instaló exclusivamente la aplicación Companion USB de su base
estable `4dd9ea32`, SHA-256
`60c44333fb25f7b6b8d670aae5856e2c7043bb43e8afa423ce8889fec003d94e`.
Se verificaron el ESP32-S3/16 MB, la compatibilidad de las particiones y la
selección de app0 por la secuencia OTA. El archivo se escribió solo en app0 y
su lectura de verificación coincidió. Tabla de particiones y metadatos OTA
permanecieron iguales; no se leyeron ni escribieron las áreas NVS/SPIFFS desde
la herramienta de instalación y no se hicieron respaldos. Después del RESET
manual se confirmó su arranque mediante respuestas del protocolo USB.

El usuario confirmó en la pantalla del SuperBase 910,525 MHz, SF7, BW 62,5 kHz
y CR5. Se ajustó el Heltec a esos valores; no se cambiaron los parámetros de
radio del SuperBase. También se sincronizaron hacia delante los relojes de los
dos nodos con UTC para preparar la prueba. No se cambiaron relojes ni ajustes
de la computadora o del teléfono.

Para emitir anuncios y mensajes sin requerir pulsaciones del usuario se usó
una variante interna del mismo código con el transporte Companion USB activado.
Se emitieron anuncios locales de ambos nodos y se localizaron sus contactos
existentes; no se añadieron contactos mediante la herramienta ni se leyeron
claves privadas, canales o la cola de mensajes. Los mensajes se limitaron a
marcadores sintéticos entre los dos nodos identificados.

El primer DM Heltec→SuperBase se confirmó en 631 ms. El primer intento inverso
no obtuvo ACK; se conserva como fallo de esa ejecución, con causa sin confirmar.
Después se confirmaron el intento inverso independiente y los cuatro mensajes
consecutivos descritos arriba, sin cambiar el código ni los parámetros de radio.
Esto no demuestra ausencia de pérdidas ni permite atribuir el timeout a un
defecto corregido. La prueba final de producción se hizo después de retirar la
variante interna y verificar la coincidencia exacta de la aplicación restaurada.

Los ACK se comprobaron por su identificador; no se leyó el texto recibido desde
la cola mediante la herramienta RF. Su presentación posterior en MeshCore se
comprobó como se describe abajo. Posteriormente se completó también un DM de
aplicación SuperBase→Heltec desde producción: MeshCore lo marcó Delivered y
los contadores RX/TX del receptor aumentaron. Otro DM Heltec→SuperBase se
confirmó con el SuperBase a batería, ACK de 558 ms y mensaje visible en la app.
Estos ensayos no certifican alcance máximo ni continuidad prolongada.

Después se sustituyó la conexión USB del Heltec por el teléfono, manteniendo el
SuperBase conectado. La app MeshCore existente mostró el marcador sintético de
la prueba final en su lista de chats. La herramienta RF no había consumido la
cola; la sincronización posterior fue la habitual de la app.

Nordic existente, versión 2.12.1, recibió el ZIP de restauración con hash
verificado en el teléfono. No se abrió su pantalla de ajustes. El monitor
registró la detección de «Buttonless service with bond sharing» y la secuencia
USB normal → ausente → normal. Los cuatro estados completados se observaron
en la interfaz de Nordic; no proceden de un evento textual de finalización del
monitor. El intervalo observado sin USB fue de unos 63 segundos e incluye
transferencia y activación; no representa solo el reinicio después de
«Completed». No hubo intervención manual para arrancar. Se confirmó luego
versión y fabricante por consultas de lectura en MeshCore. Este ensayo no
certifica actualizaciones futuras con otras tablas GATT o cargadores.

La prueba BAS usa únicamente Chrome existente y una página local de lectura y
suscripción, mediante una conexión USB temporal. Los intentos de lectura
inmediatamente después de conectar fallaron con GATT 133; en el registro
Android coincidieron con Service Changed. Al esperar tres segundos antes de
descubrir el servicio, pasó el primer ciclo de lectura, notificación,
desuscripción y resuscripción. La segunda lectura al reutilizar la conexión en
esa misma página quedó pendiente; se conserva ese resultado incompleto. La
relación con cifrado/redescubrimiento es una hipótesis, no una corrección
demostrada del firmware. El código BLE/BAS y su framework no difieren de la
base estable en esta integración. No se borró caché ni vínculo para el ensayo.

Después de la OTA pasaron tres contextos independientes desde páginas
recién abiertas: lecturas/notificaciones iniciales de 81, 79 y 86 %, seguidas
de notificaciones al resuscribirse de 80, 80 y 84 %. Cada conexión incluyó diez
segundos sin eventos tras desuscribirse, después de dos segundos de margen.
No hubo un PIN nuevo. Los niveles cambiaron entre fases: esta prueba física no
acredita específicamente reenvío con porcentaje idéntico ni silencio durante
una variación controlada de voltaje. No se reutilizó la conexión de una misma
página para esos tres resultados y no se declara resuelta esa limitación.
Los fallos al capturar la interfaz durante el selector se recuperaron mediante
observación visual; no se contaron como fallos de BAS ni como ciclos aprobados.
Se cerraron las siete páginas temporales de esta prueba y se retiraron sus
conexiones USB locales; las demás pestañas permanecieron intactas.

Se aisló además un ensayo de dos ciclos solo de lectura, sin suscripciones.
Al reconectar inmediatamente después del evento lógico de desconexión, el
segundo ciclo perdió la conexión durante la espera inicial. Al añadir 1,5 s
después de ese evento, la segunda lectura agotó su plazo de 8 s. El ensayo se
detuvo y cerró correctamente; no llegó a ejecutar la fase de notificaciones.
El control posterior desde otra página pasó lectura/notificación/desuscripción/
resuscripción sin RESET, reinstalación ni cambios de ajustes.

La reconexión BAS en Chrome también figuraba incompleta en la
[matriz de la versión estable anterior](https://github.com/Amoulier/MeshCore/blob/59b6896a07a571ef6ce445290417ac5945d9fbf3/docs/superbase-rc1-validation.md#L58).
Ese antecedente no certifica esta compilación con otros clientes ni establece
la causa del fallo actual. Las páginas nuevas no demuestran por sí solas que
se haya cerrado el enlace físico compartido por Android.

La observación a batería quedó cerrada: 3.741 → 3.731 mV, uptime 1.290 →
1.842 s y errores en cero. El tiempo previo al primer muestreo procede del
arranque a batería confirmado por el usuario: no hubo treinta minutos entre
ambas muestras. Después, otro DM obtuvo ACK en 710 ms y apareció en MeshCore.
La app quedó conectada, Buzzer All y LEDs Off, sin canal temporal ni conexiones
locales de prueba; el firmware de producción exacto sigue instalado.

La publicación sigue detenida por la limitación de reconexión BAS/Chrome. La
aprobación funcional del GPS indicada por el usuario está registrada y no deja
pruebas GPS pendientes. No se instalarán
aplicaciones ni se cambiarán ajustes del teléfono o de la computadora sin
autorización. No se respaldan ni exportan identidad, claves, configuración o
coordenadas.

No se promete autonomía total, alcance máximo, calibración de batería ni
resistencia a cortes de alimentación durante la escritura a partir de estas
pruebas. `File::flush()` y `close()` del framework no comunican el fallo de
sincronización subyacente; estas pruebas verifican los errores de escritura
comunicados y el orden de operaciones, no fallos silenciosos del medio. Los
errores de contactos conservan las limitaciones heredadas de sus interfaces de
guardado.
