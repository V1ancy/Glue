# DVIANCE Glue

Un « mauvais compresseur » inspiré de la Glue des pédales Chase Bliss Lost + Found et Bad Mood. Ce n'est pas un compresseur transparent : le détecteur est en feedback et suit en partie la forme d'onde, le drive augmente quand le signal est tassé, et la résolution baisse avec la réduction de gain. Le son se tasse de façon graveleuse en suivant son enveloppe.

Le réglage Mood va de Found (0, la Glue de la Lost + Found, tassement lent et dense, grain venant d'une saturation asymétrique et d'environ 10 bits) à Bad Mood (100, attaque quasi instantanée, détecteur qui suit la forme d'onde, crush qui respire). Glue et Grit à 50 correspondent aux réglages mesurés sur les pédales ; au-delà, le plugin extrapole. Tone règle le passe-bas de sortie, dont la position centrale (~2,5 kHz) reproduit l'assombrissement mesuré.

## Installation (REAPER)

Copier `DVIANCE_Glue.jsfx` dans le dossier `Effects` de REAPER (Options > Show REAPER resource path), puis rafraîchir la liste des FX.

## Calibrage

Les constantes viennent d'une optimisation (`research/fit.py`) : une loop sèche extraite des vidéos de démonstration de chaque pédale est traitée par le modèle, et ses mesures (facteur de crête, écart dynamique, scintillement de l'enveloppe, remplissage entre harmoniques, pente spectrale) sont rapprochées de celles du passage avec la Glue. Les extraits audio ne sont pas inclus. Chase Bliss n'a pas publié l'algorithme : il s'agit d'une reconstruction à l'oreille et à la mesure, sans lien avec Chase Bliss.

## Feuille de route

Port en VST3 (JUCE), build via GitHub Actions.
