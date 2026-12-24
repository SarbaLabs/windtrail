# Suivi Claude Code — WindTrail

## Première revue

Sur la base `4433b35`, Claude Code a lu les deux modules, CMake, les scripts
et le test de chargement. Les quadrilatères indépendants laissaient des angles
disjoints. Les variations de largeur, les huit niveaux d’opacité, les durées
de vie différentes et la perte de petits déplacements aggravaient le défaut.

La solution retenue combine des segments à bouts ronds dans une texture
avec GL_MAX puis utilise KWin pour la composition. La distance parcourue
détermine le lissage, la largeur et la transparence de la pointe.

## Deuxième revue et suites

- Le mouvement lent pouvait prolonger indéfiniment la traînée. Un seuil
  d’arrêt inférieur au seuil de départ permet désormais de terminer le trait.
- Les grandes diagonales invalidaient un rectangle trop large. La zone
  demandée est maintenant découpée par groupes de points. Un test sur une
  diagonale 3840 × 2160 à épaisseur 1 mesure 8,41 % de la surface de sortie
  pour une trajectoire fixe. Ce chiffre ne mesure pas le temps GPU.
- Les petits déplacements sont cumulés. Le démarrage utilise deux positions
  horodatées. Les échantillons intermédiaires sont limités en temps,
  distance et nombre. Les mouvements ignorés ne demandent aucun nouveau rendu.
- L’effet restaure les paramètres de mélange et de découpage. Le test EGL
  vérifie aussi la continuité aux limites de texture et les demi-tours.

## Reprise

Lire [AGENTS.md](AGENTS.md) pour l’état de la VM et [TESTING.md](TESTING.md)
pour reproduire les tests. À surveiller à forte épaisseur et à haute densité
de pixels, le surdessin des segments et le coût des grandes diagonales.
Comparer des mesures de temps GPU avant toute nouvelle optimisation.

## Revue du correctif de stabilité

La réflexion aux extrémités d’une fenêtre plus large que le geste pouvait
réduire un arc à sa corde. Le moteur limite désormais le lissage aux points
qui n’ont pas encore été affichés et prolonge la tangente au raccord.
La seconde lecture a relevé la perte des points lors d’une reprise après
ralentissement et une durée tronquée à 240 Hz. Les deux scénarios ont été
ajoutés à `tests/trail.cpp`. La reprise préserve les points encore visibles,
les lignes droites évitent les subdivisions inutiles et la limite de sécurité
inclut maintenant les positions interpolées.

## Revue du lissage au pointeur

Claude Code a relevé la limite de 0,9 pixel et la désactivation du filtre
à partir de 32 pixels par image. Le moteur estime désormais la direction
du mouvement par régression pondérée sur les positions brutes. Les moyennes
et la covariance suffisent, sans conserver une seconde liste de positions.
La correction diminue dans les virages.

Après relecture, les mesures incluent le démarrage du geste et une oscillation
à 4 Hz. Les tests vérifient aussi la reprise de la direction après des virages
de 5°, 15°, 30°, 90° et 180°. Surveiller la transition entre les petits
tremblements et un virage volontaire. Un écart lent peut être interprété
comme un virage et le filtre le laisse alors passer en partie.
