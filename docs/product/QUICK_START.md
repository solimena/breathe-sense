# Illustrated quick start

**Planned workflow, not a validated release.** Initial scope: consenting adults at rest. See [hardware limitations](../hardware/HARDWARE_PHOTOS.md) and [safety](../safety/SAFETY_SPEC.md). Physical adaptive guidance stays disabled until the required technical gates and protocol approval.

![Six-panel illustrated quick start: position, power, authorize, gently follow, fallback, stop and review](../assets/quick-start-comic.svg)

1. Choose a comfortable resting position with the radar facing the chest. Sitting and awake lying are pending validation; stationary standing is exploratory. See [placement options](../hardware/PLACEMENT_GUIDE.md); the manufacturer recommends sleep measurements.
2. Connect the correct USB power input to a suitable 5 V supply. Startup remains idle.
3. Connect to the documented local network/page. Choose a comfortable pace, authorize the session and optionally authorize recording.
4. If comfortable, gently breathe in as light brightens and out as it dims. No forced depth or holding. You can ignore the guide.
5. Blue means fixed guidance, including manual mode, temporary signal loss or recovery. Green is validated adaptive guidance only, never a sign that you are calm or safe.
6. Stop anytime, including if uncomfortable. Use the authorized local stop or disconnect power. If recorded, view/export the report locally.

Do not use for emergencies, acute panic or exercise. New or severe symptoms require appropriate medical assessment. See the normative [user guide](USER_GUIDE.md). For current C1 setup, see the [hardware runbook](../C1_HARDWARE.md). The address is 192.168.4.1 after authorized AP activation; physical behavior remains to be verified.

## Full user manual
[Choose your language](manual/README.md). [Experimental tabletop placement](../hardware/PLACEMENT_GUIDE.md) and [source rationale](USAGE_RATIONALE.md). The older six-panel illustration is English and conceptual; use the new shared diagrams for placement.

## Try the synthetic example first

Open the [Virtual Lab](https://solimena.github.io/breathe-sense/) and press **Run example** next to **Signal loss**. The light and the two charts appear together. The breathing chart shows how closely the estimated breathing rate follows the guide. The heart chart shows the synthetic radar and wearable sources separately. **Stop** is at the top. Use **Save a report for this run** before starting to make results available for local export. The [Virtual Lab guide](../simulation/VIRTUAL_LAB_GUIDE.md) explains the test presets and research context.

[DIY setup for a separately purchased kit](../hardware/DIY_SETUP.md) · [Future preconfigured device](PRODUCT_RELEASE_PATH.md).
