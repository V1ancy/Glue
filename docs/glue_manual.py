import os, sys
from manlib import Manual

m = Manual("Glue", "0.1.0",
           "Un « mauvais compresseur » inspiré de la Glue des pédales Chase Bliss Lost + Found et Bad Mood.",
           "VST3 (Windows, macOS), AU (macOS) et JSFX (REAPER).", accent="#d08a1e", header="#f7ecd9")

m.h1("1. À quoi sert Glue")
m.p("Glue n'est pas un compresseur transparent. C'est un compresseur de caractère, dans l'esprit du Shure Level-Loc : le "
    "son plonge à chaque attaque, puis remonte en respirant, avec une saturation asymétrique et une résolution qui baisse "
    "quand il tasse. On s'en sert pour écraser une batterie, donner du grain à une guitare ou une voix, ou faire pomper "
    "un bus de façon audible.")
m.p("Son cœur imite un condensateur qui se charge vite et se vide lentement, en dB par seconde. Il se vide encore plus "
    "lentement quand il sature, et selon ce qui a été joué dans les secondes précédentes : le comportement change avec le "
    "jeu, comme sur une pédale.")
m.note("Chase Bliss n'a pas publié l'algorithme de la Glue. Ce plugin est une reconstruction à l'oreille et à la mesure, "
       "calibrée sur des démonstrations des pédales, sans lien avec Chase Bliss.")

m.install("Glue", au=True, jsfx="Glue.jsfx",
          extra="La version JSFX et la version VST3 ont exactement le même son.")

m.h1("3. L'interface")
m.image(os.path.join(os.path.dirname(os.path.abspath(__file__)), "ui.png"), 1280, 560)
m.sm("Trois réglages de Mood : Clean, Found et Bad Mood. L'aspect de l'interface suit le Mood.")
m.p("Chaque potard porte son nom et, dessous, ce qu'il fait : GLUE (squash), GRIT (pre drive), MOOD (clean &gt; bad), SAG "
    "(collapse), TONE (darkness), PHYSICS (spring), MIX (blend), OUTPUT (level) et le petit SPREAD (L / R). La LED "
    "s'allume avec la réduction de gain. L'apparence de la façade change avec le Mood.")

m.h1("4. Mood : de Clean à Bad Mood")
m.p("<b>Mood</b> est le réglage central : il choisit le type de compresseur. Il va de <b>Clean</b> (0) à <b>Bad Mood</b> "
    "(100), en passant par <b>Found</b> (50, position par défaut).")
m.table([
    ["Mood", "Caractère"],
    ["Clean (0)", "Compresseur VCA propre, d'après la pédale Chase Bliss Clean. Pas de grain ni de crush."],
    ["Found (50)", "La Glue de la Lost + Found : tassement dense, saturation asymétrique, environ 10 bits."],
    ["Bad Mood (100)", "La version la plus destructrice : tassement caricatural qui suit l'enveloppe, son très graveleux."],
], [35, 135])
m.p("En Clean, Glue joue le rôle du réglage Dynamics de la pédale Clean : 1:1 à zéro, environ 2:1 vers 25, limiteur en "
    "feedback à 50, en feedforward à 75, puis inversion au-delà : les sons forts disparaissent et il ne reste que les "
    "queues (la pédale appelle cette zone « sag », sans rapport avec le bouton Sag du plugin). Entre Clean et Found, "
    "Mood fait un fondu entre les deux compresseurs.")

m.h1("5. Les réglages")
m.p("<b>Glue</b> règle le tassement. En Found et en Bad Mood, Glue à 50 (avec Grit à 0) correspond aux réglages mesurés sur "
    "les pédales ; en dessous, la saturation et la résolution propres au mode arrivent progressivement. Au-dessus de 50, le pompage devient plus profond et la compression dépasse l'infini vers 100, comme Pop "
    "d'Airwindows : les crêtes passent sous le niveau des sons faibles.")
m.p("<b>Grit</b> est une saturation placée avant le compresseur : ce qu'elle ajoute est ensuite tassé et pompe avec le "
    "reste, sans ajouter de souffle. En Clean, c'est une saturation douce et symétrique ; en Found et en Bad Mood, elle "
    "devient asymétrique et plus rugueuse, et rend le détecteur un peu plus nerveux. À 0 (par défaut), elle est coupée. "
    "En Bad Mood, le mode sature déjà beaucoup : Grit y change surtout la densité, peu le caractère.")
m.p("<b>Tone</b> règle le filtre passe-bas de sortie. En Found et Bad Mood, sa position centrale (environ 2 à 2,5 kHz) "
    "reproduit l'assombrissement mesuré sur les pédales ; en Clean, elle laisse passer tout le spectre ; vers 0, le son se ferme jusqu'à environ 800 Hz ; vers 100, il s'ouvre "
    "jusqu'à 18 kHz.")
m.p("<b>Physics</b> (repris de la pédale Clean) place un ressort sur l'enveloppe. À 0, le gain suit exactement sa cible ; "
    "plus haut, il la dépasse et oscille, jusqu'à un tremblement nerveux à 100. En Clean, il suit les attaques sans retard "
    "et ne rebondit qu'au relâchement, pour garder le punch du compresseur.")
m.p("<b>Sag</b> reprend le principe de PowerSag d'Airwindows : un réservoir, comme une alimentation de lampe, qui se "
    "remplit et se vide selon ce que l'on joue. Plein, il épaissit la forme d'onde ; quand on joue plus fort que la "
    "moyenne des dernières secondes, il se vide, affame la forme d'onde (le son s'amaigrit et crachote) et le volume "
    "s'effondre avant de revenir quand le réservoir se recharge. Le niveau moyen est compensé.")
m.p("<b>Spread</b> donne à chaque côté son propre détecteur, avec une attaque, un release et un ressort légèrement "
    "décalés : la gauche et la droite pompent un peu différemment, et l'image s'élargit. À 0, les deux côtés pompent "
    "ensemble.")
m.p("<b>Mix</b> mélange le signal traité avec le signal sec, pour une compression parallèle. <b>Output</b> règle le niveau "
    "de sortie, de −24 à +12 dB.")
m.note("Le volume est compensé automatiquement sur toute la course de Glue et de Mood : vous pouvez comparer les réglages "
       "sans être trompé par une différence de niveau. Un limiteur discret rattrape les crêtes en sortie, plus présent en "
       "Clean, comme le second étage de la pédale. Dans les silences, le gain arrête de remonter, pour ne pas faire monter "
       "le souffle.")

m.h1("6. Valeurs par défaut")
m.table([
    ["Réglage", "Plage", "Défaut"],
    ["Glue", "0 à 100", "50"],
    ["Grit", "0 à 100", "0"],
    ["Mood", "0 (Clean) à 100 (Bad Mood)", "50 (Found)"],
    ["Tone", "0 à 100", "50"],
    ["Physics", "0 à 100", "30"],
    ["Sag", "0 à 100", "0"],
    ["Spread", "0 à 100", "70"],
    ["Mix", "0 à 100 %", "100 %"],
    ["Output", "−24 à +12 dB", "0 dB"],
], [45, 80, 45])

m.h1("7. Méthodes de travail")
m.h2("Batterie écrasée")
m.p("Mood vers Found ou au-delà, Glue entre 60 et 80, Grit entre 30 et 50. Dosez ensuite avec Mix entre 30 et 60 % pour garder les "
    "attaques du signal sec sous le pompage.")
m.h2("Bus qui respire")
m.p("Mood vers 25, Glue autour de 40, Physics à 0 ou 10 pour un pompage régulier. Spread vers 70 pour élargir légèrement "
    "l'image.")
m.h2("Lo-fi franc")
m.p("Mood à 100, Grit au-dessus de 50, Tone vers 30. Ajoutez un peu de Sag pour que les passages forts s'effondrent.")

m.h1("8. Questions fréquentes")
m.p("<b>Le son est trop sombre ?</b> C'est voulu en Found et Bad Mood : montez Tone.")
m.p("<b>Le gain tremble ?</b> C'est Physics : baissez-le pour un gain qui suit l'enveloppe sans dépasser.")
m.p("<b>La compression ne s'entend pas assez en Clean ?</b> En Clean, Glue est un vrai compresseur VCA : montez-le au-delà "
    "de 50 pour passer en limiteur.")
m.space(16)
m.sm("Glue 0.1.0 — Dietcoke audio. Reconstruction indépendante, sans lien avec Chase Bliss. Sag d'après PowerSag d'Airwindows (licence MIT). Construit avec JUCE.")
m.build(sys.argv[1])
