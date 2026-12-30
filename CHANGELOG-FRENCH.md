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

## 5. Les menus (v0.0.3)

- But : d'autres boutons dans les menus qu'en jeu, donc la DLL doit savoir quand un menu est ouvert. Le code du jeu
  n'est pas lisible sur le disque, mais son curseur est une image à part (`ui\cursor.dds`). La DLL la reconnaît
  quand le jeu la charge, puis surveille quand elle est dessinée : curseur à l'écran = menu ouvert.
- **Premier essai** : image reconnue, mais aucun menu détecté : « les menus ça passe pas, avant la mission ou
  pendant ».
- **Deuxième essai** (mauvaise piste) : j'ai supposé que le curseur était confié à la carte graphique. Toujours rien,
  mais cette version notait ce que fait le jeu chaque seconde : 108 images vues la première seconde, puis aucune.
- **Vraie cause** : DirectX remet ses propres fonctions en place peu après le lancement, ce qui supprimait la
  surveillance. La DLL vérifie maintenant à chaque image et se rebranche. Menus détectés. La panne a été reproduite
  dans le programme de test.
- Les deux sticks déplaçaient d'abord le curseur. Hiei- a remarqué que les flèches haut / bas du clavier marchent dans
  les menus : la croix et le stick gauche envoient donc les flèches, A envoie Entrée (un clic si le curseur a servi en
  dernier), B Échap.
- Marcher ou courir dépend maintenant du stick gauche ; A saute tout de suite ; LB court ouvre l'inventaire ;
  caméra à 500.
- Le lancer était inutilisable en 0.0.2 : le jeu ouvre une liste à faire défiler à la molette. La croix la fait
  maintenant défiler après LB + haut ou les grenades, jusqu'à RT ou LT.
- Un clic qui ferme un menu ne déclenche pas de tir au retour en jeu.
- En jeu : menus à la croix avec A et B, déplacements, Start et retour, inventaire et jumelles, tout marche.

## 6. La roue (v0.0.4)

- LB maintenu ouvre la roue, le stick droit choisit, relâcher LB sélectionne. Dix cases ; la caméra ne bouge pas
  pendant le choix, le personnage peut continuer à marcher. Les raccourcis avec LB marchent toujours et ferment la roue.
- La DLL la dessine par-dessus le jeu juste avant l'affichage de chaque image, puis remet tous les réglages DirectX
  qu'elle a changés. En jeu : « SMG » choisi, la Sten sort, et l'image est intacte une fois la roue fermée.

  ![Roue avec la mitraillette choisie](docs/screenshots/wheel.jpg)

- Le lancer marche depuis la roue : « Throw object », choix à la croix, puis RT.
- **Captures d'écran** : le F12 de Steam ne fait rien dans ce jeu, un problème connu signalé par d'autres joueurs. Comme
  la DLL dessine déjà dans le jeu, elle enregistre maintenant les captures elle-même (F12, dossier `Screenshots`).
- **Ciel rose et ombres en aplats** : vus sur les premières captures, et d'abord soupçonnés de venir de la roue. C'est
  l'option Depth of Field du jeu ; Hiei- a trouvé la solution sur les forums : la désactiver.

  | Depth of Field activé | Depth of Field désactivé |
  |---|---|
  | ![Activé](docs/screenshots/depth-of-field-on.jpg) | ![Désactivé](docs/screenshots/depth-of-field-off.jpg) |

## 7. Le menu Controller (v0.0.5)

- Sur le modèle de l'écran Controller de DXController-Revision : zones mortes, courbe du stick droit avec son graphique,
  sensibilité, axe Y. Propres à ce jeu : seuil marche / course (il n'y a pas d'allure entre les deux), vitesse du
  curseur dans les menus, appui long. Deux points montrent la position des sticks en direct.

  ![Menu Controller](docs/screenshots/controller-menu.jpg)

- S'ouvre en cliquant sur le stick droit dans n'importe quel menu, avec un rappel en bas à droite. Le jeu ne reçoit rien
  de la manette tant qu'il est ouvert. Une vraie ligne dans le menu Controls du jeu serait plus visible ; à étudier.
- En jeu : la sensibilité change tout de suite (« 1000 rend la caméra folle »).
- Corrigé : F12 fermait le menu. L'enregistrement de l'image figeait le jeu 0,7 s, pendant lesquelles le curseur n'était
  plus dessiné, donc le menu semblait fermé.

## 8. Une vraie ligne CONTROLLER et des menus sans souris (v0.0.6 et v0.0.7)

- **Version GOG** : le `Truth.exe` de Steam est chiffré sur le disque, pas celui de GOG. Même compilation (24 janvier
  2009) et mêmes adresses : le code du jeu est donc lisible maintenant. La DLL vérifie le code en mémoire avant
  d'utiliser une adresse, et ne touche à rien s'il diffère. Aucun fichier n'est modifié sur le disque.
- **CONTROLLER** est maintenant une ligne du menu Controls du jeu, au menu principal et en pause. Le clic du stick droit
  ne l'ouvre plus.

  ![CONTROLLER dans le menu Controls](docs/screenshots/controls-menu.jpg)

- **Premier essai** : la ligne était là, mais le menu Controller se fermait dès l'ouverture. Son dessin figeait le jeu
  assez longtemps pour que le menu semble fermé. Les menus sont maintenant détectés en comptant les images et non le
  temps, et le dessin est plus rapide.
- **Menus sans souris** : missions, sauvegardes, options, briefing, équipement et inventaire ne réagissent qu'à la
  souris. La DLL lit maintenant les boutons, listes et curseurs de la fenêtre ouverte et place le pointeur sur le
  suivant. Les listes défilent toutes seules, et chaque fenêtre retient le dernier choix.

  ![Choix d'une mission à la croix](docs/screenshots/mission-select.jpg)

- En jeu : menus, options et inventaire marchent tous à la croix.
- Corrigé : « des fois ça déplace un peu vite ». L'horloge de Windows n'avance que toutes les 16 ms, donc un appui
  pouvait être envoyé deux fois. Un appui = toujours un cran, et rester appuyé défile moins vite.
- Vitesse de caméra par défaut : 350 / 350 au lieu de 500 / 500.

## 9. Noms de sauvegarde et de profil sans clavier (v0.0.8)

- Donner un nom à une sauvegarde ou à un profil était le dernier endroit où il fallait un vrai clavier.
- **Sauvegardes** : un nom est déjà rempli, A suffit. La première version utilisait la date et l'heure, mais le jeu les
  affiche déjà dans sa liste. C'est maintenant le titre de la mission, avec un numéro si ce nom est pris : « Lightning »,
  « Lightning 2 ».
- Hiei- a demandé la date et l'heure sous le nom, pour que le joueur ne croie pas que toutes ses sauvegardes se
  ressembleront. Elles sont seulement affichées, pas dans le nom.

  ![Nom de sauvegarde déjà rempli](docs/screenshots/save-name.jpg)

- **Profils** : un clavier virtuel s'ouvre tout seul, avec les mêmes rangées et les mêmes boutons que dans
  DXController-Revision. Pour une sauvegarde, Y l'ouvre pour changer le nom.

  ![Clavier virtuel](docs/screenshots/on-screen-keyboard.jpg)

- En jeu : profil créé, parties sauvegardées et listées sous le bon nom de mission.

## 10. Les couleurs du jeu et ce que l'on porte (v0.0.9)

- **« Y: change the name »** était déjà affiché en v0.0.8, mais dans un bandeau tout en bas de l'écran : Hiei- ne l'a pas
  vu. Il est maintenant dans la fenêtre, sous OK et CANCEL.

  ![Rappel du Y sous OK et CANCEL](docs/screenshots/save-name-hint.jpg)

- **Roue** : elle lit maintenant l'inventaire en mémoire, sans rien modifier. Vrai nom des armes, balles dans le chargeur
  et en réserve (« 32 / 64 »), quantité des objets. Ce que le joueur ne porte pas est grisé.

  Avant, puis après :

  ![Roue avant](docs/screenshots/wheel.jpg)

  ![Roue avec l'inventaire](docs/screenshots/wheel-inventory.jpg)

- **Select Mission** : Start continue directement avec la mission sous le pointeur. A la choisit et va sur START d'un coup.
- **Crédits** : B les ferme aussi. Le jeu n'y accepte que la touche Espace ; le mod envoyait Échap.
- **Couleurs** : le menu Controller, le clavier et la roue ressemblent maintenant aux fenêtres du jeu : papier, texte noir
  de machine à écrire, bordure en cuir.
- **Filtre** : Hiei- a remarqué que le grain et les rayures des menus du jeu ne couvraient pas les nôtres, dessinés après.
  Le mod applique maintenant les images de filtre du jeu à ses menus, de la même façon.

  Avant, puis après :

  ![Menu Controller avant](docs/screenshots/controller-menu.jpg)

  ![Menu Controller après](docs/screenshots/controller-menu-paper.jpg)

  ![Clavier virtuel après](docs/screenshots/on-screen-keyboard-paper.jpg)

- **F12** ne faisait aucun son, donc impossible de savoir si la capture avait marché : il utilisait le son par défaut de
  Windows. Il a maintenant son propre déclic, et « Screenshot saved » s'affiche un instant. Premier essai : le message
  manquait environ une fois sur deux, à cause d'une erreur dans son minuteur. Corrigé.
- **Boutons de la carte**, enfin clairs : Back affiche la carte, petite, en bas à droite. RB la passe en grand, au centre,
  et inversement.

  ![Petite et grande carte](docs/screenshots/map-sizes.jpg)

- **Fusils à lunette** vérifiés en jeu : LT vise dans la lunette. Il n'y a qu'un seul niveau de zoom, fixé par le jeu.

  ![Lunette du SVT-40](docs/screenshots/sniper-scope.jpg)

## 11. La conduite et le zoom de la lunette (v0.0.10)

- La conduite est maintenant entièrement vérifiée en jeu : accélérer, freiner, reculer, klaxon sur RB.
- « Break », dans la liste des touches du jeu, est le frein de la voiture, mal orthographié.
- Hiei- a proposé RT pour accélérer et LT pour freiner. Le jeu n'écoute pas le tir en voiture, donc on n'y perd rien. LT
  freine, puis recule une fois à l'arrêt. Avant, il envoyait le clic droit, qui fait sortir le joueur.
- Le stick gauche ne fait que tourner. Au début, B freinait aussi, mais Hiei- l'a trouvé peu utile, sauf si c'était un frein à
  main. Ce n'en est pas un : le jeu n'a qu'un seul frein, celui que LT utilise déjà. B ne freine plus.
- L'idée suivante de Hiei- : B, maintenu, pour regarder derrière, et le klaxon sur RB. Le jeu arrête la caméra à 90 degrés de
  chaque côté ; le mod la retourne complètement tant que B est tenu, puis rend la vue d'avant. C'est une troisième ligne
  dans Gameplay assists, désactivée par défaut. En voiture, la taille de la carte passe de RB au clic du stick droit ; Back
  affiche toujours la carte. En jeu : ça marche.

  ![Vue normale, puis vue arrière](docs/screenshots/rear-view.jpg)

- **LT freinait mais ne reculait jamais.** Le mod attendait que la voiture passe sous 2 km/h, mais ce qu'il lisait
  n'était pas la vitesse : c'était la direction de l'avant de la voiture, qui donnait toujours 3,6 km/h. Il utilise
  maintenant la fonction du compteur du jeu, qui distingue aussi la marche avant de la marche arrière. En jeu : il freine, puis recule. Moteur coupé, LT le démarre aussi et recule directement.
- Hiei- a ensuite remarqué que le jeu fait tourner doucement sa caméra tout seul en marche arrière. La vue arrière sur B est
  donc moins utile qu'on ne pensait : elle est immédiate, et marche aussi en marche avant.
  Hiei- l'a d'abord gardée. Mais B faisait seulement faire un demi-tour à la caméra : une fois que le jeu l'avait tournée, tenir B en reculant montrait
  l'avant.

  ![B tenu en reculant : le mauvais côté](docs/screenshots/rear-view-wrong.jpg)

- B montre maintenant toujours l'arrière de la voiture, quoi que le jeu fasse de sa caméra. En jeu : la même vue que sans B,
  puisque le jeu le fait déjà. Option retirée, B ne fait rien en voiture.
- **Zoom de la lunette** : le jeu n'a qu'un niveau, x9, et Hiei- trouvait difficile de viser avec. Comme dans
  DXController-Revision, il y en a maintenant trois : x3, x4,5 et x9, jamais plus que l'original. La lunette s'ouvre sur x3,
  la croix haut / bas change le zoom. La vitesse de visée suit le zoom. C'est le premier changement dans le
  comportement du jeu lui-même ; il n'est fait qu'en mémoire.

  ![Les trois niveaux de zoom](docs/screenshots/scope-zooms.jpg)

- En jeu : les trois niveaux marchent. Première version : la croix ne zoomait qu'en tenant LT, alors que le jeu permet de
  le lâcher une fois dans la lunette. Corrigé.
- **LT maintenu** : dans le jeu, un appui fait entrer dans la lunette, un autre en fait sortir, et tenir ce même bouton une
  fois dedans retient la respiration 3 secondes. Hiei- trouvait ça bizarre à la manette. On peut maintenant tenir LT pour
  rester dans la lunette, et RB retient la respiration.
- **Gameplay assists** : une nouvelle page du menu Controller, aussi son idée, pour activer ou non les niveaux de zoom et le
  LT maintenu. Les deux marchent en jeu. Elles sont désactivées par défaut : le jeu reste comme à l'origine tant que le
  joueur ne les demande pas.

  ![Page Gameplay assists](docs/screenshots/gameplay-assists.jpg)

## 12. La page Cheats (v0.0.10)

- Hiei- a demandé si le jeu avait des triches, d'abord pour atteindre une voiture et tester la conduite. Il en a : sa console
  cachée a une commande « cheat » (invisible, silencieux, sans IA, déguisements, mission réussie), un réglage
  d'invincibilité et une commande qui ouvre toutes les missions.
- Elles sont maintenant dans une page **Cheats** du menu Controller, avec d'autres que le jeu n'a pas : munitions et souffle
  infinis, lunette stable, pas de limite de poids, objets à la demande, véhicules débloqués, interface cachée, un endroit
  retenu où revenir, et **Go to the next vehicle** (aller au véhicule suivant).

  ![Page Cheats](docs/screenshots/cheats-page.jpg)

- Premier essai de « Go to the next vehicle » : Hiei- est apparu dans la voiture, qui a explosé. Le jeu compte environ
  10 unités par mètre, pas 1 : il arrivait donc à 26 cm du centre. Il est maintenant posé là où le jeu met lui-même un
  conducteur qui descend.
- Deuxième essai, dans Lightning : Hiei- arrive à côté du véhicule, monte et roule. Puis il explose. Le coupable probable est
  la mission elle-même : l'aérodrome est entouré d'un champ de mines, qui déclenche une explosion sous le joueur cinq fois
  par seconde. L'invincibilité le protège, lui, pas le véhicule. Nouvelle triche : **No minefield**. Le journal note aussi
  où il descend, pour en être sûr.
- Troisième essai, sans la nouvelle triche : nouvelle explosion, dans le même secteur. La capture de Hiei- montre pourquoi, à droite du
  chemin : « Achtung Minen! ».

  ![Panneau du champ de mines](docs/screenshots/minefield-sign.jpg)

- Quatrième essai, avec « No minefield » : 46 secondes de conduite, en avant et en arrière, sans explosion.
  Puis le test décisif, au même endroit : sans la triche, le véhicule saute ; avec, il ne se passe rien.

- Tout revient à « No » quand le jeu redémarre, et rien n'est écrit dans `dtspad.ini`.
- Laissé de côté : montrer tout le monde sur la carte. D'après le code du jeu, la carte dessine déjà tous les personnages de
  l'étage, sauf ceux que la mission cache exprès.

## 13. La trousse de soins depuis la roue (v0.0.11)

- Hiei- n'arrivait pas à utiliser une trousse de soins, ni avec la roue ni autrement. Deux causes :
  - avec l'invincibilité, la vie reste pleine, et le jeu ignore alors la trousse sans rien dire ;
  - le jeu veut la touche tenue jusqu'à ce que la jauge de soin soit pleine, mais la roue n'envoyait qu'un appui court : le
    soin était aussitôt annulé.
- Après le choix de la trousse dans la roue, le mod tient maintenant la touche jusqu'à ce que la vie soit pleine. N'importe
  quel bouton annule. Si la vie est déjà pleine, un message le dit. LB + A marche toujours, mais doit être tenu jusqu'au
  bout. En jeu : ça marche, un soin complet dure 14 secondes.
- Triche **Refill health** : la vie remontait, mais la barre à l'écran ne suivait pas. Le jeu la redessine avec un appel séparé,
  que le mod fait maintenant. En jeu : ça marche.
- Menu d'actions (Y maintenu) sur un corps, vérifié en jeu : porter le corps, ouvrir son inventaire, le piéger et désamorcer le
  piège.
- Le menu principal affiche maintenant le nom et la version du mod en bas à droite, à la demande de Hiei-, pour savoir d'un
  coup d'œil laquelle est installée.

  ![Version en bas à droite du menu principal](docs/screenshots/version-main-menu.jpg)

## 14. Version GOG et une petite correction (v0.0.12)

- **Version GOG** : premier essai, avec la même DLL que sur Steam. Le journal montre que tout le code du jeu dont elle a besoin
  est reconnu, et Hiei- a trouvé que tout marchait : menus, mission, conduite, triches et F12. Une seule DLL suffit pour les deux versions.

  ![Première capture sur la version GOG](docs/screenshots/gog-version.jpg)

- Quand la roue lance un soin, le mod finit par lâcher la touche tout seul, au cas où quelque chose se passerait mal. Cette limite
  était de 15 secondes, une de plus qu'un soin complet : trop juste. Elle passe à 30.

## 15. Déguisement, véhicules et inventaire (v0.0.13)

- Hiei- a essayé « Always in uniform », puis « Perfect disguise », dans sa tenue de départ : un garde l'a repéré les deux fois.
  D'après le code du jeu, la première fait que les gardes te prennent pour l'un des leurs, mais ils peuvent encore te
  démasquer. La seconde empêche d'être démasqué, mais ne fait rien si on n'est pas en uniforme.
- « Perfect disguise » fait maintenant les deux, et le menu explique la différence. En jeu, en costume civil : un
  garde interpelle Hiei-, mais le laisse tranquille.
- « Always in uniform » ne sert donc plus à rien : retirée.
- « All vehicles usable », essayée dans une mission qui bloque ses deux véhicules : « Go to the next vehicle » indique « (locked) », et avec la
  triche, Hiei- peut monter. Dans un garage, l'arrivée peut être serrée, mais ça marche quand même.

  ![Entre une voiture et un camion](docs/screenshots/tight-garage.jpg)

- Après le chargement d'une sauvegarde, le compte des véhicules pouvait afficher « 3 of 2 ». Corrigé.
- La triche débloquait les véhicules sans rien dire. Elle annonce maintenant combien elle en a ouvert, ou qu'aucun n'était bloqué.
- « No weight limit » : Hiei- porte ce qu'il veut, le jeu affiche une limite de 999 kg.
- **Inventaire** : Hiei- ne savait pas comment prendre un objet sur un corps, et rien dans le jeu ne le dit. Un rappel s'affiche
  maintenant en bas de l'écran : X déplace l'objet, RT maintenu le fait glisser, B ferme.
  En jeu : il ne cache rien. Il disait d'abord Y, la touche inventaire du jeu ; Hiei- a fait remarquer que B ferme tout le reste, donc B
  ferme maintenant aussi l'inventaire. Vérifié en jeu.

  ![Rappel sous l'inventaire, première version](docs/screenshots/inventory-reminder.jpg)

## 16. Start avant une mission (v0.0.14)

- Dans le choix de la mission, Start passe au briefing, où l'on règle la difficulté. Là, un deuxième appui sur Start revenait en
  arrière : Hiei- a remarqué que le même bouton avançait, puis reculait. Dans le menu principal et tous les écrans avant une mission,
  Start ne revient plus en arrière : seul B le fait. Pendant une mission, Start ouvre et ferme toujours le menu.
- **Choix de la difficulté** : la page s'ouvrait avec le pointeur sur rien, et il fallait d'abord appuyer sur Bas. Le jeu garde la
  fenêtre des missions et change juste son contenu, donc le mod ne voyait pas une nouvelle page. Le pointeur se pose maintenant sur
  **Normal**, comme demandé par Hiei-. Vérifié en jeu : Normal est en surbrillance et A valide.

  ![Choix de la difficulté : le pointeur sur rien](docs/screenshots/difficulty-pointer.jpg)

- Que Start ne fasse rien n'allait pas non plus : Hiei- s'attendait à passer à l'**écran suivant**. La v0.0.14c le fait partout avant
  une mission : il valide la difficulté, puis appuie sur CONTINUE au briefing et à l'équipement. On peut aller de la liste des
  missions à la mission avec Start seul. Vérifié en jeu, jusque dans la mission.
- Équipement : rien à ajouter pour ceux qui font Start jusqu'au bout. Le jeu met déjà l'équipement recommandé à l'ouverture de
  l'écran, dans toutes les missions qui en ont un. Si on le change soi-même, Start garde ce choix.

## 17. Courir, marcher, et le garrot (v0.0.15, en test)

- Dans l'entraînement, Hiei- ne pouvait plus courir. Le jeu bascule entre marche et course avec **Verr. Maj**, et il avait appuyé
  dessus sans le vouloir. À la manette, aucun bouton ne permettait d'en sortir.
- Le mod marchait en tenant Maj, mais dans ce jeu Maj **inverse** la vitesse en cours. Après Verr. Maj, tout était donc à l'envers :
  stick à fond pour marcher, à peine incliné pour courir.
- La lecture du code a montré pire : en **furtif**, le stick à peine incliné faisait courir accroupi, juste au moment où l'on
  s'approche d'un garde sans bruit.
- Le mod ne touche plus à Maj : il appelle la fonction du jeu qui règle la vitesse. Stick à fond = courir, peu incliné = marcher,
  quel que soit l'état de Verr. Maj, et le furtif reste toujours lent. Le clavier marche comme avant.
- **Garrot et chloroforme** partagent une touche. Avec les deux sur soi, le jeu veut qu'on la tienne et qu'on choisisse à la molette,
  ce qui était impossible à la manette. Tenir croix gauche et pousser le stick droit vers le haut ou le bas le fait maintenant.
- Après comparaison avec les écrans d'aide d'Alekhine's Gun, Hiei- garde les boutons actuels, et l'idée d'une aide à la visée est
  abandonnée : Alekhine n'a pas de visée automatique non plus.

## 18. Neutraliser un garde de moins près (v0.0.16, en test)

- Retours de Hiei- sur la v0.0.15 en mission : courir marche même avec Verr. Maj, et le furtif reste lent. Première prise complète à
  la manette, filmée : furtif, chloroforme avec RT dans le dos d'un garde, puis son uniforme avec le menu Y.
- En comparant avec une vidéo d'Alekhine's Gun, Hiei- a remarqué qu'il faut **presque toucher le garde** dans Moment of Truth. Le code
  le confirme : le jeu n'accepte la prise qu'à 1,1 m.
- Nouvelle option dans Gameplay assists, sur No par défaut : **Longer takedown reach**. Elle porte la distance à 1,8 m pour assommer,
  étrangler, chloroformer ou poignarder un garde dans le dos, avec RT comme avec le menu Actions. Corps et objets gardent leur distance.
- Liste garrot / chloroforme : la croix haut / bas la fait aussi défiler tant que croix gauche est tenue, en plus du stick droit. Dans la
  vidéo, croix bas sortait la mitraillette à la place.

- Premier test filmé... avec l'option oubliée sur No. La vidéo montre quand même autre chose : « Use the chloroform » apparaît quand
  Hiei- avance et disparaît quand il s'arrête, seul Stun reste. Le jeu exige que le personnage regarde du même côté que le garde, à 60°
  près. En avançant, il se tourne vers le garde ; à l'arrêt, il se remet face à la caméra, et l'angle devient trop grand.
- La v0.0.17 ajoute donc l'angle à la même option : jusqu'à 90° au lieu de 60°. Il faut toujours être dans le dos du garde.

- Testé en jeu, option sur Yes : à l'arrêt, à plus d'un pas du garde, le chloroforme reste proposé, et RT enchaîne sans glissade.
- Hiei- a dû recharger plusieurs fois : la triche **Invisible** était sur Yes, et un garde venait quand même droit sur lui. L'interrupteur
  « cheat invisible » du jeu ne coupe pas la vue des gardes. La v0.0.18 utilise en plus la fonction que le jeu réserve aux zones où
  le joueur ne doit pas être vu, qui la coupe vraiment (en test).
- Page Gameplay assists : le conseil sur la lunette s'affichait aussi pour la nouvelle option. Vu par Hiei-, corrigé.

## Manques connus

- MoTmod 1.11 et l'Addon v15.0 de Liz Shaw (versions Steam et GOG) : les deux marchent avec la manette. Pas encore joués en entier.
- Si MoTmod se ferme tout seul au bout de quelques secondes : les fichiers texte téléchargés sur son GitHub ont des fins de ligne
  Unix (LF), que le jeu ne sait pas lire. Il faut convertir ses fichiers `.txt`, `.lua` et `Scripts/startup.shad` en fins de ligne
  Windows (CRLF), et copier `intro_3.vid` depuis le premier Death to Spies. Le mod manette n'y est pour rien.
- Testé seulement avec une manette Xbox One. Les autres (PlayStation, Switch Pro...) devraient marcher aussi, puisque SDL3 les
  connaît, mais les noms de boutons affichés à l'écran sont toujours ceux de la Xbox.
