# BreatheSense — Manuale utente

[English](USER_GUIDE.en.md) · [Italiano](USER_GUIDE.it.md) · [Deutsch](USER_GUIDE.de.md) · [Français](USER_GUIDE.fr.md) · [Español](USER_GUIDE.es.md)

**Prototipo di ricerca C1, non dispositivo medico né sistema di emergenza.** L'uso previsto è da seduti, con un piccolo dispositivo sul tavolo e una luce delicata. Non è prevista un'installazione sopra il letto per questo caso d'uso. Le misure da seduti non sono ancora validate e il produttore avverte del rischio di errori alla scrivania. Prima della verifica tecnica dell'arresto, usare soltanto il [simulatore](https://solimena.github.io/breathe-sense/) o prove al banco. L'adattamento fisico è disabilitato. Prima fase: adulti consenzienti a riposo; non durante panico acuto, esercizio, né per minori o persone vulnerabili/cliniche senza valutazione professionale.

## 1. Conosci il dispositivo

![Kit originale Seeed MR60BHA2](https://files.seeedstudio.com/wiki/mmwave-for-xiao/mr60/mr60bha2.jpg)

Kit Seeed Studio MR60BHA2 (SKU 114993387). Il radar stima i movimenti del torace, il LED suggerisce il ritmo e il sensore ambientale regola la luminosità. Smartphone o PC per i controlli locali. Fascia cardio o wearable compatibile facoltativi. [Foto, attribuzione e componenti](../../hardware/HARDWARE_PHOTOS.md). [M1, P1]

## 2. Posizionalo davanti a te

![Una persona seduta, radar stabile sul tavolo orientato al torace, esempio 0,8–1 m](../../assets/placement-seated.svg)

Per la **prova sperimentale da seduti**, accomodati con schiena sostenuta e piedi appoggiati a terra. Orienta il radar verso il torace, circa alla sua altezza, partendo da 0,8–1 m. Lascia libera la parte anteriore e visibile la luce senza allungare il collo. Una sola persona nell'area; evita oggetti in movimento, barriere riflettenti e vibrazioni. Respira normalmente durante l'acquisizione: il datasheet indica circa un minuto come tempo tipico, non garantito. Se mancano ancora i dati, non forzare postura o respiro. [M1–M2, S1, P2]

## 3. Collega e avvia (prototipo attuale)

Un tecnico deve prima installare C1, conservare il firmware originale e verificare l'arresto sicuro. Usa l'ingresso USB 5 V previsto dal kit e un alimentatore idoneo da 5 V/1 A. All'accensione il LED deve rimanere spento. In C1 il tecnico attiva la rete Wi-Fi isolata dalla console USB (`enable`); collega lo smartphone alla rete indicata, mantieni la connessione anche senza Internet, apri [http://192.168.4.1](http://192.168.4.1) e inserisci il codice separato mostrato in console. Non condividerlo. Questa è una procedura da prototipo, non l'esperienza quotidiana desiderata. [Installazione e prove](../../C1_HARDWARE.md).

Dopo la verifica dell'arresto, scegli nella pagina locale un ritmo già confortevole, autorizza la sessione e premi Start. Registrare è facoltativo e richiede consenso separato. Non rallentare solo per raggiungere un numero. [P1, P3, S2–S3]

## 4. Segui la luce solo se ti è confortevole

![Luce che aumenta e diminuisce; verde adattivo, azzurro fisso, spento all'arresto](../../assets/light-guide.svg)

Quando aumenta, inspira delicatamente; quando diminuisce, espira. Non serve guardarla continuamente, respirare più a fondo, trattenere il respiro o sincronizzarsi perfettamente. Non esiste un ritmo migliore per tutti. Azzurro: ritmo fisso (manuale, fallback o recupero). Verde: guida adattiva validata, non significa che sei calmo; non disponibile sul dispositivo fisico C1. Spento in arresto/attesa: nessuna guida (la luce si attenua anche tra i respiri). La luce ambientale influisce sulla luminosità. Se provi disagio, ignora la luce, interrompi e torna al respiro naturale. [S2–S3, P1, P3]

## 5. Misure e sensori facoltativi

Respiri/min = cicli completi; bpm cardiaci = battiti/min. Radar e wearable sono stime separate. Un valore assente o inaffidabile non è zero. Nessuno dei due parametri diagnostica l'ansia. In C1 puoi collegare una sorgente Bluetooth Heart Rate Service compatibile: avvia la scansione, seleziona il tuo dispositivo, autorizza l'associazione al partecipante e connetti. Può fornire intervalli tra battiti, non il tracciato ECG via HRS. HR/HRV non comandano il ritmo in C1; HRV non disponibile nel report C1. Gli adapter ECG futuri non sono implementati. [Evidenze cardiache](../../science/CARDIAC_EVIDENCE.md), [architettura](../../architecture/PHYSIOLOGICAL_INTEGRATION.md). [P1, P4]

## 6. Se qualcosa non funziona

![Evita altre persone, oggetti mobili, barriere riflettenti e vibrazioni](../../assets/placement-interference.svg)

| Situazione | Cosa fare |
|---|---|
| Nessun dato | Attendi l'acquisizione, verifica orientamento/distanza e una sola persona ferma. Da seduti i dati possono restare assenti. |
| Dati instabili | Elimina oggetti mobili o barriere e stabilizza il kit. Non inseguire un valore. |
| Luce azzurra | Ritmo fisso, non allarme. C1 fisico è volutamente non adattivo. |
| Luce spenta | Verifica se la sessione è ferma/in attesa o in fase attenuata; controlla l'alimentazione. Non è un giudizio di sicurezza. |
| Wearable assente | Verifica HRS e associazione autorizzata; puoi continuare senza. |
| Disagio o capogiri | Interrompi, respira normalmente; per sintomi nuovi o gravi cerca assistenza medica appropriata. |

Premi Stop nella pagina, usa `stop` nella console USB o scollega l'alimentazione. Nessuna ripresa automatica dopo reset. Grave mancanza d'aria, dolore toracico o svenimento nuovi richiedono valutazione medica urgente: non affidarti al dispositivo. [M1–M2, S1–S3, P1–P4]

## 7. Report e simulazione senza hardware

Se hai autorizzato la registrazione, consulta il report dopo la sessione distinguendo le sorgenti. Esporta o elimina i dati locali; i file esportati vanno cancellati separatamente. Non caricare dati fisiologici reali su GitHub o nel simulatore pubblico.

[Apri il Virtual Lab](https://solimena.github.io/breathe-sense/): scegli uno scenario in Replay e premi Run scenario. Usa solo dati sintetici, non misura il tuo corpo. [Guida simulatore](../../simulation/VIRTUAL_LAB_GUIDE.md). [P1, P4]

## Perché queste istruzioni?

[Fonti e motivazioni M1–M2, S1–S3, P1–P4](../USAGE_RATIONALE.md). [Posizionamento e indicazioni contrastanti del produttore](../../hardware/PLACEMENT_GUIDE.md).
