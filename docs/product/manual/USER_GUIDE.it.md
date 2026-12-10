# BreatheSense — Manuale utente

[English](USER_GUIDE.en.md) · [Italiano](USER_GUIDE.it.md) · [Deutsch](USER_GUIDE.de.md) · [Français](USER_GUIDE.fr.md) · [Español](USER_GUIDE.es.md)

**Stato attuale: prototipo di ricerca C1, non ancora rilasciato per la vendita o l'uso clinico.** L'obiettivo è una guida respiratoria semplice e volontaria per adulti a riposo, con una piccola luce e senza wearable obbligatorio. Prima della verifica fisica dell'arresto usa il [Virtual Lab](https://solimena.github.io/breathe-sense/) o fai prove al banco. L'adattamento fisico è disabilitato. Non usare durante panico acuto, esercizio, né per minori o persone vulnerabili/cliniche senza valutazione professionale.

## 1. Conosci il dispositivo

![Kit originale Seeed MR60BHA2](https://files.seeedstudio.com/wiki/mmwave-for-xiao/mr60/mr60bha2.jpg)

Kit Seeed Studio MR60BHA2 (SKU 114993387). Il radar stima i movimenti del torace, il LED suggerisce il ritmo e il sensore ambientale ha solo funzione diagnostica. Smartphone o PC per i controlli locali. Fascia cardio o wearable compatibile facoltativi. [Foto, attribuzione e componenti](../../hardware/HARDWARE_PHOTOS.md). [M1, P1]

## 2. Scegli una posizione comoda

![Tre posizioni: seduto, sdraiato, in piedi; misurazioni da validare](../../assets/placement-positions.svg)

| Posizione | Dove mettere il dispositivo | Stato della misurazione |
|---|---|---|
| Seduto | Su un tavolo stabile, verso il torace, inizialmente a 0,8–1 m. | Uso quotidiano previsto; illustrato nel datasheet beta, ma la Wiki attuale avverte del rischio di errori alla scrivania. Da validare. |
| Sdraiato | Su un supporto sicuro orientato al torace, con luce visibile naturalmente. | Geometria per il sonno indicata da Seeed; altri angoli e uso da svegli da validare. |
| In piedi, fermo | Su un supporto stabile all'altezza del torace, rivolto verso di te. Non tenerlo in mano. | Sperimentale, senza validazione specifica. Se sei instabile, siediti. |
| Camminando, facendo sport, con più persone nell'area | Non usare le letture radar per guidarti o valutarti. | Fuori dalle condizioni previste per le misure. |

In ogni posizione, una sola persona nell'area, dispositivo fermo e torace rivolto al radar. La documentazione del firmware recente indica una zona utile di 0,5–1,5 m; nelle prove parti da 0,8–1 m. Attendi che il segnale si stabilizzi (circa un minuto è il tempo tipico nel datasheet beta). Evita barriere riflettenti, ventilatori, oggetti mobili e vibrazioni. Se i dati mancano, restano congelati o sono instabili, non inseguirli. Non sforzare il collo, non imporre la postura e non restare in piedi se hai capogiri. Sdraiarsi non significa dover installare il dispositivo sopra il letto: l'installazione inclinata Seeed è uno specifico riferimento per il sonno, non un requisito della guida luminosa quotidiana. Guida fissa e validità delle misure sono due aspetti distinti. [M1–M3, S1–S2, P2]

## 3. Prima accensione

**Hai acquistato BreatheSense già configurato? (Opzione commerciale prevista.)** Quando sarà disponibile un dispositivo rilasciato e verificato, non dovrai installare software né chiamare un tecnico. Segui le istruzioni di collegamento incluse, collega l'alimentazione USB, mettiti comodo e avvia volontariamente la sessione. La modalità di prima configurazione commerciale non è ancora definita o implementata: C1 non è un prodotto pronto alla vendita.

**Hai acquistato autonomamente il kit Seeed?** Puoi costruire BreatheSense in autonomia grazie al progetto pubblico. Verifica il kit (114993387), prepara un computer e un cavo USB dati, scarica il pacchetto firmware corrispondente, salva il software originale, installa le quattro immagini verificate e completa i controlli di arresto al banco prima di una sessione con una persona. Segui la [guida di configurazione fai da te](../../hardware/DIY_SETUP.md); comandi completi e ripristino nel [manuale tecnico](../../C1_HARDWARE.md). Non è obbligatorio un tecnico; se non riesci a completare i controlli in sicurezza, usa il simulatore.

**Per usare C1 oggi:** collega il kit a un alimentatore USB idoneo da 5 V/1 A. La luce resta spenta un attimo e poi inizia a respirare da sola: si intensifica quando inspiri, si spegne del tutto quando espiri e ricomincia subito. Non servono computer, Wi-Fi, password o pulsanti. La luce è bianca finché il sensore cerca il tuo respiro e diventa verde quando il segnale è stabile. La guida autonoma continua finché è alimentata, anche se il segnale non è affidabile. Interrompi o scollega quando vuoi. Dopo aver installato un nuovo software, scollega e ricollega una volta. Registrazione, pannello e fasce cardiache sono extra opzionali con consenso separato. Per il pannello digita `enable` nella console USB a 115200 baud, collegati al Wi-Fi indicato e inserisci il codice di accesso separato. [P1, P3, S2–S3]

## 4. Segui la luce solo se ti è confortevole

![Luce che aumenta e diminuisce; bianco in acquisizione, verde acquisito, spento all'arresto](../../assets/light-guide.svg)

Quando aumenta, inspira delicatamente; quando diminuisce, espira. Non serve guardarla continuamente, respirare più a fondo, trattenere il respiro o sincronizzarsi perfettamente. Non esiste un ritmo migliore per tutti. Bianco: segnale assente, incerto o in acquisizione. Verde: criteri di acquisizione soddisfatti. Entrambi indicano una guida fissa; l'adattività fisica resta disabilitata. Spento in arresto/attesa: nessuna guida (la luce si attenua anche tra i respiri). La luce ambientale non regola la luminosità. Se provi disagio, ignora la luce, interrompi e torna al respiro naturale. [S2–S3, P1, P3]

## 5. Misure e sensori facoltativi

Respiri/min = cicli completi; bpm cardiaci = battiti/min. Radar e wearable sono stime separate. Un valore assente o inaffidabile non è zero. Nessuno dei due parametri diagnostica l'ansia. In C1 puoi collegare una sorgente Bluetooth Heart Rate Service compatibile: avvia la scansione, seleziona il tuo dispositivo, autorizza l'associazione al partecipante e connetti. Può fornire intervalli tra battiti, non il tracciato ECG via HRS. HR/HRV non comandano il ritmo in C1; HRV non disponibile nel report C1. Gli adapter ECG futuri non sono implementati. [Evidenze cardiache](../../science/CARDIAC_EVIDENCE.md), [architettura](../../architecture/PHYSIOLOGICAL_INTEGRATION.md). [P1, P4]

## 6. Se qualcosa non funziona

![Evita altre persone, oggetti mobili, barriere riflettenti e vibrazioni](../../assets/placement-interference.svg)

| Situazione | Cosa fare |
|---|---|
| Nessun dato | Attendi l'acquisizione, verifica orientamento/distanza e una sola persona ferma. Da seduti i dati possono restare assenti. |
| Dati instabili | Elimina oggetti mobili o barriere e stabilizza il kit. Non inseguire un valore. |
| Luce bianca | Segnale incerto o in acquisizione; la guida fissa continua. |
| Luce spenta | Verifica se la sessione è ferma/in attesa o in fase attenuata; controlla l'alimentazione. Non è un giudizio di sicurezza. |
| Wearable assente | Verifica HRS e associazione autorizzata; puoi continuare senza. |
| Disagio o capogiri | Interrompi, respira normalmente; per sintomi nuovi o gravi cerca assistenza medica appropriata. |

Premi Stop nella pagina, usa `stop` nella console USB o scollega l'alimentazione. Dopo un arresto, la fine del tempo o una perdita di segnale la luce resta spenta finché non ricolleghi l'alimentazione; un reset o un'interruzione non avvia mai da sola una sessione. Grave mancanza d'aria, dolore toracico o svenimento nuovi richiedono valutazione medica urgente: non affidarti al dispositivo. [M1–M3, S1–S3, P1–P4]

## 7. Report e simulazione senza hardware

Se hai autorizzato la registrazione, consulta il report dopo la sessione distinguendo le sorgenti. Esporta o elimina i dati locali; i file esportati vanno cancellati separatamente. Non caricare dati fisiologici reali su GitHub o nel simulatore pubblico.

[Apri il Virtual Lab](https://solimena.github.io/breathe-sense/): scegli Baseline to recovery e premi Run example. Usa solo dati sintetici, non misura il tuo corpo. [Guida simulatore](../../simulation/VIRTUAL_LAB_GUIDE.md). [P1, P4]

## Limiti di questo prototipo

- Solo un profilo da banco del proprietario parte da solo: 6 respiri al minuto di default, configurabili, senza limite di durata. Non per uso senza sorveglianza. Per il dispositivo un'interruzione di corrente equivale a un collegamento voluto; non lasciarlo su un'alimentazione con interruttore o incustodita. Scollegare è sempre il modo sicuro per fermarsi.
- L'assenza o la perdita del segnale non interrompono la guida autonoma. Le sessioni manuali e di ricerca a tempo mantengono i propri limiti.
- Il limite di luminosità è fisso e il LED raggiunge lo zero alla fine del ciclo. Comfort e tempi percepiti restano da verificare.
- Verde significa segnale stabile, non calma o sicurezza; il ritmo non si adatta a te.
- Calore, consumo e comfort della luce non sono ancora stati misurati su hardware reale. Non è un dispositivo medico né una diagnosi.

## Perché queste istruzioni?

[Fonti e motivazioni M1–M3, S1–S3, P1–P4](../USAGE_RATIONALE.md). [Posizionamento e indicazioni contrastanti del produttore](../../hardware/PLACEMENT_GUIDE.md).
