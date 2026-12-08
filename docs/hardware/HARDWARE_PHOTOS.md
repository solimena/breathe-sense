# Actual hardware: Seeed Studio MR60BHA2 kit

**Exact target: SKU 114993387**, not a generic radar board, not a custom white enclosure.

![Official photograph of the black MR60BHA2 enclosure](https://files.seeedstudio.com/wiki/mmwave-for-xiao/mr60/mr60bha2.jpg)

*Source: Seeed Studio, [MR60BHA2 getting started](https://wiki.seeedstudio.com/getting_started_with_mr60bha2_mmwave_kit/). Original vendor photograph, linked unchanged; [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) per [Seeed Wiki image license](https://wiki.seeedstudio.com/License/).*

![Official labeled front and back PCB hardware overview](https://files.seeedstudio.com/wiki/mmwave-for-xiao/mr60/hardware-overview.jpg)

*Source: Seeed Studio, same documentation and license; linked unchanged. Actual board revision must be confirmed at H0.*

| Part | Purpose |
|---|---|
| MR60BHA2 60 GHz radar | Contactless motion-derived breathing and heart-rate data |
| XIAO ESP32-C6 | Single controller, Wi-Fi and BLE |
| WS2812 RGB | Visible guidance, subject to visibility test |
| BH1750 | Ambient lux |
| Power input | USB 5 V / 1 A rated |
| Upload port | Identify correct programming connection from vendor diagram |

The manufacturer quotes up to 1.5 m for vital sensing and up to 6 m for static presence. Its current guide recommends sleep use and warns of substantial errors while seated at a desk or exercising. Our seated geometry (~0.8–1 m) is a **test hypothesis**, not manufacturer approval. No adaptive human use before validation.

## Official references
- [Product page / SKU 114993387](https://www.seeedstudio.com/MR60BHA2-60GHz-mmWave-Sensor-Breathing-and-Heartbeat-Module-p-5945.html)
- [Hardware, pin labels, installation, examples, manuals and resources](https://wiki.seeedstudio.com/getting_started_with_mr60bha2_mmwave_kit/)
- [Factory ESPHome setup](https://wiki.seeedstudio.com/ha_with_mr60bha2/)
- [XIAO ESP32-C6](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/)
- [Seeed mmWave library](https://github.com/Seeed-Projects/Seeed-mmWave-library)

The manufacturer images are referenced directly to preserve attribution and avoid storing misleading substitute renders. External image availability depends on the publisher. Replace or supplement with owner-supplied photographs of the purchased revision after H0.

## Placement evidence
[Placement guide](PLACEMENT_GUIDE.md) compares the beta datasheet's chest-height seated diagram with the current Wiki's sleep-only recommendation and explains the proposed tabletop experiment.
