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

## Manques connus

- Caméra au stick droit : vitesse pas encore confirmée en jeu.
- Certains boutons ne font encore rien ; la touche exacte de chaque action reste à vérifier.
- Touches fixes : la DLL ne lit pas encore les affectations du joueur.
- Menus, inventaire et carte sans vraie navigation à la manette ; pas encore de roue d'armes.
- Pas testés : MoTmod, son Addon, la version GOG, les autres manettes.
