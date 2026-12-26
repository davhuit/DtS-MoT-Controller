# DtS-MoT-Controller
Prise en charge de la manette pour Death to Spies: Moment of Truth (PC).

[English version](README.md) · [Historique](CHANGELOG-FRENCH.md)

**État : 0.0.14, version de travail.** Les menus et les missions se jouent à la manette, sans souris ni clavier, avec une
roue pour les armes et les objets, un menu de réglages et un clavier virtuel.

![Roue d'armes et d'objets](docs/screenshots/wheel-inventory.jpg)

**Testé sur :** les versions Steam et GOG, sans mod, avec une manette Xbox One. Les autres manettes
connues de SDL3 (PlayStation, Switch Pro...) devraient marcher, avec les noms de boutons Xbox à l'écran. Il marche
aussi avec MoTmod 1.11 et l'Addon v15.0 de Liz Shaw (juste un essai rapide pour l'instant).

## Crédits

- Le code est écrit par Claude (l'assistant IA d'Anthropic). Hiei- a eu l'idée, décide de la
  direction et fait les tests en jeu.
- [SDL3](https://github.com/libsdl-org/SDL) lit la manette (intégré à la DLL).

## Fonctionnement

Le jeu lit le clavier et la souris avec DirectInput 8. Ce mod est une `dinput8.dll` placée à côté
de `Truth.exe` : elle transmet tout au vrai DirectInput et ajoute la manette sous forme de touches
et de mouvements de souris. Aucun fichier du jeu n'est modifié, et clavier et souris marchent toujours.

## Installation

1. Copier `dinput8.dll` et `dtspad.ini` du dossier [Install](Install) à côté de `Truth.exe`.
2. Dans Steam, désactiver Steam Input pour le jeu (Propriétés > Manette).
3. Brancher la manette et lancer le jeu.

Pour désinstaller, supprimer `dinput8.dll`, `dtspad.ini` et `dtspad.log`.

## Commandes

Basées sur Alekhine's Gun, le troisième jeu de la série. Le mod lit vos propres touches dans le profil le
plus récent, donc il suit vos changements.

**En jeu**

| Manette | Appui court | Appui long |
|---|---|---|
| Stick gauche | Se déplacer : marcher si peu incliné, courir à fond | |
| Stick droit | Caméra | |
| RT / LT | Tirer / viser | |
| A | Sauter, grimper | |
| B | Furtif | Ramper |
| X | Ranger l'arme | Recharger |
| Y (maintenu) | | Menu Actions : croix haut / bas, puis relâcher |
| Clic stick gauche / droit | S'accroupir / siffler | |
| LB | Inventaire | Roue : choisir au stick droit, relâcher LB pour sélectionner |
| RB | Taille de la carte : petite (en bas à droite) / grande (au centre) | |
| Back | Afficher / masquer la carte | Briefing |
| Start | Menu | |
| Croix haut / bas | Pistolet / mitraillette | |
| Croix gauche / droite | Garrot, chloroforme / couteau | |
| LT + croix gauche / droite | Se pencher | |
| LT + croix haut / bas | Molette | |

La roue affiche le nom et les balles de vos armes (chargeur / réserve) et la quantité des objets. Ce que vous ne portez
pas est grisé.

**Lunette de sniper**

| Manette | Action |
|---|---|
| LT | Appuyer pour regarder dans la lunette, réappuyer pour en sortir |
| Croix haut / bas | Zoom x3 / x4,5 / x9, si activé dans Gameplay assists |
| RB, maintenu | Retenir sa respiration : la lunette est stable 3 secondes, le temps que la jauge se vide |
| RT | Tirer |

**En voiture**

| Manette | Action |
|---|---|
| RT | Accélérer (le premier appui démarre le moteur) |
| LT | Freiner, puis reculer une fois à l'arrêt |
| Stick gauche | Tourner |
| Y | Couper le moteur, puis sortir |
| RB | Klaxon |
| Clic stick droit | Taille de la carte |

**Dans les menus**

| Manette | Action |
|---|---|
| Croix ou stick gauche | Passer d'un bouton, d'une ligne ou d'un réglage à l'autre ; gauche / droite change un curseur |
| Stick droit | Curseur de la souris |
| A | Valider. Dans les listes : va sur START (missions), charge ou sauvegarde (parties) |
| RT / X | Clic / double-clic (déplace un objet dans l'inventaire) |
| B | Retour, fermer l'inventaire |
| Start | Avant une mission : écran suivant (mission, difficulté, briefing, équipement). Pendant une mission : ferme le menu |
| Y | Sur un nom à taper : clavier virtuel. Referme aussi l'inventaire |
| LB / RB | Molette, pour les listes |

Les sauvegardes prennent le nom de la mission : A suffit. Clavier virtuel : A taper, X effacer, Y minuscules, Start valider,
B fermer.

Raccourcis avec LB maintenu, sans passer par la roue : A (maintenu) trousse de soins, B jumelles, X grenades, Y mines / dynamite,
croix haut lancer, bas jeter l'arme, gauche poser la dynamite, droite inventaire.
Après lancer ou grenades, la croix haut / bas choisit l'objet, RT le lance, LT annule.

## Conseils

- **Couleurs bizarres, ombres en aplats, ciel rose ?** C'est un bug du jeu, pas du mod : désactiver
  Options > Rendering Options > Depth of Field ([avant / après](CHANGELOG-FRENCH.md#6-la-roue-v004)).
- **Captures d'écran** : le F12 de Steam ne marche pas dans ce jeu, donc le mod les fait lui-même. F12 enregistre un
  PNG dans le dossier `Screenshots`, à côté de `Truth.exe`, avec un déclic et un court message.

## Réglages

Options > Controls > CONTROLLER, depuis le menu principal ou le menu pause :

![CONTROLLER dans le menu Controls](docs/screenshots/controls-menu.jpg)

![Menu Controller](docs/screenshots/controller-menu-paper.jpg)

Zones mortes, seuil marche / course, courbe du stick droit, sensibilité de la caméra (X et Y), inversion de l'axe Y,
vitesse du curseur dans les menus et durée d'un appui long. La sensibilité de la souris du jeu
s'applique aussi au stick droit. Les changements s'appliquent tout de suite et sont
enregistrés dans `dtspad.ini`.

**Gameplay assists**, plus bas, regroupe les changements apportés au jeu lui-même. Les deux sont désactivés par
défaut :

- *Sniper zoom levels* : x3, x4,5 et x9 au lieu de x9 seulement. La lunette s'ouvre sur x3.
- *Hold LT to use the scope* : tenir LT pour rester dans la lunette, le relâcher pour en sortir.

**Cheats** (triches), sur la dernière ligne, pour tester ou s'amuser. Tout est désactivé à chaque lancement du jeu :

![Page Cheats](docs/screenshots/cheats-page.jpg)

- Oui / non : invincible, invisible, silencieux, IA désactivée, déguisement parfait, munitions infinies,
  souffle infini, lunette stable, pas de limite de poids, tous les véhicules utilisables, pas de champ de mines (Lightning), interface cachée.
- Actions, faites au retour dans le jeu : soigner, recevoir un objet (LB / RB pour choisir), aller au véhicule suivant, retenir un
  endroit et y revenir, débloquer toutes les missions, réussir la mission. Les deux dernières demandent un second appui ; les
  missions débloquées peuvent le rester dans le profil.

`dtspad.log` est réécrit à chaque lancement. Il ne contient que des informations techniques, pas ce que vous tapez.

## Compilation

`Source/build.sh` (Linux, MinGW-w64) télécharge SDL3 et compile la DLL.

## Licence

[GPLv3](LICENSE). SDL3, intégré à la DLL, est sous licence zlib.
