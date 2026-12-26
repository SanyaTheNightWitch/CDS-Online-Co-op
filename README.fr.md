# CDS Online Co-op

[![Discord: rejoindre le serveur](https://img.shields.io/badge/Discord-rejoindre%20le%20serveur-5865F2?logo=discord&logoColor=white)](https://discord.gg/nyTPv7aUPQ) pour vos questions et pour signaler des bugs, si vous préférez ne pas écrire sur GitHub (en anglais).

**Jouez la campagne de *Conflict: Desert Storm* (2002) en ligne avec un ami, chacun sur son PC ou son Steam Deck.**

Cette page est la version courte en français. Elle a été traduite par une IA et n'a pas encore été relue par une personne de langue française : vos corrections sont les bienvenues. La version complète est en anglais : [README.md](README.md) et [INSTRUCTIONS.md](INSTRUCTIONS.md).

C'est un mod de fans, non officiel et inachevé. Attendez-vous à des bugs.

## Ce qu'il vous faut
- Votre propre exemplaire de Conflict: Desert Storm, **version Steam ou GOG**. Aucun fichier du jeu n'est fourni.
- Pour la coopération, deux personnes qui possèdent toutes deux le jeu et ont la même version du mod.

Le mod n'a été testé que sous Windows 11 et sur un Steam Deck. En coopération en ligne, deux joueurs ont terminé 5 des 15 missions jusqu'ici (1, 2, 3, 4 et 5A) ; personne n'a encore fini toute la campagne avec. L'état de chaque mission est sur GitHub, dans la [feuille de route](ROADMAP.md) (en anglais). La version GOG fonctionne chez un joueur, mais nous ne l'avons pas nous-mêmes. **Les autres versions du jeu ne sont pas testées.** Si l'installateur ne reconnaît pas votre jeu, il le dit et ne change rien. Pas besoin d'une version française : les textes et les voix des missions se trouvent déjà dans la version Steam.

## Installer
Le choix de la langue existe à partir de la version 0.26 beta, une préversion (« Pre-release ») sous [Releases](../../releases). La version 0.24, marquée « Latest », ne l'a pas encore.

**Windows**
1. Téléchargez le fichier ZIP et décompressez-le.
2. Fermez le jeu, lancez `DesertStormModSetup.exe` et cliquez sur **Install**. La version Steam est trouvée toute seule ; pour GOG, choisissez le dossier du jeu avec **Browse**. Windows peut afficher un avertissement, car le programme n'est pas signé : **Informations complémentaires > Exécuter quand même**.
3. Lancez le jeu comme d'habitude.

**Steam Deck**
1. Maintenez le bouton d'alimentation, passez au bureau, téléchargez le même ZIP et décompressez-le.
2. Double-cliquez sur **Install on Steam Deck** dans le dossier.
3. Lancez le jeu comme d'habitude, en mode Jeu ou en mode Bureau.

## Choisir la langue
Une petite fenêtre s'ouvre avant le jeu. Cliquez sur **Settings**, puis choisissez « Français » en bas à droite, à la ligne **Game language**. Le jeu, les pages du mod et les voix des missions sont alors en français. Les dialogues des cinématiques et les objectifs parlés restent en anglais, car la version Steam n'a ces sons qu'en anglais. En coopération, chacun peut garder sa langue.

## Jouer à deux
**Avec une invitation Steam**
1. L'un choisit **MULTIJOUEURS > COOPERATION EN LIGNE > HEBERGER UNE PARTIE**, puis la mission, puis son ami à la ligne **INVITER**, et appuie sur Entrée.
2. L'autre accepte l'invitation dans le chat de Steam, de préférence depuis le menu principal du jeu.
3. L'hôte choisit **LANCER LA PARTIE**.

**Sur le réseau local (LAN) ou par adresse IP**
1. L'un héberge comme ci-dessus. Son écran affiche une adresse.
2. L'autre choisit **REJOINDRE UNE PARTIE**, tape cette adresse (ou Ctrl+V) et choisit **CONNEXION**.
3. Si Windows pose une question sur le pare-feu, autorisez les réseaux privés. Par Internet, le plus simple est un programme VPN comme Radmin VPN, Tailscale ou ZeroTier ; sans VPN, l'hôte doit rediriger le port UDP 41700 de son routeur vers son PC.

Ne donnez votre adresse qu'à des personnes de confiance.

## Jouer seul
**UN JOUEUR > CAMPAGNES PERSONNALISEES > CAMPAGNE AVEC VEHICULES** contient les 15 missions avec les véhicules, les chars dirigés à la souris et le bac à sable.

| Touche | Effet |
|---|---|
| F5 | Trainer : appeler des véhicules, triches, char, missions |
| F6 | Caméra libre ; F5 ouvre alors le bac à sable |
| F7 | Changer l'équipement de l'escouade |
| M | Zoom de la mini-carte |
| X (maintenir) | Retenir sa respiration dans la lunette |
| F11 | Images par seconde, et le ping en coopération |

À la manette : maintenez View (Share) et appuyez sur la croix vers le haut pour ouvrir le trainer.

## Bon à savoir
- **Pas de sauvegarde** en coopération en ligne. L'hôte peut toutefois choisir n'importe quelle mission.
- Deux joueurs en ligne, pas plus. Un joueur déconnecté ne peut pas revenir dans la mission en cours.
- Avant une longue interruption, appuyez sur Échap (Start) : en pause, le jeu attend l'autre joueur aussi longtemps qu'il le faut, même si son Steam Deck est en veille. Sans pause, la coopération s'arrête après 10 secondes sans connexion.
- L'écran partagé et le mode duel ne sont pas testés avec ce mod.

## Signaler un problème
[Ouvrez une « issue »](../../issues), en français si vous voulez : la mission, ce qui s'est passé, et le fichier `DesertStormFix.log` du dossier du jeu (en coopération, celui des deux PC). Relisez-le avant de le publier, il peut contenir des noms Steam et des adresses réseau. Si l'installation échoue, l'installateur dit pourquoi et enregistre `CDS-setup-log.txt` à côté de lui : envoyez ce fichier.

## Alertes antivirus
Certains antivirus signalent l'installateur. Nous pensons que ce sont de fausses alertes : le programme est nouveau, non signé, et modifie quelques octets du jeu. Les détails sont dans la [version anglaise](README.md#antivirus-warnings). Ne désactivez pas votre antivirus pour autant. Si vous avez un doute, ne l'installez pas, c'est tout à fait compréhensible.

## Désinstaller
Relancez l'installateur et cliquez sur **Remove the mod** ; sur Steam Deck, **Remove from Steam Deck**. Le jeu redevient comme avant et vos sauvegardes sont conservées.

## Crédits
Basé sur DesertStormFix et PivotalModKit d'eSKylezZ. Tous les auteurs et toutes les licences : [CREDITS.md](CREDITS.md). Conflict: Desert Storm appartient à ses propriétaires ; ce projet n'est lié ni à eux ni à Valve.

**Fait avec une IA :** le code propre à ce mod, ses tests et ses textes ont été écrits par une IA (Claude, d'Anthropic), dirigée par une personne qui a aussi testé le jeu.
