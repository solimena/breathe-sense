# BreatheSense — Manuel utilisateur

[English](USER_GUIDE.en.md) · [Italiano](USER_GUIDE.it.md) · [Deutsch](USER_GUIDE.de.md) · [Français](USER_GUIDE.fr.md) · [Español](USER_GUIDE.es.md)

**État actuel : prototype de recherche C1, pas encore commercialisé ni validé pour un usage clinique.** L'objectif est un guidage respiratoire volontaire et simple pour adultes au repos, avec une lumière douce et sans montre obligatoire. Avant la vérification physique de l'arrêt, utiliser le [simulateur](https://solimena.github.io/breathe-sense/) ou un banc d'essai. Le mode adaptatif physique est désactivé. Ne pas utiliser pendant une crise de panique aiguë, un exercice, ni pour des mineurs ou populations vulnérables/cliniques sans avis professionnel.

## 1. Découvrir l'appareil

![Kit Seeed MR60BHA2 original](https://files.seeedstudio.com/wiki/mmwave-for-xiao/mr60/mr60bha2.jpg)

Kit Seeed Studio MR60BHA2 (SKU 114993387). Le radar estime les mouvements du thorax, la LED propose un rythme, le capteur de lumière ajuste la luminosité. Téléphone ou ordinateur pour les commandes locales. Ceinture cardiaque ou montre compatible facultative. [Photos, attribution et composants](../../hardware/HARDWARE_PHOTOS.md). [M1, P1]

## 2. Choisir une position confortable

![Trois positions : assis, allongé, debout ; mesures à valider](../../assets/placement-positions.svg)

| Position | Placement de l'appareil | État des mesures |
|---|---|---|
| Assis | Table stable, face au thorax, à 0,8–1 m au départ. | Usage quotidien visé; illustré dans la fiche beta, mais Wiki actuelle avertit des erreurs au bureau. À valider. |
| Allongé | Support sûr, orienté vers le thorax, lumière visible naturellement. | Géométrie sommeil du fabricant comme référence; autres angles et usage éveillé à valider. |
| Debout, immobile | Support stable à hauteur du thorax. Ne pas tenir l'appareil à la main. | Expérimental, non validé dans cette posture. S'asseoir en cas d'instabilité. |
| Marche, sport, plusieurs personnes dans la zone | Ne pas utiliser les mesures radar pour se guider ou s'évaluer. | Hors conditions prévues de mesure. |

Dans chaque position, une seule personne dans la zone, appareil stable et thorax face au radar. La documentation récente du micrologiciel indique une zone centrale de 0,5–1,5 m; commencer les essais à 0,8–1 m. Attendre la stabilisation (environ une minute typique dans la fiche beta). Éviter obstacles réfléchissants, ventilateurs, objets mobiles et vibrations. Ne pas chercher à suivre des valeurs absentes, figées ou instables. Ne pas forcer le cou ni la posture; ne pas rester debout en cas de vertige. Le montage incliné au-dessus du lit est une référence spécifique au sommeil, non une exigence du guidage lumineux quotidien. Guidage fixe et mesures valides sont distincts. [M1–M3, S1–S2, P2]

## 3. Première mise en service

**BreatheSense déjà configuré (option commerciale prévue).** Lorsqu'un appareil testé et commercialisable sera disponible, aucune installation logicielle ni intervention technique ne devrait être nécessaire. Suivre les instructions de connexion fournies, brancher l'USB, choisir une position confortable et démarrer volontairement. La mise en service commerciale n'est pas encore définie ni implémentée. C1 n'est pas prêt à la vente.

**Kit Seeed acheté séparément ?** Construire BreatheSense soi-même est possible avec le projet public. Vérifier le kit 114993387, préparer un ordinateur et un câble USB de données, télécharger le paquet correspondant, sauvegarder le logiciel d'origine, installer les quatre images vérifiées et terminer les essais d'arrêt au banc. [Guide de configuration DIY](../../hardware/DIY_SETUP.md), commandes et restauration dans le [manuel technique](../../C1_HARDWARE.md). Pas de technicien obligatoire; si les vérifications ne peuvent être réalisées en sécurité, utiliser le simulateur.

**C1 aujourd'hui :** brancher le kit sur une alimentation USB adaptée 5 V/1 A. La lumière reste éteinte un instant, puis se met à respirer toute seule : elle s'intensifie à l'inspiration, s'éteint complètement à l'expiration et recommence aussitôt. Aucun ordinateur, Wi-Fi, mot de passe ni bouton n'est nécessaire. La lumière est blanche tant que le capteur cherche votre respiration et devient verte quand le signal est stable. La séance dure cinq minutes, puis la lumière s'éteint. Pour une autre séance, débranchez puis rebranchez le câble. Après l'installation d'un nouveau logiciel, débranchez et rebranchez une fois. Enregistrement, tableau de bord et capteurs cardiaques sont des options avec consentement distinct. Pour le tableau de bord, saisir `enable` dans la console USB à 115200 bauds, rejoindre le Wi-Fi affiché et entrer le code d'accès distinct. [P1, P3, S2–S3]

## 4. Suivre la lumière seulement si c'est confortable

![Lumière croissante puis décroissante; vert adaptatif, bleu fixe, éteint à l'arrêt](../../assets/light-guide.svg)

Inspirer doucement quand la lumière augmente, expirer quand elle diminue. Inutile de la fixer continuellement, de respirer plus profondément, de retenir son souffle ou de se synchroniser parfaitement. Aucun rythme n'est optimal pour tout le monde. Bleu : rythme fixe (manuel, secours ou récupération). Vert : guidage adaptatif validé, pas un signe de calme; indisponible sur le C1 physique. Éteint à l'arrêt/au repos : pas de guidage (la lumière baisse également entre les cycles). La lumière ambiante influe sur la luminosité. En cas d'inconfort, ignorer la lumière, arrêter et reprendre une respiration naturelle. [S2–S3, P1, P3]

## 5. Mesures et capteurs facultatifs

Respirations/min : cycles complets; fréquence cardiaque (bpm) : battements/min. Radar et montre fournissent des estimations distinctes. Une valeur absente ou non fiable n'est pas zéro. Aucun de ces paramètres ne diagnostique l'anxiété. C1 peut connecter une source Bluetooth Heart Rate Service compatible : lancer la recherche, choisir son appareil, autoriser l'association au participant et connecter. HRS peut transmettre des intervalles entre battements, mais pas de tracé ECG. FC/VFC ne pilotent pas le rythme C1; la VFC n'est pas disponible dans le rapport C1. Les futurs adaptateurs ECG ne sont pas implémentés. [Évidences cardiaques](../../science/CARDIAC_EVIDENCE.md), [architecture](../../architecture/PHYSIOLOGICAL_INTEGRATION.md). [P1, P4]

## 6. En cas de problème

![Éviter autres personnes, objets mobiles, obstacles réfléchissants et vibrations](../../assets/placement-interference.svg)

| Situation | Action |
|---|---|
| Pas de données | Attendre l'acquisition, vérifier direction/distance, une personne immobile. Les données peuvent rester absentes en position assise. |
| Données instables | Écarter objets mobiles/obstacles, stabiliser le kit; ne pas chercher à atteindre un chiffre. |
| Lumière bleue | Rythme fixe, pas une alarme. C1 physique volontairement non adaptatif. |
| Lumière éteinte | Vérifier arrêt/attente ou phase sombre, puis alimentation si nécessaire. Ce n'est pas une évaluation de sécurité. |
| Montre absente | Vérifier HRS et connexion autorisée; poursuivre sans si souhaité. |
| Inconfort ou vertiges | Arrêter, respirer normalement; consulter pour tout symptôme nouveau ou grave. |

Utiliser Stop dans l'interface, `stop` dans la console USB ou débrancher l'alimentation. Après un arrêt, la fin du temps ou une perte de signal, la lumière reste éteinte jusqu'au rebranchement ; une réinitialisation ou une coupure ne démarre jamais une séance seule. Essoufflement sévère nouveau, douleur thoracique ou perte de connaissance nécessitent une évaluation médicale urgente; ne pas se fier à l'appareil. [M1–M3, S1–S3, P1–P4]

## 7. Rapport et simulation sans matériel

Si l'enregistrement a été autorisé, consulter le rapport après la séance en distinguant les sources. Exporter ou supprimer les données locales; supprimer séparément les fichiers exportés. Ne pas envoyer de données physiologiques réelles sur GitHub ou dans le simulateur public.

[Ouvrir le Virtual Lab](https://solimena.github.io/breathe-sense/) : sélectionner Baseline to recovery, puis Run example. Données synthétiques uniquement, aucune mesure du corps. [Guide simulateur](../../simulation/VIRTUAL_LAB_GUIDE.md). [P1, P4]

## Limites de ce prototype

- Seul un profil de banc d'essai du propriétaire démarre seul : 12 respirations par minute, cinq minutes. Pas pour un usage sans surveillance. Pour l'appareil, une coupure de courant ressemble à un branchement volontaire ; ne le laissez pas sur une alimentation commutée ou sans surveillance. Débrancher reste le moyen sûr d'arrêter.
- Si le radar indique que personne n'est présent pendant environ deux secondes, la séance se termine. Si cela arrive quand vous vous asseyez après le branchement, rebranchez une fois assis devant le capteur.
- Avec peu de lumière ambiante, la lumière n'a que quelques niveaux et peut rester éteinte environ un cinquième de chaque respiration. C'est une limite de la LED, pas une panne.
- Vert signifie signal stable, pas calme ni sécurité ; le rythme n'est pas adapté à vous.
- La chaleur, la consommation et le confort lumineux n'ont pas encore été mesurés sur du matériel réel. Ni dispositif médical ni diagnostic.

## Pourquoi ces instructions ?

[Sources et justifications M1–M3, S1–S3, P1–P4](../USAGE_RATIONALE.md). [Placement et indications divergentes du fabricant](../../hardware/PLACEMENT_GUIDE.md).
