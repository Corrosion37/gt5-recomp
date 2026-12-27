# GT5 Recomp (français)

Cette page traduit le début du [README en anglais](../README.md). Les pages en anglais font référence et sont plus
à jour ; les liens ci-dessous y mènent. Le lanceur et le menu F1 du jeu sont en français ; l'installateur est en
anglais.

Un portage non officiel de **Gran Turismo 5** (PS3) sur PC, construit sur votre PC à partir de votre propre copie
du jeu. Il fonctionne sous Windows 10 et 11, et une version native pour [Linux](LINUX.md) existe. À ne pas
confondre avec [Project Tourline 5](https://github.com/mathewdouglas/Project-Tourline-5), un autre portage de GT5,
ni avec les portages de GT5 Prologue.

<a id="master-mod"></a>

## Le GT5 Master Mod fonctionne

Le [GT5 Master Mod](https://gt5mm.gt-mod.site/) (de Nenkai et ddm) est pris en charge sur les copies européenne et nord-américaine. Dans le
lanceur : **Mods** > **Parcourir** > **GT5 Master Mod** > **Installer**. Ce bouton passe le jeu à la mise à jour 2.11,
télécharge le dernier Master Mod depuis son propre site et recompile le jeu. [En savoir plus (en anglais)](GAME-VERSIONS.md#game-mods)

<a id="what-this-is"></a>

## Ce que c'est, et ce que ce n'est pas

**C'est une recompilation statique.** Le code du jeu est traduit une fois, sur votre PC, en un programme Windows :

- Le code du processeur principal de la PS3 (PowerPC) est traduit en C++, et celui de ses processeurs auxiliaires
  (les SPU) en C, par les outils de [ps3recomp](https://github.com/sp00nznet/ps3recomp). Clang compile ensuite le
  tout pour votre processeur x64.
- Tout ce qui entoure le jeu est réécrit pour le PC : les bibliothèques système de la PS3, sa puce graphique (avec
  Direct3D 12 ou Vulkan), le son, les manettes, les fichiers et les sauvegardes. Le firmware de la PS3 n'est pas
  nécessaire.
- Aucun émulateur ne fait tourner le jeu. `gt5.exe` est le jeu, compilé. Une petite partie reste un interpréteur :
  le code des processeurs auxiliaires que la traduction n'a pas trouvé à l'avance est exécuté pas à pas. Le
  journal du jeu compte chacun de ces pas ; dans les parties vérifiées ici, le compte est resté à zéro.

**Où intervient RPCS3** (l'émulateur PS3), seulement ici :

- À l'installation, l'outil du portage lit les clés de déchiffrement de Sony dans deux fichiers publics du code de
  RPCS3 sur GitHub, à une version fixe vérifiée par son SHA-256. Ce dépôt ne contient aucune clé.
- Les patchs de la communauté RPCS3 (`patch.yml`) peuvent devenir des mods dans la page **Mods** du lanceur, si
  vous le demandez.
- RPCS3 a été lu pour comprendre le comportement de la PS3, mais son code n'est pas copié.
- Les sauvegardes de RPCS3 peuvent être copiées ([sauvegardes](FAQ.md#saves)).

**Ce que ce n'est pas.**

- Ce n'est pas le jeu. Il vous faut un dump de votre propre disque ; le jeu est construit à partir de lui sur votre
  PC, et ce qui est construit ne doit jamais être partagé. Un téléchargement qui contient déjà le jeu (sur
  Telegram, Bilibili, Baidu, Yandex ou ailleurs) ne vient pas de ce projet.
- Ce n'est pas complet. Presque tout le jeu fonctionne, mais sur beaucoup de PC le processeur maintient les courses
  sous 60 images par seconde.
- Ce n'est pas fait par Sony ni par Polyphony Digital, ni avec eux.

<a id="what-you-need"></a>

## Ce qu'il vous faut

- **Windows 10 ou 11 64 bits**, ou un Linux 64 bits.
- **Un dump de votre propre disque de GT5** : Europe (BCES00569), Amérique du Nord (BCUS98114) ou Asie
  (BCAS20108), en dossier contenant `PS3_GAME` ou en `.iso` déchiffré. La version 1.00 du disque suffit : les mises
  à jour jusqu'à 2.17 et le GT5 Master Mod s'ajoutent ensuite depuis le lanceur
  ([ce qui tourne sur quelle copie](COMPATIBILITY.md#game-copies)).
- **Un processeur 64 bits avec SSE4.2** (Intel depuis 2008, AMD depuis 2011).
- **Une carte graphique Direct3D 12** (ou Vulkan).
- **8 Go de mémoire au minimum** ; avec 16 Go, la première compilation est plus rapide.
- **Environ 25 Go libres** sur le disque d'installation.
- **Une connexion internet** pour l'installation : environ 1,5 Go d'outils de compilation et le code du portage.

<a id="how-long"></a>

## Combien de temps

Environ une heure la première fois sur un PC de bureau récent ; plus sur un portable ou un vieux processeur 4
cœurs. L'installateur calcule une estimation pour votre PC et l'affiche à chaque étape. Les mises à jour ne
recompilent que ce qui a changé : souvent quelques minutes.

<a id="install"></a>

## Installer en trois étapes

1. Téléchargez **[GT5-Installer.bat](https://github.com/MormonFTP-hub/gt5-recomp/releases/latest/download/GT5-Installer.bat)**
   sur la [page des versions](https://github.com/MormonFTP-hub/gt5-recomp/releases) et double-cliquez dessus. Si
   Windows avertit à propos d'un fichier téléchargé, choisissez **Informations complémentaires**, puis
   **Exécuter quand même**.
2. Choisissez votre jeu (le dossier de votre dump contenant `PS3_GAME`, ou un `.iso`) et un dossier
   d'installation, lisez la ligne des licences au-dessus de **Install** et cliquez sur **Install**.
3. À la fin, double-cliquez sur **Gran Turismo 5 (PC)** sur le bureau et cliquez sur **Jouer**.

Ce dépôt et [RecompLauncher](https://recomplauncher.com/game/gt5-recomp) sont les seuls endroits officiels.

<a id="will-it-run"></a>

## Est-ce que ça tournera sur mon PC ?

Presque tout PC Windows des dix dernières années avec une carte graphique DirectX 12 peut construire et lancer le
jeu. Les courses, c'est autre chose : en course, c'est le **processeur** qui donne le rythme, pas la carte
graphique, et une grille complète de 16 voitures est le cas le plus dur. Ce que les joueurs ont rapporté :

- Sur un ancien processeur 6 cœurs, une course à 16 voitures tourne à **environ 30 à 35** images par seconde avec
  les réglages du jeu, et vers 55 avec des réglages plus légers. Avec 8 adversaires ou moins, elle tient 60 la
  plupart du temps.
- Sur un processeur récent 8 cœurs, ou un 6 cœurs rapide, les courses tournent à 45-60 et baissent au départ.
- Sur un processeur 4 cœurs ou un portable, attendez-vous aujourd'hui à bien moins de 30 en course.
- Le **Steam Deck** tourne à près de 60 avec ses propres réglages ; avec ceux du jeu, à environ 33.

[`check-my-pc.ps1`](https://github.com/MormonFTP-hub/gt5-recomp/raw/main/check-my-pc.ps1) examine votre PC avant
l'installation et dit simplement (en anglais) à quoi vous attendre : clic droit > **Exécuter avec PowerShell**. Il
n'installe et ne modifie rien et n'utilise pas internet. Détails et tableau complet :
[Will it run on my PC?](WILL-IT-RUN.md)

<a id="is-it-safe"></a>

## Est-ce sûr ?

L'installateur est un fichier texte que vous pouvez lire avant de le lancer. Il télécharge le code de ce projet et
des outils de compilation libres depuis les endroits de [cette liste](SAFETY.md#downloads), vérifie chaque
téléchargement avec une somme de contrôle écrite dans les scripts, et construit le jeu à partir de votre disque.
Tout va dans un dossier que vous choisissez. Rien n'est installé dans Windows et aucun droit d'administrateur n'est
demandé.

- Windows peut afficher **« Windows a protégé votre ordinateur »** car le fichier n'est pas signé :
  **Informations complémentaires** > **Exécuter quand même**.
- Un antivirus peut arrêter la compilation ou le jeu, car `gt5.exe` est créé sur votre PC et aucun autre PC n'a ce
  fichier exact. Autorisez le dossier d'installation (pas tout le disque) et cliquez sur **Try again**. Ne coupez
  pas votre antivirus.
- Les copies qui contiennent déjà le jeu ne viennent pas de ce projet, peuvent contenir n'importe quoi et ne
  peuvent pas être mises à jour. Plus : [Is it safe?](SAFETY.md)

<a id="help"></a>

## Aide

- D'abord : [questions et réponses](FAQ.md) et les [problèmes connus](../STATUS.md#known-problems).
- Demander : le [Discord du Workshop](https://discord.gg/xvhGcuD7Kk) (#gt5-help).
- Signaler un problème : le [formulaire](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=2-problem.yml),
  avec le `.zip` de lanceur > **?** > **Enregistrer un rapport** (votre nom d'utilisateur et vos dossiers en
  sont retirés).
