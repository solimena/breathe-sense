# BreatheSense — Manual de usuario

[English](USER_GUIDE.en.md) · [Italiano](USER_GUIDE.it.md) · [Deutsch](USER_GUIDE.de.md) · [Français](USER_GUIDE.fr.md) · [Español](USER_GUIDE.es.md)

**Prototipo de investigación C1, no es un dispositivo médico ni un monitor de emergencias.** Se pretende utilizar sentado, con un pequeño dispositivo sobre una mesa y una luz suave. No se requiere una instalación sobre la cama para ese uso previsto. Las mediciones sentado aún no están validadas y el fabricante advierte de posibles errores en el escritorio. Hasta verificar técnicamente la parada, usar solo el [simulador](https://solimena.github.io/breathe-sense/) o pruebas de banco. El modo adaptativo físico está desactivado. Primera fase: adultos que consientan, en reposo; no durante pánico agudo, ejercicio, ni menores o poblaciones vulnerables/clínicas sin revisión profesional.

## 1. Conocer el dispositivo

![Kit Seeed MR60BHA2 original](https://files.seeedstudio.com/wiki/mmwave-for-xiao/mr60/mr60bha2.jpg)

Kit Seeed Studio MR60BHA2 (SKU 114993387). El radar estima movimientos torácicos, el LED sugiere un ritmo y el sensor ambiental regula la luminosidad. Teléfono u ordenador para los controles locales. Banda cardíaca o reloj compatible opcionales. [Fotos, atribución y componentes](../../hardware/HARDWARE_PHOTOS.md). [M1, P1]

## 2. Colocarlo delante

![Una persona sentada frente al radar estable, a la altura del pecho, ejemplo 0,8–1 m](../../assets/placement-seated.svg)

Para **la prueba experimental sentado**, sentarse cómodamente con la espalda apoyada y los pies en el suelo. Orientar el radar hacia el tórax, aproximadamente a su altura, a una distancia inicial de 0,8–1 m. Dejar libre la parte frontal y visible la luz sin estirar el cuello. Una sola persona en la zona; evitar objetos móviles, obstáculos reflectantes y vibraciones. Respirar normalmente durante la adquisición: la ficha técnica indica aproximadamente un minuto típico, sin garantía. Si faltan datos, no forzar postura ni respiración. [M1–M2, S1, P2]

## 3. Conectar e iniciar (prototipo actual)

Un técnico debe instalar C1, guardar el firmware original y verificar la parada segura. Usar la entrada USB de 5 V prevista y una fuente adecuada de 5 V/1 A. El LED debe permanecer apagado al encender. En C1 el técnico activa la red Wi-Fi aislada mediante la consola USB (`enable`); conectar el teléfono a la red indicada, mantener la conexión aunque no haya Internet, abrir [http://192.168.4.1](http://192.168.4.1) e introducir el código de acceso separado de la consola. No compartirlo. Es una configuración de prototipo, no la experiencia cotidiana prevista. [Instalación y pruebas](../../C1_HARDWARE.md).

Tras verificar la parada, elegir un ritmo ya cómodo en la interfaz local, autorizar la sesión y pulsar Start. La grabación es opcional y requiere consentimiento separado. No reducir el ritmo solo para alcanzar una cifra. [P1, P3, S2–S3]

## 4. Seguir la luz solo si resulta cómodo

![La luz aumenta y disminuye; verde adaptativo, azul fijo, apagado al parar](../../assets/light-guide.svg)

Inspirar suavemente al aumentar la luz y espirar al disminuir. No hace falta mirarla continuamente, respirar más profundamente, retener el aire ni sincronizarse a la perfección. No hay un ritmo óptimo para todos. Azul: ritmo fijo (manual, respaldo o recuperación). Verde: guía adaptativa validada, no indica calma; no disponible en el C1 físico. Apagado al parar/en espera: sin guía (también baja la luz entre ciclos). La luz ambiental influye en la luminosidad. Si hay malestar, ignorar la luz, detener y volver a respirar naturalmente. [S2–S3, P1, P3]

## 5. Mediciones y sensores opcionales

Respiraciones/min: ciclos completos; frecuencia cardíaca (bpm): latidos/min. Radar y wearable son estimaciones separadas. Un valor ausente o no fiable no es cero. Ningún parámetro diagnostica ansiedad. C1 permite una fuente Bluetooth Heart Rate Service compatible: iniciar búsqueda, seleccionar el propio dispositivo, autorizar la asociación con el participante y conectar. HRS puede proporcionar intervalos entre latidos, no un trazado ECG. FC/VFC no controlan el ritmo en C1; VFC no disponible en el informe C1. Los adaptadores ECG futuros no están implementados. [Evidencias cardíacas](../../science/CARDIAC_EVIDENCE.md), [arquitectura](../../architecture/PHYSIOLOGICAL_INTEGRATION.md). [P1, P4]

## 6. Si algo no funciona

![Evitar otras personas, objetos móviles, obstáculos reflectantes y vibraciones](../../assets/placement-interference.svg)

| Situación | Qué hacer |
|---|---|
| Sin datos | Esperar adquisición, revisar dirección/distancia, una persona quieta. Los datos pueden seguir ausentes sentado. |
| Datos inestables | Retirar objetos móviles/obstáculos, estabilizar el kit; no perseguir cifras. |
| Luz azul | Ritmo fijo, no alarma. C1 físico es deliberadamente no adaptativo. |
| Luz apagada | Comprobar parada/espera o fase tenue y alimentación si procede. No es una evaluación de seguridad. |
| Wearable ausente | Comprobar HRS y conexión autorizada; continuar sin él si se desea. |
| Malestar o mareo | Detener, respirar normalmente; buscar atención médica ante síntomas nuevos o graves. |

Usar Stop en la interfaz, `stop` en la consola USB o desconectar la alimentación. No reanudar automáticamente después de un reinicio. Falta de aire intensa de nueva aparición, dolor torácico o desmayo requieren valoración médica urgente; no confiar en el dispositivo. [M1–M2, S1–S3, P1–P4]

## 7. Informe y simulación sin hardware

Si se autorizó la grabación, revisar el informe tras la sesión distinguiendo las fuentes. Exportar o eliminar datos locales; eliminar por separado los archivos exportados. No subir datos fisiológicos reales a GitHub ni al simulador público.

[Abrir Virtual Lab](https://solimena.github.io/breathe-sense/): elegir un escenario en Replay y pulsar Run scenario. Solo datos sintéticos, no mide el cuerpo. [Guía del simulador](../../simulation/VIRTUAL_LAB_GUIDE.md). [P1, P4]

## ¿Por qué estas instrucciones?

[Fuentes y motivos M1–M2, S1–S3, P1–P4](../USAGE_RATIONALE.md). [Colocación e indicaciones contradictorias del fabricante](../../hardware/PLACEMENT_GUIDE.md).
