# BreatheSense — Manuel utilisateur

[English](USER_GUIDE.en.md) · [Italiano](USER_GUIDE.it.md) · [Deutsch](USER_GUIDE.de.md) · [Français](USER_GUIDE.fr.md) · [Español](USER_GUIDE.es.md)

**Prototype de recherche C1, ni dispositif médical ni système d'urgence.** L'usage prévu est assis, avec un petit appareil sur une table et une lumière douce. Aucune installation au-dessus du lit n'est requise pour cet usage prévu. Les mesures en position assise ne sont pas validées et le fabricant avertit du risque d'erreurs au bureau. Avant la vérification technique de l'arrêt, utiliser uniquement le [simulateur](https://solimena.github.io/breathe-sense/) ou un banc d'essai. Le mode adaptatif physique est désactivé. Première phase : adultes consentants au repos, pas de crise de panique aiguë, d'exercice, de mineurs ou de populations vulnérables/cliniques sans avis professionnel.

## 1. Découvrir l'appareil

![Kit Seeed MR60BHA2 original](https://files.seeedstudio.com/wiki/mmwave-for-xiao/mr60/mr60bha2.jpg)

Kit Seeed Studio MR60BHA2 (SKU 114993387). Le radar estime les mouvements du thorax, la LED propose un rythme, le capteur de lumière ajuste la luminosité. Téléphone ou ordinateur pour les commandes locales. Ceinture cardiaque ou montre compatible facultative. [Photos, attribution et composants](../../hardware/HARDWARE_PHOTOS.md). [M1, P1]

## 2. Le placer devant soi

![Une personne assise face au radar stable, à hauteur du thorax, exemple 0,8–1 m](../../assets/placement-seated.svg)

Pour **l'essai expérimental en position assise**, s'installer confortablement, dos soutenu et pieds au sol. Orienter le radar vers le thorax, approximativement à sa hauteur, à une distance initiale de 0,8–1 m. Dégager l'avant et rendre la lumière visible sans tendre le cou. Une seule personne dans la zone; éviter objets mobiles, obstacles réfléchissants et vibrations. Respirer normalement pendant l'acquisition : la fiche technique indique environ une minute en conditions typiques, sans garantie. Si les données restent absentes, ne pas forcer la posture ou la respiration. [M1–M2, S1, P2]

## 3. Brancher et démarrer (prototype actuel)

Un technicien doit installer C1, sauvegarder le micrologiciel d'origine et vérifier l'arrêt sûr. Utiliser l'entrée USB 5 V prévue et une alimentation adaptée de 5 V/1 A. La LED reste éteinte à la mise sous tension. Dans C1, le technicien active le Wi-Fi isolé depuis la console USB (`enable`); connecter le téléphone au réseau affiché, rester connecté même sans Internet, ouvrir [http://192.168.4.1](http://192.168.4.1) et saisir le code d'accès distinct de la console. Ne pas le partager. Cette procédure concerne le prototype, non l'expérience quotidienne visée. [Installation et essais](../../C1_HARDWARE.md).

Après vérification de l'arrêt, choisir un rythme déjà confortable dans l'interface locale, autoriser la séance et appuyer sur Start. L'enregistrement est facultatif et nécessite un consentement distinct. Ne pas ralentir pour atteindre un chiffre. [P1, P3, S2–S3]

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

Utiliser Stop dans l'interface, `stop` dans la console USB ou débrancher l'alimentation. Pas de reprise automatique après réinitialisation. Essoufflement sévère nouveau, douleur thoracique ou perte de connaissance nécessitent une évaluation médicale urgente; ne pas se fier à l'appareil. [M1–M2, S1–S3, P1–P4]

## 7. Rapport et simulation sans matériel

Si l'enregistrement a été autorisé, consulter le rapport après la séance en distinguant les sources. Exporter ou supprimer les données locales; supprimer séparément les fichiers exportés. Ne pas envoyer de données physiologiques réelles sur GitHub ou dans le simulateur public.

[Ouvrir le Virtual Lab](https://solimena.github.io/breathe-sense/) : sélectionner un scénario dans Replay, puis Run scenario. Données synthétiques uniquement, aucune mesure du corps. [Guide simulateur](../../simulation/VIRTUAL_LAB_GUIDE.md). [P1, P4]

## Pourquoi ces instructions ?

[Sources et justifications M1–M2, S1–S3, P1–P4](../USAGE_RATIONALE.md). [Placement et indications divergentes du fabricant](../../hardware/PLACEMENT_GUIDE.md).
