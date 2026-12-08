# BreatheSense — Benutzerhandbuch

[English](USER_GUIDE.en.md) · [Italiano](USER_GUIDE.it.md) · [Deutsch](USER_GUIDE.de.md) · [Français](USER_GUIDE.fr.md) · [Español](USER_GUIDE.es.md)

**Aktueller Stand: Forschungsprototyp C1, noch nicht für Verkauf oder klinische Nutzung freigegeben.** Ziel ist eine einfache freiwillige Atemführung für Erwachsene in Ruhe, mit sanftem Licht und ohne notwendiges Wearable. Bis zur physischen Stopp-Prüfung nur [Simulator](https://solimena.github.io/breathe-sense/) oder Prüfstand nutzen. Adaptive Führung am realen Gerät ist deaktiviert. Nicht bei akuter Panik, Sport oder bei Minderjährigen oder vulnerablen/klinischen Gruppen ohne fachliche Prüfung einsetzen.

## 1. Das Gerät kennenlernen

![Originales Seeed MR60BHA2-Kit](https://files.seeedstudio.com/wiki/mmwave-for-xiao/mr60/mr60bha2.jpg)

Seeed Studio MR60BHA2-Kit (SKU 114993387). Das Radar schätzt Brustkorbbewegungen, die LED gibt einen Rhythmus vor, der Lichtsensor passt die Helligkeit an. Smartphone oder PC dienen der lokalen Bedienung. Ein kompatibler Brustgurt oder Wearable ist optional. [Fotos, Quellen und Bauteile](../../hardware/HARDWARE_PHOTOS.md). [M1, P1]

## 2. Eine bequeme Position wählen

![Drei Positionen: sitzend, liegend, stehend; Messvalidierung offen](../../assets/placement-positions.svg)

| Position | Gerät aufstellen | Messstatus |
|---|---|---|
| Sitzen | Stabiler Tisch, zum Brustkorb ausgerichtet, zunächst 0,8–1 m. | Geplanter Alltagseinsatz; Beta-Datenblatt zeigt Sitzen, aktuelle Wiki warnt vor Fehlern am Schreibtisch. Validierung offen. |
| Liegen | Sichere Ablage, zum Brustkorb ausgerichtet; Licht bequem sichtbar. | Herstellergeometrie für Schlaf als Referenz; andere Winkel und wache Nutzung zu prüfen. |
| Ruhig stehen | Stabile Ablage auf Brusthöhe, zum Körper ausgerichtet. Nicht in der Hand halten. | Experimentell, keine positionsspezifische Validierung. Bei Unsicherheit hinsetzen. |
| Gehen, Sport, mehrere Personen im Messbereich | Radarwerte nicht zur Führung oder Beurteilung verwenden. | Außerhalb der vorgesehenen Messbedingungen. |

In jeder Position nur eine Person im Messbereich, Gerät stabil, Brustkorb zum Radar. Neuere Firmware-Dokumentation nennt 0,5–1,5 m Kernbereich; Versuche bei 0,8–1 m beginnen. Erfassung abwarten (Beta-Datenblatt: typisch etwa eine Minute). Reflektierende Hindernisse, Ventilatoren, bewegte Objekte und Erschütterungen vermeiden. Fehlenden, eingefrorenen oder instabilen Werten nicht nachjagen. Hals und Haltung nicht erzwingen, bei Schwindel nicht stehen bleiben. Die geneigte Montage über dem Bett ist eine spezielle Schlafreferenz, keine Voraussetzung für alltägliche Lichtführung. Festes Tempo und gültige Messungen sind getrennt. [M1–M3, S1–S2, P2]

## 3. Erste Inbetriebnahme

**Bereits konfiguriertes BreatheSense (geplante Kaufoption).** Sobald ein freigegebenes, geprüftes Gerät verfügbar ist, sind weder Softwareinstallation noch Fachperson erforderlich. Beiliegende Verbindungsanleitung befolgen, USB-Strom anschließen, bequeme Position wählen und Sitzung bewusst starten. Die endgültige Einrichtung für den Verkauf ist noch nicht implementiert oder festgelegt. C1 ist kein verkaufsfertiges Produkt.

**Seeed-Kit selbst gekauft?** BreatheSense lässt sich anhand des öffentlichen Projekts selbst aufbauen. Kit 114993387 prüfen, Computer und USB-Datenkabel bereithalten, passendes Firmwarepaket herunterladen, Originalsoftware sichern, vier geprüfte Images installieren und Stopp-Prüfungen am Prüfstand abschließen. [DIY-Anleitung](../../hardware/DIY_SETUP.md), vollständige Befehle und Wiederherstellung im [technischen Handbuch](../../C1_HARDWARE.md). Keine Fachperson zwingend nötig; wenn sichere Prüfungen nicht möglich sind, Simulator nutzen.

**C1 heute:** geeignetes 5-V/1-A-Netzteil am vorgesehenen USB-Eingang anschließen; LED bleibt zunächst aus. Bei jedem Start mit benötigtem Zugang USB-Konsole mit 115200 Baud öffnen, `enable` eingeben, angezeigtes WLAN verbinden, [http://192.168.4.1](http://192.168.4.1) öffnen, separaten Zugangscode eingeben. Zugangsdaten privat halten. Die Konsole ist eine Prototypgrenze, nicht das geplante Kauferlebnis. Nach verifiziertem Stopp angenehmes Tempo wählen, autorisieren und Start drücken. Aufzeichnung braucht gesonderte Einwilligung. [P1, P3, S2–S3]

## 4. Dem Licht nur folgen, wenn es angenehm ist

![Licht wird heller und dunkler; grün adaptiv, blau fest, aus bei Stopp](../../assets/light-guide.svg)

Bei zunehmendem Licht sanft einatmen, bei abnehmendem Licht ausatmen. Nicht ständig hinschauen, tiefer atmen, den Atem anhalten oder perfekt synchronisieren müssen. Es gibt kein für alle optimales Tempo. Blau: festes Tempo (manuell, Ersatzmodus oder Wiedererfassung). Grün: validierte adaptive Führung, kein Zeichen für Ruhe; am physischen C1 nicht verfügbar. Aus bei Stopp/Leerlauf: keine Führung (auch zwischen Atemzügen wird das Licht dunkler). Umgebungslicht beeinflusst die Helligkeit. Bei Unwohlsein Licht ignorieren, stoppen und normal atmen. [S2–S3, P1, P3]

## 5. Messwerte und optionale Sensoren

Atemzüge/min sind vollständige Atemzyklen, Herzfrequenz (bpm) Herzschläge pro Minute. Radar und Wearable liefern getrennte Schätzwerte. Fehlende/ungültige Werte sind nicht null. Beide Größen diagnostizieren keine Angst. In C1 kann eine kompatible Bluetooth-HRS-Quelle verbunden werden: Suche starten, eigenes Gerät auswählen, Zuordnung zur teilnehmenden Person autorisieren und verbinden. HRS kann Schlagintervalle liefern, jedoch keine EKG-Kurve. HR/HRV steuern C1 nicht; HRV ist im C1-Bericht nicht verfügbar. Zukünftige EKG-Adapter sind nicht implementiert. [Kardiale Evidenz](../../science/CARDIAC_EVIDENCE.md), [Architektur](../../architecture/PHYSIOLOGICAL_INTEGRATION.md). [P1, P4]

## 6. Hilfe bei Problemen

![Weitere Personen, bewegte Objekte, reflektierende Hindernisse und Erschütterungen vermeiden](../../assets/placement-interference.svg)

| Situation | Maßnahme |
|---|---|
| Keine Werte | Erfassungszeit abwarten, Richtung/Abstand prüfen, eine ruhige Person. Im Sitzen können Werte fehlen. |
| Instabile Werte | Bewegte Objekte/Hindernisse entfernen, Gerät stabilisieren; keiner Zahl nachjagen. |
| Blau | Festes Tempo, kein Alarm. Das reale C1 ist absichtlich nicht adaptiv. |
| Licht aus | Stopp/Leerlauf oder dunkle Phase prüfen, ggf. USB-Stromversorgung. Keine Sicherheitsbeurteilung. |
| Wearable fehlt | HRS und autorisierte Verbindung prüfen; ohne Wearable weiter möglich. |
| Unwohlsein/Schwindel | Stoppen, normal atmen; bei neuen oder schweren Beschwerden medizinische Hilfe suchen. |

Stop in der Oberfläche, `stop` in der USB-Konsole oder USB-Strom trennen. Kein automatischer Neustart nach Reset. Neue schwere Atemnot, Brustschmerz oder Ohnmacht erfordern dringende medizinische Abklärung; nicht auf das Gerät verlassen. [M1–M3, S1–S3, P1–P4]

## 7. Bericht und Simulation ohne Hardware

Bei erlaubter Aufzeichnung Bericht nach der Sitzung ansehen, Quellen getrennt betrachten. Lokal exportieren oder löschen; exportierte Dateien separat löschen. Keine echten physiologischen Daten auf GitHub oder im öffentlichen Simulator hochladen.

[Virtual Lab öffnen](https://solimena.github.io/breathe-sense/): Baseline to recovery wählen und Run example drücken. Nur synthetische Daten, keine Körpermessung. [Simulator-Anleitung](../../simulation/VIRTUAL_LAB_GUIDE.md). [P1, P4]

## Warum diese Hinweise?

[Quellen und Begründungen M1–M3, S1–S3, P1–P4](../USAGE_RATIONALE.md). [Aufstellung und widersprüchliche Herstellerangaben](../../hardware/PLACEMENT_GUIDE.md).
