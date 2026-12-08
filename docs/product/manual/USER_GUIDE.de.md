# BreatheSense — Benutzerhandbuch

[English](USER_GUIDE.en.md) · [Italiano](USER_GUIDE.it.md) · [Deutsch](USER_GUIDE.de.md) · [Français](USER_GUIDE.fr.md) · [Español](USER_GUIDE.es.md)

**Forschungsprototyp C1, kein Medizinprodukt oder Notfallmonitor.** Geplant ist die Nutzung im Sitzen mit einem kleinen Gerät auf dem Tisch und sanftem Licht. Eine Montage über dem Bett ist dafür nicht vorgesehen. Messungen im Sitzen sind noch nicht validiert; der Hersteller warnt vor Messfehlern am Schreibtisch. Bis zur technischen Überprüfung der Stopp-Funktion nur [Simulator](https://solimena.github.io/breathe-sense/) oder Prüfstand nutzen. Die adaptive Funktion am realen Gerät ist deaktiviert. Erste Teilnehmende: einwilligende Erwachsene in Ruhe, nicht bei akuter Panik, Sport, Minderjährigen oder vulnerablen/klinischen Gruppen ohne fachliche Prüfung.

## 1. Das Gerät kennenlernen

![Originales Seeed MR60BHA2-Kit](https://files.seeedstudio.com/wiki/mmwave-for-xiao/mr60/mr60bha2.jpg)

Seeed Studio MR60BHA2-Kit (SKU 114993387). Das Radar schätzt Brustkorbbewegungen, die LED gibt einen Rhythmus vor, der Lichtsensor passt die Helligkeit an. Smartphone oder PC dienen der lokalen Bedienung. Ein kompatibler Brustgurt oder Wearable ist optional. [Fotos, Quellen und Bauteile](../../hardware/HARDWARE_PHOTOS.md). [M1, P1]

## 2. Vor sich aufstellen

![Eine sitzende Person vor dem stabilen Radar, auf Brusthöhe, beispielhaft 0,8–1 m](../../assets/placement-seated.svg)

Für den **Versuch im Sitzen** bequem sitzen, Rücken abstützen, Füße auf den Boden stellen. Radar ungefähr auf Brusthöhe zum Brustkorb ausrichten, zunächst in 0,8–1 m Abstand. Vorderseite freihalten; Licht ohne Überstrecken des Halses sichtbar machen. Nur eine Person im Messbereich; bewegte Gegenstände, reflektierende Hindernisse und Erschütterungen vermeiden. Während der Erfassung normal atmen; das Datenblatt nennt ungefähr eine Minute als typische Erfassungszeit, ohne Garantie. Bei fehlenden Werten weder Haltung noch Atmung erzwingen. [M1–M2, S1, P2]

## 3. Anschließen und starten (aktueller Prototyp)

Eine Fachperson muss C1 installieren, die Originalfirmware sichern und die Stopp-Funktion prüfen. Den vorgesehenen 5-V-USB-Eingang und ein geeignetes 5-V/1-A-Netzteil nutzen. Beim Einschalten bleibt die LED aus. Bei C1 aktiviert die Fachperson das isolierte WLAN über die USB-Konsole (`enable`). Smartphone mit dem angezeigten Netzwerk verbinden, auch ohne Internet verbunden bleiben, [http://192.168.4.1](http://192.168.4.1) öffnen und den separaten Zugangscode aus der Konsole eingeben. Code nicht weitergeben. Dies ist die Einrichtung eines Prototyps, nicht das angestrebte Alltagserlebnis. [Installation und Prüfungen](../../C1_HARDWARE.md).

Nach verifiziertem Stopp in der lokalen Oberfläche ein bereits angenehmes Tempo wählen, Sitzung autorisieren und Start drücken. Aufzeichnung ist freiwillig und erfordert gesonderte Einwilligung. Nicht langsamer atmen, nur um eine Zahl zu erreichen. [P1, P3, S2–S3]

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

Stop in der Oberfläche, `stop` in der USB-Konsole oder USB-Strom trennen. Kein automatischer Neustart nach Reset. Neue schwere Atemnot, Brustschmerz oder Ohnmacht erfordern dringende medizinische Abklärung; nicht auf das Gerät verlassen. [M1–M2, S1–S3, P1–P4]

## 7. Bericht und Simulation ohne Hardware

Bei erlaubter Aufzeichnung Bericht nach der Sitzung ansehen, Quellen getrennt betrachten. Lokal exportieren oder löschen; exportierte Dateien separat löschen. Keine echten physiologischen Daten auf GitHub oder im öffentlichen Simulator hochladen.

[Virtual Lab öffnen](https://solimena.github.io/breathe-sense/): unter Replay ein Szenario wählen und Run scenario drücken. Nur synthetische Daten, keine Körpermessung. [Simulator-Anleitung](../../simulation/VIRTUAL_LAB_GUIDE.md). [P1, P4]

## Warum diese Hinweise?

[Quellen und Begründungen M1–M2, S1–S3, P1–P4](../USAGE_RATIONALE.md). [Aufstellung und widersprüchliche Herstellerangaben](../../hardware/PLACEMENT_GUIDE.md).
