# Muzi Works SuperBase: MeshCore Companion Bluetooth

## Release estable v1.19.0-sb1

Firmware para **Muzi Works SuperBase con Base Uno (nRF52840 + SX1262) y Super IO**,
conectado al móvil mediante MeshCore Bluetooth. Incorpora el main oficial hasta
`0ec908371c9e3e6c9244edff323990cfcf794a88` y conserva las mejoras del SuperBase.

[Release y archivos v1.19.0-sb1](https://github.com/Amoulier/MeshCore/releases/tag/superbase-v1.19.0-sb1)
· [Matriz de validación de esta versión](docs/superbase-v1.19-validation.md).

El perfil `muzi_base_uno_superIO_companion_radio_ble` es el nombre interno de
compilación; el producto es **Muzi Works SuperBase**. No usar perfiles
Base Duo/LR1121 para este modelo Base Uno/SX1262.

Esta actualización adapta nuestras funciones a la interfaz compartida y al
nuevo controlador GPS oficial. Corrige escrituras incompletas de preferencias,
la cancelación y coordinación de DFU, el tiempo de apagado configurado y los
refrescos y el heartbeat al desbordarse el reloj.

## Funciones y controles

- Bluetooth Companion y servicio estándar de batería BAS con reintentos.
- Corrección del aviso falso del cargador BQ25185.
- Bluetooth desde pantalla, con preferencia persistente.
- Buzzer con All, Off, Messages, System y DMs Only.
- Seis controles con captura de flancos, filtrado y sondeo alternativo.
- Atrás para apagar pantalla y centro para despertarla.
- LEDs On/Off persistentes e iconos de LEDs/Buzzer con el estilo de Bluetooth.
- GPS exclusivamente por interruptor: Mode 1 apagado y Mode 2 encendido.
- Reposo de sensores sin uso, apagado de periféricos y guardado comprobado.
- Recuperación de radio y actualización Bluetooth con vínculo conservado.
- Emojis monocromos: 3.953 secuencias OpenMoji.

Con la pantalla apagada, centro la despierta y consume esa pulsación. Con ella
encendida, las direcciones recorren las páginas y centro ejecuta su acción.
Una pulsación corta de **Atrás apaga la pantalla** y la deja apagada si ya lo
estaba. Espera aproximadamente 280 ms para reconocer múltiples clics. Triple
Atrás recorre los modos del buzzer; la pulsación larga conserva su función.
Doble Atrás no activa un bloqueo nuevo en este dispositivo.

En **LEDs**, centro alterna On/Off y guarda la preferencia. On permite el
parpadeo verde y Off lo suprime. En **Buzzer**, centro recorre los cinco modos:
**el cambio se aplica inmediatamente, sin RESET**. Los reinicios usados durante
las pruebas comprueban la persistencia y los avisos de arranque; no son pasos
necesarios para cambiar de modo.

| Modo de buzzer | Avisos que permite |
| --- | --- |
| All | Mensajes y sistema |
| Off | Ninguno |
| Messages | Mensajes directos y de canal |
| System | Sistema; no mensajes |
| DMs Only | Mensajes directos |

Los iconos LEDs/Buzzer son de 32 × 32, con variantes activadas/desactivadas y una
sola leyenda en la misma disposición que Bluetooth. El usuario confirmó su
aspecto y funcionamiento en la pantalla del SuperBase.

El **GPS obedece exclusivamente al interruptor físico**, también al arrancar.
Su página muestra estado y satélites; centro y las órdenes de software no
cambian la alimentación. Mode 1 queda Off/no fix y Mode 2 queda On. La
recepción dentro de edificios no está garantizada.

La opción LEDs controla las luces de estado durante MeshCore; el azul continúa
apagado conforme a la configuración del fork. La luz roja de carga pertenece
al BQ25185 y los destellos del cargador de arranque durante recuperación o
actualización quedan fuera de esa opción.

## Validación de esta versión

La aplicación de producción ocupa **494.392 bytes** y la RAM estática informada
es de **148.240 bytes**. Pasó la compilación ARM, la auditoría de coincidencia
UF2/DFU y límites flash/RAM, 95 pruebas nativas y las cuatro suites específicas
en Windows y Linux/WSL con ASan/UBSan. La suite de UI pasó 15/15 escenarios.
El instalable no incluye comandos de diagnóstico ni trazas internas.

En el SuperBase físico se comprobaron:

- Pantalla, seis controles, joystick del nombre, iconos y ausencia del falso
  aviso del cargador.
- Los cinco modos de sonido con mensajes directos y de canal, incluidos los
  cambios de modo sin reiniciar. Se verificó también guardado/arranque de All,
  Off, Messages y System.
- GPS por interruptor y arranque a batería en ambos modos. El usuario aceptó
  expresamente el GPS como funcional y correcto; no se repitió una adquisición
  exterior ni se atribuye a esta imagen una nueva medición de satélites.
- Mensajes directos en ambas direcciones con un Heltec V4 y avisos de canal.
- Reconexión MeshCore con el vínculo existente y una reinstalación OTA de esta
  misma aplicación mediante Nordic, con retorno automático y sin nuevo PIN,
  RESET manual ni cambios de ajustes. Se conservan cargador y SoftDevice.
- **30 min 42 s de uptime a batería** desde el arranque confirmado. Dos muestras
  separadas por 552,031 s registraron uptime 1.290 → 1.842 s y flags de error
  en cero. No hubo treinta minutos entre las muestras y no se certifica una
  conexión BLE sin interrupciones durante todo ese tiempo.

El canal temporal de pruebas se retiró de ambos nodos y su clave se descartó.
El estado final confirmado es Buzzer All y LEDs Off.

### Limitación de una prueba auxiliar BAS

En Chrome Android pasaron lectura, notificación y desuscripción/resuscripción
desde tres contextos de página nuevos. La segunda lectura al reconectar en una
misma página falló en el ensayo controlado. Una observación similar ya figuraba
en la entrega anterior. La causa sigue sin determinarse y no se atribuye a
Chrome, Android o al firmware; no se presenta como corregida. Las conexiones
habituales de MeshCore y la reconexión después de DFU sí pasaron.

Esta limitación corresponde al recorrido de prueba auxiliar, sin convertirlo
en un requisito para usar el Companion. El alcance y las comprobaciones están
en la [matriz de esta versión](docs/superbase-v1.19-validation.md).

## Archivos e instalación

Descarga de la [release v1.19.0-sb1](https://github.com/Amoulier/MeshCore/releases/tag/superbase-v1.19.0-sb1):

- `MeshCore-Muzi-Works-SuperBase-Companion-BLE-v1.19.0-sb1.uf2`: aplicación para instalar por USB.
- `MeshCore-Muzi-Works-SuperBase-Companion-BLE-v1.19.0-sb1-dfu.zip`: aplicación para Nordic DFU.
- Fuente del firmware correspondiente al commit final de la release,
  documentación, avisos/licencias y `SHA256SUMS.txt`.

Los instalables exactos seleccionados conservan las sumas ensayadas:

- ZIP DFU: `38a0e9094d30c22b6326086591f2c28411d460293f976aef715a6ba9aa1dd770`.
- UF2: `335351eb7a82962ca154139930544b85c48a23cb2cbba8a2d2c8af6eab9a29dd`.
- Aplicación binaria: `2eb351f256bf614d1def9afb4eeaf75c64592163412fc62ebd88ef8a2b2b2ed4`.

La actualización mantiene el cargador compatible **v2.3-muzi.2-rc1** y
SoftDevice S140 6.1.1. **Con ese cargador ya instalado, solo se actualiza la
aplicación; no hace falta volver a instalar el cargador.** Su
[UF2 existente](https://github.com/Amoulier/MeshCore/releases/download/superbase-v1.18-sb2-rc1/Muzi-Works-SuperBase-Bootloader-v2.3-muzi.2-rc1.uf2)
tiene SHA-256 `5d8163cc5a4f28bef2639388c83a95c1b846ab4b8a2222efe963d8d0eda35114`.
El cargador anterior v2.3-muzi.1 no tiene aprobado el flujo OTA con vínculo.

Para instalar por USB, conecta el nodo y entra al cargador con doble RESET.
Comprueba `Board-ID: muzi-Base-Board` en `INFO_UF2.TXT` y copia el UF2 de la
aplicación. El archivo contiene solo la aplicación, sin cargador ni SoftDevice.

Para OTA, selecciona directamente el ZIP de aplicación en Nordic DFU. El ciclo
validado usó los ajustes existentes. El emparejamiento inicial de MeshCore usa
el PIN de la pantalla; el alternativo de compilación `123456` puede diferir del
activo. Una nueva solicitud de emparejamiento después de OTA no forma parte
del comportamiento validado.

La radio conserva los parámetros guardados. El valor de compilación para
nodos sin configurar sigue siendo 869.618 MHz; este fork no selecciona una
región. No incorpora teclado autónomo, brújula, ACK por MQTT ni cambios de
seguridad específicos de Meshtastic.

## Compilar, fuentes y licencias

```text
pio run -e muzi_base_uno_superIO_companion_radio_ble -t buildprog -t create_uf2
python test/superbase/run.py
python test/superbase_ui/run.py
python test/superbase/persistence_loop.py
python test/superbase/early_shutdown.py
```

Las cuatro suites admiten `--sanitize` en Linux/WSL. El flujo **Build SuperBase
Companion BLE** compila, ejecuta regresiones y audita paquetes. Las pruebas
locales del instalable y los resultados de CI se identifican por separado en
los metadatos de la entrega. Publicar la release no recompila ni sustituye los
binarios ensayados.

Los iconos de LEDs/Buzzer derivan de Google Material Icons 3.0.1, Apache 2.0.
El [README del artwork](src/helpers/ui/companion-new/material/README.md) conserva
SVG, atribución y modificaciones. La [atribución OpenMoji](src/helpers/ui/emoji/README.md)
y su licencia CC BY-SA 4.0 acompañan los emojis. Los binarios internos de prueba,
trazas y datos del nodo quedan fuera de la distribución.

Los avisos de terceros identifican versiones, licencias y reconstrucción. La
fuente del framework conserva el core LGPL completo; una pieza no LGPL de
Nordic debe obtenerse de su origen exacto y conforme a sus condiciones para
completar la reconstrucción. Esa pieza no se redistribuye con un permiso
supuesto. Consulta `SOURCE-AND-REBUILD.md` en los avisos de la entrega.

La [release anterior v1.18-sb2-rc1](https://github.com/Amoulier/MeshCore/releases/tag/superbase-v1.18-sb2-rc1)
y su [matriz histórica](docs/superbase-rc1-validation.md) conservan sus propios
resultados. Sus medidas no se reutilizan para certificar v1.19.0-sb1.
