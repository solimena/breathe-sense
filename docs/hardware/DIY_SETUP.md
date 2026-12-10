# Build BreatheSense yourself — C1

[Back to user manuals (five languages)](../product/manual/README.md)

This guide is only for a separately purchased Seeed kit or an intentional repair/update. A future preconfigured retail device should not require these steps. C1 is a research prototype; a graphical installer and consumer onboarding are not yet available. No soldering or compiler is needed when using the correct prebuilt bundle. An experienced helper is optional, not mandatory.

## 1. Gather what you need

![Original kit](https://files.seeedstudio.com/wiki/mmwave-for-xiao/mr60/mr60bha2.jpg)

- Exact Seeed MR60BHA2 kit with XIAO ESP32-C6, SKU 114993387; check the label and 4 MiB flash against the [hardware runbook](../C1_HARDWARE.md).
- A computer, data-capable USB cable, stable 5 V/1 A supply. Use the programming USB port identified in the [manufacturer hardware diagram](HARDWARE_PHOTOS.md).
- Python and a serial terminal capable of 115200 baud and sending newlines. Install the pinned flashing tool: `python -m pip install esptool==5.3.0` (use `python3` instead of `python` if required).

## 2. Obtain the matching firmware

Open [C1 verification runs](https://github.com/solimena/breathe-sense/actions/workflows/c1.yml), select a successful main-branch run for the desired version, download and unzip the artifact named **breathesense-xiao-esp32c6** (GitHub sign-in may be required). All four images must come from the same bundle. Keep the supplied commit and SHA-256 manifest. Do not mix versions or substitute the virtual-lab ZIP. If no matching successful artifact exists, stop. There is not yet a tagged consumer release.

## 3. Save the original device software first

Follow [Back up the original flash](../C1_HARDWARE.md#back-up-the-original-flash) exactly. Identify your own USB serial port; the Linux example is not a universal port. On macOS check the new /dev/cu.* device after connecting; on Windows use the COM port shown in Device Manager and adapt shell commands. Use the correct chip and 4 MiB flash size. Make two backups and compare them before proceeding. Keep these files private: they may contain credentials. Do not flash if the kit revision, connection or backup cannot be verified.

## 4. Install BreatheSense

Verify SHA-256 checksums, then use the four offsets and commands in [Install C1](../C1_HARDWARE.md#install-c1). Flashing replaces the original software and can erase session history. Never change the radar module firmware as part of this operation. If installation fails, stop and follow [Restore Seeed](../C1_HARDWARE.md#restore-seeed) with your own verified backup. Do not erase or flash an unidentified device.

## 5. Connect the local page

After flashing, unplug and reconnect the kit once for eligible cold standalone startup; a software reset is not an eligible auto-start. Open a 115200-baud USB serial terminal with newline sending, type `enable` and note the displayed network/password and separate access code privately. Join that isolated Wi-Fi on the phone or computer, even if it says no internet, open [http://192.168.4.1](http://192.168.4.1), enter the access code. Credentials are renewed on activation after reset. Only one client is supported. This USB activation is a current C1 limitation.

## 6. Check before using with a person

Complete [Boot and STOP check](../C1_HARDWARE.md#boot-and-stop-check) and relevant hardware gates. On an empty bench confirm eligible cold USB startup begins continuous white fixed guidance even without presence, STOP in dashboard and USB console stop the light, disconnecting power stops it, and ineligible resets never restart a session. Confirm green only when acquisition criteria hold. The formal stop latency and concurrent-load checks remain mandatory; this summary is not a replacement. No participant session until stop is verified. Do not unlock physical adaptive mode. If any check fails, return to the simulator.

Now read the [user manual](../product/manual/README.md) for posture, sensor limits, light and optional recording. You can always use the [Virtual Lab](https://solimena.github.io/breathe-sense/) without hardware.

## Before a consumer release

Publish a versioned, checksummed firmware bundle and tested guided installer (including backup/recovery); remove the need for a USB console in ordinary use while preserving explicit authorization, local security and stop; validate onboarding and reset on real phones. These are pending product requirements, not shipped features.
