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
