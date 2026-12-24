# Suivi Codex — WindTrail

## État au 24 décembre 2026

La branche `feature/plasma-smooth-trail` part de `4433b35` sur le fork
`SarbaLabs/windtrail`. La première série est à examiner en PR vers `main`.
La fusion et la publication d’une version restent en attente.

- Le panneau suit la langue de Plasma via KI18n. Il fournit le français et
  le portugais du Brésil avec repli en anglais. Le choix de surbrillance suit
  la palette et conserve la dernière couleur fixe.
- La trajectoire est lissée selon la distance. La tête est ronde et les trois
  couches s’affinent progressivement jusqu’à une pointe transparente.
- Le dessin regroupe les segments et limite les zones repeintes. Le script
  de désinstallation conserve les préférences, sauf avec `--purge-settings`.
- Deux revues de Claude Code ont guidé les choix. Voir [CLAUDE.md](CLAUDE.md).

## Vérifications

- Compilation Release sur CachyOS, KWin 6.8.4, Qt 6.12.1, KF 6.33.
  Conserver la détection explicite de Qt 6, les deux signatures de paintScreen
  et la synchronisation de KConfig lors des modifications suivantes.
- Les sept entrées CTest passent, dont six tests WindTrail et celui d’ECM.
  La procédure est dans [TESTING.md](TESTING.md). Le rendu a aussi été vérifié
  avec Mesa sur Intel UHD 630 et avec llvmpipe. Le test de suppression utilise
  un dossier isolé et simule la commande privilégiée.
- Sur Plasma Wayland, les deux modules ont été installés et chargés.
  Sélection de la surbrillance et lissage 4 appliqués dans le panneau français.
  Virage à 90°, effacement à l’arrêt, suspension et reprise en plein écran
  observés sur un écran 1920 × 1080. Capture dans `media/windtrail-plasma.png`.

## À la reprise

Vérifier le statut de la PR et les retours sur le comportement de la souris.
KWin 6.7, le HDR, le verrouillage et plusieurs écrans physiques à échelles
différentes restent à essayer. Les tests de surface repeinte ne mesurent
ni la fréquence d’affichage ni la consommation du GPU.

## Correctif de la PR #1 après essai

Le lissage maximal faisait pivoter toute la queue sur les mouvements circulaires
lents. Le moteur fige maintenant les positions à leur première présentation.
À la reprise, conserver cette propriété pour les points survivants, y compris
après un changement de direction, une courte pause ou l’expiration de la queue.

Les tests de cercle utilisent les cinq niveaux, un rayon de 50 pixels et des
entrées simulées à 60 et 480 Hz. Le test de durée couvre un écran à 240 Hz.
La correction est installée et a été contrôlée sur le bureau au niveau 4
sans fermer la session. La comparaison vidéo locale repose sur des positions
estimées à partir de la capture. Ne pas publier les fichiers de capture privés.

## Stabilisation au pointeur sur la PR #1

La correction de stabilité laissait passer les tremblements de la main.
Le filtre travaille maintenant à chaque déplacement accepté, avant le dessin.
Il corrige les écarts transversaux au niveau de la tête, jusqu’à 4 pixels
logiques au niveau 4. Conserver les positions brutes pour mesurer la vitesse
et la direction. La partie déjà dessinée reste fixe.

Sur le test horizontal à 600 px/s avec une oscillation de ±3 px à 10 Hz,
l’écart quadratique moyen au niveau 4 passe de 2,559 px sur `236e0c1` à
0,644 px, démarrage inclus. Les tests couvrent aussi un geste plus lent
à 4 Hz, les diagonales, les virages légers et les demi-tours. Le filtre est
installé et vérifié sur Plasma Wayland. La comparaison locale dans
`dist/WindTrail-lissage.mp4` utilise des mouvements simulés.
