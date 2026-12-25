# Historique des modifications

[English version](CHANGELOG.md) · [README en français](README-FRENCH.md)

Historique de la prise en charge de la manette pour Death to Spies: Moment of Truth, impasses comprises.
Les entrées les plus récentes sont à la fin.

Tout le code, les analyses et les corrections sont faits par Claude (l'assistant IA d'Anthropic). Hiei- a eu
l'idée de départ, prend les décisions et se charge de tous les tests en jeu (manette Xbox One) ; les
« ça marche », « ne fait rien », etc. ci-dessous sont ses retours.

## 0. Point de départ

- Les deux premiers Death to Spies ne gèrent pas la manette. Le troisième, Alekhine's Gun, la gère.
- Cible : Moment of Truth seul, sans mod. MoTmod, qui apporte les missions du premier jeu dans celui-ci,
  viendra plus tard.
- Question : peut-on faire comme pour [DXController-Revision](https://github.com/davhuit/DXController-Revision),
  avec une DLL et sans toucher à l'exécutable ?

## 1. Étude de faisabilité

- `Truth.exe` est un programme 32 bits : moteur maison, DirectX 9, physique ODE, scripts Lua 5.0.
- Les archives `.vfs` ont été décodées (index des fichiers compressé en zlib, à la fin du fichier). `Scripts` et
  `UI` ont été déballés hors du dossier du jeu pour être lus.
- Le code de `Truth.exe` est chiffré sur le disque par la protection Steam. Seuls ses textes, ses imports et ses
  données ont été lus ; l'exécutable n'est ni déballé ni modifié.
- Les entrées passent par DirectInput 8, pour le clavier et la souris seulement. Aucune trace de manette.
- Les 38 affectations de touches sont enregistrées dans le profil (`settings.scg`).
- **Scripts Lua écartés** : aucune fonction trouvée pour lire une manette ou piloter la caméra, et les modifier
  entrerait en conflit avec MoTmod.
- Idée : le jeu importe directement `DINPUT8.dll`, donc Windows charge d'abord celle placée à côté de `Truth.exe`.

## 2. Preuve de concept `dinput8.dll` (v0.0.1)

Compilée depuis Linux avec MinGW-w64, SDL3 intégré : une seule DLL à installer.

- La DLL transmet tout au vrai DirectInput et ajoute la manette à ce que lit le jeu : boutons en touches et
  clics, croix en molette, stick droit en mouvements de souris.
- La lecture DirectInput de SDL est coupée, pour qu'elle ne repasse pas par cette DLL.
- Vérifiée d'abord avec un petit programme qui lit clavier et souris comme un jeu, et une manette simulée :
  touches, clics, molette et mouvements arrivent tous.
- Premier test en jeu : **le personnage se déplace, Start et A marchent dans les menus, et quelques boutons
  fonctionnent**.
- Le journal montre comment le jeu lit ses périphériques : événements en tampon (`GetDeviceData`, 64 au plus),
  avec la souris en mode exclusif.

**Faisabilité confirmée** : la manette marche avec le `Truth.exe` d'origine, une DLL et un fichier ini.

## 3. Dépôt et attribution des boutons

- Dépôt `DtS-MoT-Controller` créé (GPLv3, comme DXController-Revision).
- Les boutons de la preuve de concept sont provisoires. Les prochains suivront Alekhine's Gun, la référence la
  plus proche, plutôt que Deus Ex.

## 4. Boutons basés sur Alekhine's Gun (v0.0.2)

- Source : l'écran « Manette Xbox » d'Alekhine's Gun (v1.02). Repris tels quels : LT / RT, s'accroupir au clic
  gauche, siffler au clic droit, Back pour la carte, les armes sur la croix, recharger en maintenant X.
- Changés : Y ouvre le menu Actions, que ce jeu oblige à maintenir ; RB (Instinct là-bas) affiche la
  mini-carte ; LB ouvrira une roue d'armes, et sert pour l'instant de touche de combinaison.
- **Touches lues dans le profil** : l'ordre des 38 touches de `settings.scg` a été vérifié avec des photos de
  l'écran « Keyboard Configuration » du jeu. Le mod suit les touches du joueur, même changées en cours de partie.
- La version française appelle « Ramper » à la fois Crouch et Crawl ; l'anglaise a permis de les distinguer.
- La preuve de concept inversait les deux touches de carte : Map est sur Tab, Mini/Full Map sur l'autre.
- Appuis courts et longs. Un bouton garde l'action choisie au moment de l'appui : relâcher LB ou LT en premier
  ne laisse aucune touche bloquée.
- Vitesse de caméra 900, « un peu rapide », baissée à 650.
- Vérifié avec une manette simulée qui parcourt les combinaisons, puis en mission : déplacements, postures, se
  pencher, siffler, briefing, armes, viser et tirer, menu Actions, inventaire, tout marche.
- Constats pour la prochaine version :
  - A ne valide plus dans les menus (RT clique) ; il devrait cliquer, et B revenir en arrière.
  - A maintenu fait marcher : le jeu court par défaut et Maj ralentit. L'inclinaison du stick choisira entre
    les deux à la place.
  - La caméra est encore un peu rapide à 650.
  - Le raccourci de l'inventaire (LB + croix droite) marche mais n'est pas pratique.
- Les captures Steam avec F12 ne marchent pas dans ce jeu. C'est pareil sans la DLL, donc le mod n'y est pour rien.

## Manques connus

- Les boutons de mini-carte et de carte semblent faire la même chose ; à revérifier dans une mission suivante.
- « Break » (LB + RB) et les fusils à lunette ne sont pas encore vérifiés.
- Menus, inventaire et carte sans vraie navigation à la manette ; pas encore de roue d'armes.
- Pas testés : MoTmod, son Addon, la version GOG, les autres manettes.
