# BreatheSense — User manual

[English](USER_GUIDE.en.md) · [Italiano](USER_GUIDE.it.md) · [Deutsch](USER_GUIDE.de.md) · [Français](USER_GUIDE.fr.md) · [Español](USER_GUIDE.es.md)

**Current status: C1 research prototype, not yet released for sale or clinical use.** The product goal is simple, voluntary breathing guidance for adults at rest, with a small light and no required wearable. Use the [Virtual Lab](https://solimena.github.io/breathe-sense/) or bench tests until the physical stop checks are complete. Physical adaptive guidance is disabled. Do not use during acute panic, exercise, or for children or vulnerable/clinical populations without professional review.

## 1. Get to know the device

![Original Seeed MR60BHA2 kit](https://files.seeedstudio.com/wiki/mmwave-for-xiao/mr60/mr60bha2.jpg)

Seeed Studio MR60BHA2 kit (SKU 114993387). The radar estimates chest motion; the RGB light suggests a rhythm; the ambient light sensor adjusts output. A phone or computer opens the local controls. A compatible heart-rate strap or wearable is optional. [Photo attribution and hardware details](../../hardware/HARDWARE_PHOTOS.md). [M1, P1]

## 2. Choose a comfortable position

![Three placement options: sitting, lying and standing; measurement validation pending](../../assets/placement-positions.svg)

| Position | How to place the device | Measurement status |
|---|---|---|
| Sitting | On a stable table facing your chest, initially 0.8–1 m away. | Intended everyday use; beta datasheet illustrates sitting, but current kit Wiki warns against desk measurements. Pending validation. |
| Lying down | On a secure support pointing at your chest; keep the light visible naturally. | Manufacturer's sleep geometry is the reference; other angles and awake use require validation. |
| Standing still | Stable support at chest height, facing you. Do not hold the device. | Experimental only, no posture-specific validation. Prefer sitting if unsteady. |
| Walking, exercise, several people in the sensing area | Do not use radar readings to guide or assess yourself. | Outside intended measurement conditions. |

For every position, keep one person in the sensing area, the device steady and the chest in view of the radar. The recent firmware documentation describes a 0.5–1.5 m core zone; start around 0.8–1 m for experiments. Give readings time to settle (about a minute is typical in the beta datasheet). Avoid reflective barriers, fans, moving objects and vibration. If readings are missing, frozen or unstable, do not chase them. Never strain your neck, change posture forcibly or stand if dizzy. Lying down does not mean the device must be above your bed; the manufacturer's inclined mount is one specific sleep reference, not a requirement for everyday light guidance. Fixed guidance and valid radar measurements are separate. [M1–M3, S1–S2, P2]

## 3. Getting started

**Already configured BreatheSense (planned retail option).** Once a released, tested device is available, no software installation or technician should be needed. Follow the included connection instructions, plug it into USB power, choose a comfortable position and start the session explicitly. The final onboarding method is not yet implemented or specified for a retail release. Do not assume C1 is a retail-ready device.

**Bought the Seeed kit yourself?** You can build BreatheSense independently using the public project. Check the exact kit (114993387), use a data-capable USB cable and computer, download the matching firmware bundle, back up the original software, install the four verified images and complete the bench STOP checks before a participant session. Follow the [step-by-step DIY setup](../../hardware/DIY_SETUP.md); the full commands and recovery procedure are in the [hardware runbook](../../C1_HARDWARE.md). No professional installer is mandatory, but if you cannot complete the checks safely, use the simulator instead.

**Using C1 today:** plug the kit into a suitable 5 V/1 A USB supply. The light stays dark for a moment, then starts breathing on its own: it brightens as you breathe in, fades completely to dark as you breathe out, and begins again at once. You do not need a computer, Wi-Fi, a password or a button. The light is white while the sensor is still finding your breathing and turns green when the signal is steady. The session lasts five minutes and then the light switches off. Unplug the cable and plug it in again to start another one. After installing new software, unplug and replug once. Recording, the dashboard and heart-rate devices are optional extras that need separate consent. For the dashboard, type `enable` in the USB console at 115200 baud, join the displayed Wi-Fi and enter the separate access code. [P1, P3, S2–S3]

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

Use the dashboard Stop, USB console `stop` or disconnect USB power. After a stop, a time-out or a lost signal the light stays off until you reconnect power; a reset or power glitch never starts a session by itself. New severe breathlessness, chest pain or fainting requires urgent medical assessment; do not rely on the device. [M1–M3, S1–S3, P1–P4]

## 7. Review or try without hardware

If recording was authorized, review the report after the session, keeping sensor sources separate. Export/delete local recordings if desired; exported files need separate deletion. No real physiological records should be uploaded to GitHub or the public simulator.

[Open the Virtual Lab](https://solimena.github.io/breathe-sense/) in a browser: choose Baseline to recovery and Run example. It uses synthetic data and does not connect to your body. [Simulator guide](../../simulation/VIRTUAL_LAB_GUIDE.md). [P1, P4]

## Limitations of this prototype

- Only an owner-operated bench profile starts by itself: 12 breaths per minute, five minutes. It is not for unattended use. A power interruption looks the same to the device as you plugging it in, so do not leave it on a switched or unattended supply. Unplugging is always the safe way to stop.
- If the radar reports that nobody is there for about two seconds, the session ends. If that happens when you sit down after plugging in, unplug and plug in again once you are seated in view of the sensor.
- With low room light the light is limited to a few brightness steps and can stay dark for about a fifth of each breath. This is a known limit of the LED, not a fault.
- Green means the signal is steady. It does not mean you are calm or safe, and the pace is not adapted to you.
- Heat, power use and the light's comfort have not been measured on real hardware yet. Nothing here is a medical device or a diagnosis.

## Why these instructions?

[M1–M3, S1–S3, P1–P4: evidence and rationale](../USAGE_RATIONALE.md). [Placement guide and conflicting manufacturer guidance](../../hardware/PLACEMENT_GUIDE.md).
