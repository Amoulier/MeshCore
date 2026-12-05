Release estable **v1.3.0 de nuestro fork independiente para Heltec WiFi LoRa 32 V4 OLED**, basada en [MeshCore oficial 1.19.0](https://github.com/meshcore-dev/MeshCore/releases/tag/companion-v1.19.0), commit `a2921870ce519bc05db29e1a8aa6d717ba19624c`.

## Cambios

- **Actualización de la base MeshCore y RadioLib 7.8.1.** Incorpora las correcciones oficiales de validación de paquetes, CRC, contactos, permisos y mensajes cortos, conservando las validaciones y protecciones locales.
- **GPS y preferencias.** Integra el modo periódico y la adquisición puntual oficiales, con validación NMEA y de tiempo. El ciclo GPS local opcional conserva sus ajustes y prioridad; sigue desactivado por defecto. Las consultas durante el descanso conservan la posición cacheada sin despertar el receptor ni sustituir las coordenadas estáticas guardadas.
- **Energía, radio y conectividad.** Mantiene el receptor LoRa activo durante el sueño MCU, las condiciones que impiden dormir con trabajo pendiente y la política de potencia máxima del fork. Conserva el apagado BLE tras cinco minutos sin conexión y la reconexión con el vínculo existente. Wi-Fi permanece apagado sin configuración; admite nombre BLE personalizado y mDNS cuando Wi-Fi está activo.
- **Pantalla e integración de servidores.** Conserva PRG, el PIN grande, uptime y apagado de pantalla del Heltec. Repeater, Room y Sensor mantienen sus interfaces locales; se eliminan llamadas duplicadas al mantenimiento de placa en Repeater, Room, Sensor y KISS.
- **Almacenamiento y sensores.** Conserva el montaje seguro, la recuperación transaccional y la validación de identidad. Añade el sondeo INA219 en `0x40` y `0x41`, manteniendo independientes las instancias de sensores.

## Firmware e instalación

Se mantienen diez variantes OLED: Solar Repeater, Expansion Kit Repeater, Bridge ESP-NOW, Room Server, Terminal Chat, Companion USB, Companion BLE, Companion Wi-Fi, Sensor y KISS Modem. El ahorro de energía forma parte de Companion BLE; no hay una imagen BLE low-power separada. No se incluyen TFT, R8 ni otras placas.

Cada variante dispone de un `-ota.bin` para actualizar una instalación compatible y un `-merged.bin` para instalación completa o recuperación. El ZIP agrupa las veinte imágenes y `INSTALLATION.txt`. Consulta esa guía y verifica los archivos con `SHA256SUMS.txt`: la imagen completa corresponde a `0x0`; la aplicación serie al `app0` compatible en `0x10000`. Un actualizador OTA compatible gestiona su propio destino.

## Validación y observaciones

La base pasó **262 pruebas de software** y compiló los diez entornos. Después de la auditoría final se recompilaron las seis variantes afectadas por el ajuste del mantenimiento de placa. El código funcional de Companion BLE conserva las fuentes de la imagen normal ensayada. Las imágenes de publicación se generan desde la fuente de esta etiqueta; los ensayos físicos corresponden a los builds de validación documentados, no a un nuevo flasheo de cada binario v1.3.0.

En Companion BLE sobre el Heltec V4 OLED de pruebas:

- **32/32 paquetes conocidos sin duplicados** durante la ventana diagnóstica de sueño MCU; 5.283 entradas en sueño y recuperación automática del enlace USB.
- **16/16 paquetes conocidos sin duplicados** con la imagen BLE normal, más reconexión sin volver a emparejar.
- Tras cortar por completo la alimentación, se conservaron identidad, radio, canales y vínculo BLE. El usuario confirmó la conexión desde el teléfono y la pantalla.

Los registros globales estrictos de las rondas RF mantienen **FAIL**: hubo incrementos RX de una unidad en ambos nodos durante la ronda de sueño y en el Heltec durante la ronda normal. No se identificó la trama responsable ni una causa; todos los paquetes de prueba conocidos llegaron. El [informe de la integración previa](https://github.com/Amoulier/MeshCore/blob/heltec-v4-energy-v1.3.0/docs/HELTEC_V4_UPSTREAM_1_19_VALIDATION_2026_12_04.md) conserva esos resultados y sus límites.

El Heltec de esta etapa no tenía batería ni GPS, y no había medidor de corriente. No se calificaron consumo, autonomía, fix GPS, potencia RF medida, sensibilidad/alcance, mensajes LoRa cifrados, enrutamiento con tres nodos ni uso prolongado. Las pruebas RAW recibidas durante el diagnóstico USB no sustituyen una prueba del firmware normal con batería. Los roles de servidor, Wi-Fi y ESP-NOW se compilaron; no se ensayó físicamente cada función en esta etapa.
