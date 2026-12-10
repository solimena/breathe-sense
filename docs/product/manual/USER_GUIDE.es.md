# BreatheSense — Manual de usuario

[English](USER_GUIDE.en.md) · [Italiano](USER_GUIDE.it.md) · [Deutsch](USER_GUIDE.de.md) · [Français](USER_GUIDE.fr.md) · [Español](USER_GUIDE.es.md)

**Estado actual: prototipo de investigación C1, aún no disponible para la venta ni validado para uso clínico.** El objetivo es una guía respiratoria sencilla y voluntaria para adultos en reposo, con luz suave y sin wearable obligatorio. Hasta verificar físicamente la parada, usar el [simulador](https://solimena.github.io/breathe-sense/) o pruebas de banco. El modo adaptativo físico está desactivado. No usar durante pánico agudo, ejercicio, ni en menores o poblaciones vulnerables/clínicas sin revisión profesional.

## 1. Conocer el dispositivo

![Kit Seeed MR60BHA2 original](https://files.seeedstudio.com/wiki/mmwave-for-xiao/mr60/mr60bha2.jpg)

Kit Seeed Studio MR60BHA2 (SKU 114993387). El radar estima movimientos torácicos, el LED sugiere un ritmo y el sensor ambiental solo sirve para diagnóstico. Teléfono u ordenador para los controles locales. Banda cardíaca o reloj compatible opcionales. [Fotos, atribución y componentes](../../hardware/HARDWARE_PHOTOS.md). [M1, P1]

## 2. Elegir una posición cómoda

![Tres posiciones: sentado, tumbado, de pie; mediciones pendientes de validar](../../assets/placement-positions.svg)

| Posición | Colocación | Estado de las mediciones |
|---|---|---|
| Sentado | Mesa estable, frente al pecho, inicialmente a 0,8–1 m. | Uso cotidiano previsto; ficha beta ilustra esta postura, Wiki actual advierte de errores en escritorio. Pendiente de validar. |
| Tumbado | Soporte seguro orientado al tórax, luz visible sin esfuerzo. | Geometría de sueño del fabricante como referencia; otros ángulos y uso despierto pendientes. |
| De pie, quieto | Soporte estable a altura del pecho, frente al cuerpo. No sostenerlo con la mano. | Experimental, sin validación específica. Sentarse si hay inestabilidad. |
| Caminando, deporte, varias personas en la zona | No usar las lecturas radar para guiarse o evaluarse. | Fuera de las condiciones previstas de medición. |

En todas las posiciones, una persona en la zona, aparato estable y pecho orientado al radar. La documentación reciente del firmware describe una zona central de 0,5–1,5 m; comenzar las pruebas a 0,8–1 m. Esperar estabilización (aproximadamente un minuto típico en la ficha beta). Evitar obstáculos reflectantes, ventiladores, objetos móviles y vibraciones. No perseguir valores ausentes, congelados o inestables. No forzar cuello ni postura; no permanecer de pie con mareo. El montaje inclinado sobre la cama es una referencia específica para el sueño, no un requisito de la guía luminosa cotidiana. Guía fija y mediciones válidas son aspectos separados. [M1–M3, S1–S2, P2]

## 3. Primera puesta en marcha

**BreatheSense ya configurado (opción comercial prevista).** Cuando esté disponible un dispositivo probado y autorizado para su comercialización, no debería ser necesario instalar software ni recurrir a un técnico. Seguir las instrucciones de conexión incluidas, conectar alimentación USB, elegir posición cómoda e iniciar voluntariamente. La puesta en marcha comercial aún no está definida ni implementada. C1 no está listo para la venta.

**¿Has comprado el kit Seeed por tu cuenta?** Puedes construir BreatheSense mediante el proyecto público. Comprobar el kit 114993387, preparar ordenador y cable USB de datos, descargar el paquete correspondiente, guardar el software original, instalar las cuatro imágenes verificadas y completar las pruebas de parada en banco. [Guía de configuración DIY](../../hardware/DIY_SETUP.md), comandos completos y restauración en el [manual técnico](../../C1_HARDWARE.md). No es obligatorio un técnico; si no puedes comprobarlo de forma segura, utiliza el simulador.

**C1 hoy:** conectar el kit a una fuente USB adecuada de 5 V/1 A. La luz permanece apagada un momento y empieza a respirar sola: se enciende al inspirar, se apaga por completo al espirar y vuelve a empezar de inmediato. No hacen falta ordenador, Wi-Fi, contraseña ni botón. La luz es blanca mientras el sensor aún busca tu respiración y pasa a verde cuando la señal es estable. La guía autónoma continúa mientras haya alimentación, incluso sin señal fiable. Detén o desconecta cuando quieras. Tras instalar un software nuevo, desconecta y conecta una vez. Grabación, panel y pulsómetros son extras opcionales con consentimiento separado. Para el panel, escribe `enable` en la consola USB a 115200 baudios, conecta al Wi-Fi indicado e introduce el código de acceso separado. [P1, P3, S2–S3]

## 4. Seguir la luz solo si resulta cómodo

![La luz aumenta y disminuye; blanco en adquisición, verde adquirido, apagado al parar](../../assets/light-guide.svg)

Inspirar suavemente al aumentar la luz y espirar al disminuir. No hace falta mirarla continuamente, respirar más profundamente, retener el aire ni sincronizarse a la perfección. No hay un ritmo óptimo para todos. Blanco: señal ausente, incierta o en adquisición. Verde: criterios de adquisición cumplidos. Ambos indican ritmo fijo; la adaptación física sigue desactivada. Apagado al parar/en espera: sin guía (también baja la luz entre ciclos). La luz ambiental no regula la luminosidad. Si hay malestar, ignorar la luz, detener y volver a respirar naturalmente. [S2–S3, P1, P3]

## 5. Mediciones y sensores opcionales

Respiraciones/min: ciclos completos; frecuencia cardíaca (bpm): latidos/min. Radar y wearable son estimaciones separadas. Un valor ausente o no fiable no es cero. Ningún parámetro diagnostica ansiedad. C1 permite una fuente Bluetooth Heart Rate Service compatible: iniciar búsqueda, seleccionar el propio dispositivo, autorizar la asociación con el participante y conectar. HRS puede proporcionar intervalos entre latidos, no un trazado ECG. FC/VFC no controlan el ritmo en C1; VFC no disponible en el informe C1. Los adaptadores ECG futuros no están implementados. [Evidencias cardíacas](../../science/CARDIAC_EVIDENCE.md), [arquitectura](../../architecture/PHYSIOLOGICAL_INTEGRATION.md). [P1, P4]

## 6. Si algo no funciona

![Evitar otras personas, objetos móviles, obstáculos reflectantes y vibraciones](../../assets/placement-interference.svg)

| Situación | Qué hacer |
|---|---|
| Sin datos | Esperar adquisición, revisar dirección/distancia, una persona quieta. Los datos pueden seguir ausentes sentado. |
| Datos inestables | Retirar objetos móviles/obstáculos, estabilizar el kit; no perseguir cifras. |
| Luz blanca | Adquisición o señal incierta; continúa el ritmo fijo. |
| Luz apagada | Comprobar parada/espera o fase tenue y alimentación si procede. No es una evaluación de seguridad. |
| Wearable ausente | Comprobar HRS y conexión autorizada; continuar sin él si se desea. |
| Malestar o mareo | Detener, respirar normalmente; buscar atención médica ante síntomas nuevos o graves. |

Usar Stop en el panel, `stop` en la consola USB o desconectar la alimentación. Tras una parada, el fin del tiempo o una pérdida de señal, la luz sigue apagada hasta volver a conectar la alimentación; un reinicio o un corte nunca inicia una sesión por sí solo. Falta de aire intensa de nueva aparición, dolor torácico o desmayo requieren valoración médica urgente; no confiar en el dispositivo. [M1–M3, S1–S3, P1–P4]

## 7. Informe y simulación sin hardware

Si se autorizó la grabación, revisar el informe tras la sesión distinguiendo las fuentes. Exportar o eliminar datos locales; eliminar por separado los archivos exportados. No subir datos fisiológicos reales a GitHub ni al simulador público.

[Abrir Virtual Lab](https://solimena.github.io/breathe-sense/): elegir Baseline to recovery y pulsar Run example. Solo datos sintéticos, no mide el cuerpo. [Guía del simulador](../../simulation/VIRTUAL_LAB_GUIDE.md). [P1, P4]

## Limitaciones de este prototipo

- Solo un perfil de banco de pruebas del propietario arranca solo: 6 respiraciones por minuto por defecto, configurables, de forma continua. No es para uso sin supervisión. Para el dispositivo, un corte de corriente es igual que conectarlo tú; no lo dejes en una fuente con interruptor o sin vigilancia. Desconectar es siempre la forma segura de parar.
- La ausencia o la pérdida de señal no detienen la guía autónoma. Las sesiones manuales y de investigación temporizadas mantienen sus límites.
- El límite de luminosidad es fijo y el LED se apaga al final del ciclo. La comodidad y la percepción del ritmo siguen en estudio.
- Verde significa señal estable, no calma ni seguridad; el ritmo no se adapta a ti.
- El calor, el consumo y la comodidad de la luz aún no se han medido en hardware real. No es un producto sanitario ni un diagnóstico.

## ¿Por qué estas instrucciones?

[Fuentes y motivos M1–M3, S1–S3, P1–P4](../USAGE_RATIONALE.md). [Colocación e indicaciones contradictorias del fabricante](../../hardware/PLACEMENT_GUIDE.md).
