# DtS-MoT-Controller
Prise en charge de la manette pour Death to Spies: Moment of Truth (PC).

[English version](README.md) · [Historique](CHANGELOG-FRENCH.md)

**État : 0.0.1, preuve de concept.** Les déplacements, les menus et plusieurs boutons marchent en jeu.
L'attribution des boutons est provisoire et va changer.

**Testé sur :** la version Steam, sans mod, avec une manette Xbox One.
MoTmod, son Addon et la version GOG n'ont pas encore été testés.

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

## Commandes provisoires

Elles envoient les touches du profil utilisé pour les tests. Si vous avez changé vos touches,
certains boutons ne correspondront pas.

| Manette | Envoie | Action |
|---|---|---|
| Stick gauche / clic | Z Q S D / Verr. Maj | Se déplacer / courir ou marcher |
| Stick droit / clic | Souris / B | Caméra / jumelles |
| RT / LT | Clic gauche / droit | Attaquer / viser |
| A | Espace | Sauter, grimper ; valider dans les menus |
| B / X | C / R | S'accroupir / recharger |
| Y (maintenu) | E | Menu Actions, choix avec croix haut / bas, relâcher pour valider |
| LB / RB | F / V | Postures (à confirmer) |
| Croix haut / bas | Molette | Posture, zoom, menu Actions |
| Croix gauche / droite | Tab / I | Mini-carte / inventaire |
| Start / Back | Échap / M (position QWERTY, « , » en AZERTY) | Menu / carte |

## Réglages

`dtspad.ini` : vitesse et courbe de la caméra, zone morte des sticks, inversion verticale.
`dtspad.log` est réécrit à chaque lancement. Il ne contient que des informations techniques, pas ce que vous tapez.

## Compilation

`Source/build.sh` (Linux, MinGW-w64) télécharge SDL3 et compile la DLL.

## Licence

[GPLv3](LICENSE). SDL3, intégré à la DLL, est sous licence zlib.
