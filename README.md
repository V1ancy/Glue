# Glue

Un « mauvais compresseur » inspiré de la Glue des pédales Chase Bliss Lost + Found et Bad Mood, dans l'esprit du Shure Level-Loc. Le cœur est un condensateur qui se charge vite et se vide lentement, en dB par seconde ; il se vide encore plus lentement quand il sature et selon ce qui a été joué dans les secondes précédentes. Le son plonge à chaque attaque puis remonte en respirant, avec une saturation asymétrique et une résolution qui baisse quand ça tasse.

Le réglage Mood va de Clean (0) à Bad Mood (100), en passant par Found (50, la position par défaut). Clean reprend le comportement du compresseur VCA de la Chase Bliss Clean : Glue y joue le rôle de Dynamics, 1:1 à zéro, environ 2:1 vers 25, limiteur feedback à 50, feedforward à 75, puis inversion (les sons forts disparaissent, il ne reste que les queues ; la pédale appelle cette zone « sag », sans rapport avec le bouton Sag) ; aucun grain ni crush. Entre Clean et Found, Mood fait un fondu entre deux compresseurs séparés. Found est la Glue de la Lost + Found (tassement dense, saturation asymétrique, environ 10 bits). Bad Mood est la plus destructrice. En Found et Bad Mood, Glue à 50 avec Grit à 0 correspond aux réglages mesurés sur les pédales ; sous 50, la saturation et la résolution propres au mode arrivent progressivement ; au-delà, le plugin extrapole. Tone règle le passe-bas de sortie, dont la position centrale (~2,5 kHz) reproduit l'assombrissement mesuré.

![Interface : Found, intermédiaire, Bad Mood](docs/ui.png)

## Télécharger

Dernière version vérifiée (liens fixes) : [Glue Windows](https://github.com/V1ancy/Glue/releases/latest/download/Glue-Windows.zip), [Glue Mac](https://github.com/V1ancy/Glue/releases/latest/download/Glue-Mac.zip), [manuel](https://github.com/V1ancy/Glue/releases/latest/download/Glue_Manuel.pdf).

## Installation

Le VST3 (et l'AU sur macOS) est compilé automatiquement par GitHub Actions à chaque push : onglet Actions, dernier build, puis télécharger le zip de ta plateforme dans les artefacts. Avec un tag `v*`, les zips sont aussi publiés dans les Releases. Copier `Glue.vst3` dans `C:\Program Files\Common Files\VST3` (Windows) ou `~/Library/Audio/Plug-Ins/VST3` (macOS). Sur macOS, le plugin n'est pas signé : il peut falloir lancer `xattr -dr com.apple.quarantine "Glue.vst3"`.

Pour la version JSFX, copier `Glue.jsfx` dans le dossier `Effects` de REAPER (Options > Show REAPER resource path), puis rafraîchir la liste des FX. Les deux versions ont exactement le même son.

## Compiler soi-même

`cmake -S . -B build && cmake --build build --config Release --target Glue_VST3` (JUCE 8 est téléchargé automatiquement). `tests/dsp_test.cpp` traite un fichier brut pour comparer le moteur C++ à la simulation `research/sim.py`.

## Réglages

Glue règle le tassement, Grit une saturation placée avant le compresseur (douce et symétrique en Clean, asymétrique en Found et Bad Mood, à 0 par défaut), Mood passe de Clean à Bad Mood, Tone le passe-bas de sortie, Mix le mélange avec le signal sec, Output le niveau. Physics (idée reprise de la Chase Bliss Clean) place un ressort sur l'enveloppe : à 0 le gain suit exactement, plus haut il dépasse sa cible et oscille, jusqu'à un tremblement nerveux à 100. Sag reprend le principe de PowerSag d'Airwindows (licence MIT) : un réservoir sur fenêtre glissante, plein il épaissit la forme d'onde, vidé par un jeu plus fort que la moyenne il l'affame et le volume s'effondre avant de revenir. Spread (petit bouton, 70 par défaut) donne à chaque côté son propre détecteur, avec une attaque, un release et un ressort légèrement décalés : la gauche et la droite pompent un peu différemment et l'image s'élargit. Un limiteur discret en sortie rattrape les crêtes (plus présent en Clean, comme le second étage de la pédale). Dans les silences, le gain arrête de remonter, pour ne pas faire monter le souffle. La LED s'allume avec la réduction de gain. Au-dessus de Glue 50, le pompage devient plus profond, la compression dépasse l'infini vers Glue 100 (comme Pop d'Airwindows). Le volume est compensé automatiquement sur toute la course.

## Calibrage

Les constantes viennent d'une optimisation (`research/fit3.py`, modèle `research/pump_model.py`) : une loop sèche extraite des vidéos de démonstration de chaque pédale est traitée par le modèle, et ses mesures (facteur de crête, écart dynamique, scintillement de l'enveloppe, remplissage entre harmoniques, pente spectrale, et respiration lente du niveau entre 0,3 et 4 Hz) sont rapprochées de celles du passage avec la Glue. Les extraits audio ne sont pas inclus. Chase Bliss n'a pas publié l'algorithme : il s'agit d'une reconstruction à l'oreille et à la mesure, sans lien avec Chase Bliss.

