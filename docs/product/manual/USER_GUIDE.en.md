# BreatheSense — User manual

[English](USER_GUIDE.en.md) · [Italiano](USER_GUIDE.it.md) · [Deutsch](USER_GUIDE.de.md) · [Français](USER_GUIDE.fr.md) · [Español](USER_GUIDE.es.md)

**Research prototype C1 · not a medical device or emergency monitor.** The intended experience is seated, with one small device on a table and a gentle light. No bed installation is required for the intended design. Seated radar measurement remains unvalidated and the manufacturer cautions against desk use. Until technical stop checks are complete, use the [Virtual Lab](https://solimena.github.io/breathe-sense/) or bench testing only. Physical adaptive mode is disabled. Initial participant scope is consenting adults at rest; not acute panic, exercise, children or vulnerable/clinical populations without professional review.

## 1. Get to know the device

![Original Seeed MR60BHA2 kit](https://files.seeedstudio.com/wiki/mmwave-for-xiao/mr60/mr60bha2.jpg)

Seeed Studio MR60BHA2 kit (SKU 114993387). The radar estimates chest motion; the RGB light suggests a rhythm; the ambient light sensor adjusts output. A phone or computer opens the local controls. A compatible heart-rate strap or wearable is optional. [Photo attribution and hardware details](../../hardware/HARDWARE_PHOTOS.md). [M1, P1]

## 2. Place it in front of you

![One seated person facing a stable tabletop radar, chest level, example 0.8–1 m](../../assets/placement-seated.svg)

For the **planned seated experiment**, sit comfortably with supported back and feet resting on the floor. Aim the sensor toward the chest, roughly at chest height, at an initial distance of 0.8–1 m. Keep the front unobstructed and the light visible without stretching your neck. One person in the sensing area; avoid moving objects, reflective barriers and vibration. Breathe normally while the device acquires readings; the module datasheet gives about one minute as a typical acquisition time, not a guarantee. If readings remain unavailable, do not force your posture or breathing. [M1–M2, S1, P2]

## 3. Connect and start (current prototype)

A technician must first install C1, preserve the original firmware, and verify safe STOP. Use the kit's designated 5 V USB input and a suitable 5 V/1 A supply. Power-on should leave the LED off. In C1 a technician activates the isolated Wi-Fi via USB console (`enable`); connect your phone to the displayed network, keep the connection even if there is no internet, open [http://192.168.4.1](http://192.168.4.1) and enter the separate access code from the console. Do not share the code. This is a prototype setup, not the target everyday experience. [Installation and bench checks](../../C1_HARDWARE.md).

After the stop gate is verified, choose an already comfortable pace in the local dashboard, authorize the session and select Start. Recording is optional and requires separate consent. Do not choose a slower pace simply to reach a number. [P1, P3, S2–S3]

## 4. Follow the light only if comfortable

![Light grows then fades; green adaptive, blue fixed, dark stopped](../../assets/light-guide.svg)

As the light grows, gently breathe in; as it fades, gently breathe out. No need to look continuously, take deeper breaths, hold your breath or match perfectly. No single rate is best for everyone. Blue means a fixed rhythm (manual, fallback or recovery). Green would mean validated adaptive guidance, not that you are calm; it is unavailable on the physical C1 device. Dark at stop/idle means no guidance (the light also dims between breaths). The room light affects brightness. If uncomfortable, ignore the light, stop and resume natural breathing. [S2–S3, P1, P3]

## 5. Understand measurements and optional sensors

Breaths/min counts complete breathing cycles. Heart rate (bpm) counts beats per minute; radar and wearable are separate estimates. A missing or unreliable value is not zero. Neither heart rate nor breathing rate diagnoses anxiety. C1 can optionally connect a compatible BLE Heart Rate Service source: request a scan, select your own device, authorize the participant association and connect. It may supply beat intervals, but not ECG waveforms through this service. HR/HRV do not control pacing in C1; HRV is not available in the C1 report. Future ECG adapters are not implemented. [Cardiac evidence](../../science/CARDIAC_EVIDENCE.md), [integration design](../../architecture/PHYSIOLOGICAL_INTEGRATION.md). [P1, P4]

## 6. If something does not work

![Keep the sensing area clear of a second person, moving objects, reflective barriers and vibration](../../assets/placement-interference.svg)

| What you see | What to do |
|---|---|
| No readings | Allow acquisition time, check direction/distance, keep one stationary subject. Missing readings can persist in seated use. |
| Unstable readings | Remove moving objects or barriers, stabilize the kit. Do not chase a displayed value. |
| Blue light | Fixed pacing; not an alarm. C1 physical mode is intentionally fixed. |
| No light | Check whether the session is stopped/idle or in a dim phase; check USB power if needed. Never assume darkness is a safety assessment. |
| Wearable missing | Confirm compatible HRS and authorized pairing; continue without it if desired. |
| Uncomfortable or dizzy | Stop, breathe normally; seek appropriate medical help for new or severe symptoms. |

Use the dashboard Stop, USB console `stop` or disconnect USB power. Do not resume automatically after a reset. New severe breathlessness, chest pain or fainting requires urgent medical assessment; do not rely on the device. [M1–M2, S1–S3, P1–P4]

## 7. Review or try without hardware

If recording was authorized, review the report after the session, keeping sensor sources separate. Export/delete local recordings if desired; exported files need separate deletion. No real physiological records should be uploaded to GitHub or the public simulator.

[Open the Virtual Lab](https://solimena.github.io/breathe-sense/) in a browser: choose a Replay scenario and Run scenario. It uses synthetic data and does not connect to your body. [Simulator guide](../../simulation/VIRTUAL_LAB_GUIDE.md). [P1, P4]

## Why these instructions?

[M1–M2, S1–S3, P1–P4: evidence and rationale](../USAGE_RATIONALE.md). [Placement guide and conflicting manufacturer guidance](../../hardware/PLACEMENT_GUIDE.md).
