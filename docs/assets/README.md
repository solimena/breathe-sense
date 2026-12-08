# Visual assets and provenance

The SVG diagrams are editable text source, created for BreatheSense documentation. The black enclosure icon is schematic, not a photograph or measured mechanical model; reference: [Seeed official hardware photographs](../hardware/HARDWARE_PHOTOS.md). Original manufacturer images are externally embedded in that document with CC BY-SA 4.0 attribution, not bundled or relicensed. The effect-size chart is a credited redraw of Fincham et al. (2023), Fig. 3, based on published summary numbers, CC BY 4.0. The report example is explicitly synthetic. No real personal data, fabricated hardware photo or copied third-party scientific figure is stored here.

Keep labels in English, include text alternatives in Markdown, preserve evidence versus illustration distinctions, and update visual assets when relevant normative specifications change. Original project assets are covered according to the adopted [licensing policy](../../LICENSING.md); third-party licenses and credited adaptations remain independent. No original publication figures or vendor imagery are relicensed.

## Cardiac extension figures
- physiological-integration.svg: original architecture diagram, dashed lines indicate proposed future integration.
- radar-evidence.svg: original redraw from Liebetruth et al., Sensors 2024, 24(3), 1003, Figure 3 / §3, [article](https://doi.org/10.3390/s24031003), CC BY 4.0. Rounded percentages from published data, not new measurements. See [cardiac evidence](../science/CARDIAC_EVIDENCE.md).

## Multilingual manual illustrations
placement-seated.svg, placement-interference.svg and light-guide.svg are original schematic diagrams with numeric/symbolic labels only, shared by all five translations. The black enclosure symbol is not a product photograph or exact mechanical/RF drawing. The genuine manufacturer photograph is embedded from the original source in the manuals, attributed through HARDWARE_PHOTOS.md. The all-rights-reserved beta datasheet drawing is linked, not reproduced. See the placement guide and evidence IDs.

## Virtual Lab browser captures

`virtual-lab/` contains Chromium captures from the baseline and revised synthetic Virtual Lab, with the same 14 breaths/min, 40 lux fixture. Desktop captures use 1440 × 900 and mobile emulation uses 390 × 844. See the [Virtual Lab guide](../simulation/VIRTUAL_LAB_GUIDE.md#browser-screenshots) for the comparison.

placement-positions.svg is an original language-neutral schematic of seated, lying and stationary standing geometries; it is not a tested setup, RF map or reproduction of a vendor diagram. Refer to the localized posture tables for evidence status.

## Mermaid-first documentation policy
Architecture, state flows, scientific numerical summaries and synthetic report charts are now maintained in Markdown Mermaid blocks. The old six architecture/chart SVGs are retained as historical linked assets for backwards compatibility, not canonical diagrams. Photos, physical placement, light-use illustration, quick-start comic and actual Virtual Lab screenshots are intentionally retained. Do not replace them with abstract flowcharts. Quantitative figures include exact tables, units, sources and synthetic/real labels. Confidence-interval schematic is not to scale; missing observations are never joined across gaps. Prefer standard flowchart and xychart-beta syntax; check [GitHub Mermaid support](https://docs.github.com/en/get-started/writing-on-github/working-with-advanced-formatting/creating-diagrams) and rendered Markdown after edits. No new build dependencies.
