# DVIANCE Glue

Un « mauvais compresseur » inspiré de la Glue des pédales Chase Bliss Lost + Found et Bad Mood, dans l'esprit du Shure Level-Loc. Le cœur est un condensateur qui se charge vite et se vide lentement, en dB par seconde ; il se vide encore plus lentement quand il sature et selon ce qui a été joué dans les secondes précédentes. Le son plonge à chaque attaque puis remonte en respirant, avec une saturation asymétrique et une résolution qui baisse quand ça tasse.

Le réglage Mood va de Found (0, la Glue de la Lost + Found, tassement lent et dense, grain venant d'une saturation asymétrique et d'environ 10 bits) à Bad Mood (100, attaque quasi instantanée, détecteur qui suit la forme d'onde, crush qui respire). Glue et Grit à 50 correspondent aux réglages mesurés sur les pédales ; au-delà, le plugin extrapole. Tone règle le passe-bas de sortie, dont la position centrale (~2,5 kHz) reproduit l'assombrissement mesuré.

![Interface : Found, intermédiaire, Bad Mood](docs/ui.png)

## Installation

Le VST3 (et l'AU sur macOS) est compilé automatiquement par GitHub Actions à chaque push : onglet Actions, dernier build, puis télécharger le zip de ta plateforme dans les artefacts. Avec un tag `v*`, les zips sont aussi publiés dans les Releases. Copier `DVIANCE Glue.vst3` dans `C:\Program Files\Common Files\VST3` (Windows) ou `~/Library/Audio/Plug-Ins/VST3` (macOS). Sur macOS, le plugin n'est pas signé : il peut falloir lancer `xattr -dr com.apple.quarantine "DVIANCE Glue.vst3"`.

Pour la version JSFX, copier `DVIANCE_Glue.jsfx` dans le dossier `Effects` de REAPER (Options > Show REAPER resource path), puis rafraîchir la liste des FX. Les deux versions ont exactement le même son.

## Compiler soi-même

`cmake -S . -B build && cmake --build build --config Release --target DVIANCE_Glue_VST3` (JUCE 8 est téléchargé automatiquement). `tests/dsp_test.cpp` traite un fichier brut pour comparer le moteur C++ à la simulation `research/sim.py`.

## Réglages

Glue règle le tassement, Grit le grain (ondulation du détecteur, asymétrie, résolution), Mood passe de Found à Bad Mood, Tone le passe-bas de sortie, Mix le mélange avec le signal sec, Output le niveau. Physics (idée reprise de la Chase Bliss Clean) place un ressort sur l'enveloppe : à 0 le gain suit exactement, plus haut il dépasse sa cible et oscille, jusqu'à un tremblement nerveux à 100. Sag fait s'effondrer le son quand on joue plus fort que la moyenne des dernières secondes, comme un tube saturé, et fait crachoter les fins de notes. La LED s'allume avec la réduction de gain. Au-dessus de Glue 50, le pompage devient plus profond, la compression dépasse l'infini vers Glue 100 (comme Pop d'Airwindows). Le volume est compensé automatiquement sur toute la course.

## Calibrage

Les constantes viennent d'une optimisation (`research/fit3.py`, modèle `research/pump_model.py`) : une loop sèche extraite des vidéos de démonstration de chaque pédale est traitée par le modèle, et ses mesures (facteur de crête, écart dynamique, scintillement de l'enveloppe, remplissage entre harmoniques, pente spectrale, et respiration lente du niveau entre 0,3 et 4 Hz) sont rapprochées de celles du passage avec la Glue. Les extraits audio ne sont pas inclus. Chase Bliss n'a pas publié l'algorithme : il s'agit d'une reconstruction à l'oreille et à la mesure, sans lien avec Chase Bliss.

