# BaKey : anglais, français et vietnamien en même temps

BaKey est un fork de [Vikey](https://github.com/tonyminibot/Vikey) (Tony Dinh, GPL-3.0, lui-même basé sur OpenKey).
Vikey bascule tout seul entre le vietnamien (Telex) et l'anglais. BaKey ajoute le français.

## L'idée

Pour le clavier, le français et l'anglais se comportent de la même façon : les touches tapées restent telles quelles.
Seul le vietnamien passe par Telex. BaKey garde donc les deux modes de Vikey (Telex activé ou non), et le moteur
connaît maintenant deux langues « non vietnamiennes » au lieu d'une :

- **Dictionnaire français** (`Engine/FrenchData.h`, généré par `Tools/autoswitch/build_french.py` depuis
  `fr_50k.txt`, la même source OpenSubtitles que la liste anglaise de Vikey). Un mot français tapé en mode vietnamien
  est remis tel quel, comme un mot anglais : `dans` reste `dans` et ne devient pas `dán`.
- **Lettres accentuées** : une lettre que Telex ne produit jamais (é, è, ç, ï, ô... venant d'une touche morte) indique
  que le mot est français. Les touches que Telex avait transformées sont remises (`vAutoSwitchForeignLetter`,
  `VikeyDriver::pressAccented`), et la bascule passe hors du vietnamien.
- **Touches mortes US-International (Windows)** : `Windows/App/Core.cpp` compose lui-même ' ` ^ " ~ + lettre, sinon
  Windows et Telex se battent (« très » devenait « tré »). ' puis espace donne l'apostrophe, comme d'habitude.
- **Contexte** : un mot que seul le français connaît (`amis`, `jours`, `oui`) corrige les mots ambigus juste avant
  (`Nó amis` → `Nos amis`, `Dán trói jours` → `Dans trois jours`). Après de l'anglais, ou quand la syllabe
  vietnamienne est courante, le vietnamien garde la priorité (`crypto nos volatile` → `crypto nó volatile`).
- Les claviers français (AZERTY) ne désactivent plus BaKey (Windows et Mac).

Tout est derrière `vFrench` (préférence `French`, activée par défaut dans l'app). Quand il est à 0, le moteur se
comporte exactement comme Vikey : `Tools/autoswitch/check.sh` passe sans aucun changement.

## Accents automatiques (« tres » → « très »)

Pour qui tape le français sans accents : à la fin du mot (espace , ; ! ? : ou parenthèse fermante), BaKey remet les
accents d'après le dictionnaire (`Engine/FrenchAccentsData.h`, généré par `Tools/autoswitch/build_accents.py` depuis
`fr_50k.txt`). Réglage : page **Accents → Accents français automatiques** (préférence `FrenchAccents`, activée par
défaut dans l'app, `vFrenchAccents` = 0 dans le moteur pour que `check.sh` reste celui de Vikey).

- Seuls les mots qui s'écrivent d'une seule façon au moins 90 % du temps : `tres` → très, `deja` → déjà, `etre` → être,
  `montee` → montée. Les mots à deux orthographes restent tels quels : a/à, ou/où, la/là, sur/sûr, du/dû, cote/côté.
- Participes : `mange` reste « mange », mais devient « mangé » après un auxiliaire ou un adverbe (`j'ai mange`,
  `pas fatigue`, `très fatigue`). `je prefere` → préfère, `j'ai prefere` → préféré.
- Un mot que l'anglais a aussi (`role`, `cafe`, `hotel`) ne prend ses accents qu'après un mot français
  (`le role` → le rôle, `l'hotel` → l'hôtel) ; `the role of the cafe` reste en anglais, `he` ne devient jamais « hé ».
- Le vietnamien ne bouge pas : `ca` reste « ca » sauf après un mot français (`comme ca` → comme ça), et après un mot
  vietnamien un mot anglais reste anglais (`xem video`). Sur 107 000 mots de chats vietnamiens/anglais de Vikey,
  3 mots changent (schema, Serie, relies).
- Pas au point (« . ») : `schema.sql` resterait sinon « schéma.sql ». Ni Entrée (D62).
- Deux fois Retour arrière juste après remettent le mot tel qu'il a été tapé, comme les autres corrections.

Mesure : 100 messages mélangés, français tapé sans accents (`run.sh`, 2e partie) : 70 mots faux sans la fonction,
18 avec (presque tous des mots ambigus : à, où, sûr, ça après du vietnamien). Cas fixés : `trilingual/accents.tsv`.

## Mesures (18/12/2026)

`Tools/autoswitch/trilingual/run.sh` tape 100 messages mélangés FR/VI/EN (`mixed_fr_vi_en.txt`, écrits à la main
pour ce test, donc encore petits) comme sur un clavier US-International :

| | mots faux |
|---|---|
| Vikey (français désactivé) | 61 / 888 (6,9 %), presque tous des mots français transformés : dans → dán, est → ét, mais → mái |
| BaKey (français activé) | 4 / 888 (0,5 %) |

Coût sur les corpus de Vikey (vietnamien et anglais, sans français), avec `EXTRA="-DAS_FRENCH_DEFAULT=1" check.sh` :
241/241 règles passent. Changements manuels : 57 → 59 (chat), 70 → 78 (chat avec fautes), 109 → 111 (synthétique).
Syllabes vietnamiennes rares tapées seules et désormais lues en français : chè/chef, bói/bois, sỏi/soir, mủ/mur...

## Mots appris (Windows)

Quand BaKey bascule un mot tout seul et que vous annulez (Retour arrière deux fois juste après), puis continuez avec le mot tel qu'il est revenu (espace, Entrée ou ponctuation), BaKey compte une correction. À la deuxième correction du même mot, il l'apprend :

- en mode vietnamien, un mot remis en vietnamien reste vietnamien (« his » reste « hí ») ;
- en mode anglais, un mot remis tel que tapé n'est plus converti (« dans » reste « dans »).

Une annulation suivie d'un autre Retour arrière ou d'une lettre ne compte pas : c'est souvent une façon d'entrer dans le mot pour le modifier (D61). La liste reste sur le PC, dans `HKCU\Software\BaKey` (`LearnWords`, `LearnedWords`). Réglages › Saisie automatique : activer, voir les mots appris, en oublier un ou tout effacer.

Code : `Engine/Engine.cpp` (`vAutoSwitchLearned*`, fin du fichier), `Windows/App/LearnedWords.{h,cpp}`, `Core.cpp` (`RememberAutoFix`, `ProcessTypingKey`). Test : `Tools/autoswitch/driver/learned_test.cpp` (dans `check.sh`). Mac, Linux et mobiles : le moteur sait respecter la liste, mais n'apprennent pas encore.

## Mémoire par application, par site et par conversation (Windows)

BaKey retient le dernier mode utilisé (VI ou EN/FR) dans chaque application, sur chaque site et avec chaque personne, et le remet au retour. Une conversation jamais vue garde le mode en cours.

Comment la conversation ouverte est reconnue (`Windows/App/Conversation.{h,cpp}`, lecture dans `Site.cpp`) :

| Où | Ce qui est lu |
|---|---|
| Telegram, Discord, Slack, Teams | le titre de la fenêtre, sans le nombre de messages non lus |
| WhatsApp, web.whatsapp.com | l'en-tête de la conversation (UI Automation : premier texte de l'élément `main`) ; à défaut, le nom du champ de saisie |
| Messenger, Facebook, Instagram, Discord, Slack, Telegram, LinkedIn, X dans le navigateur | l'adresse de l'onglet |
| Messenger, Zalo, Signal, Viber, LINE (applications), chat.zalo.me | le nom du champ de saisie. Si l'application donne le même à toutes les conversations, la mémoire vaut pour toute l'application |

Une seule empreinte du nom est enregistrée (`HKCU\Software\BaKey`, `smartSwitchKey`), jamais le nom. Le menu de l'icône affiche « Conversation : … » quand BaKey en reconnaît une. Réglages › Saisie automatique : « Mémoriser par conversation » (`SmartSwitchPerChat`). Test : `Windows/Tests/conversation_test.cpp` (dans `check.ps1`). La lecture dans les vraies applications n'est pas testée automatiquement.

## À faire

- Paires de mots françaises (comme `BigramData.h` pour l'anglais) pour trancher `mais`/`mái` et `chef`/`chè` par le
  contexte. Il faut un corpus de texte français courant.
- Mac : composer les touches mortes dans l'event tap (Windows seulement pour l'instant).
- Tester l'app Windows en vrai (le code compile, mais il n'a pas encore tourné sur une machine).
- Une option dans les réglages, et le nom BaKey dans l'app.

## Publier une nouvelle version (Windows)

1. Sur GitHub : **Actions → « Publier BaKey » → Run workflow**.
2. Tape la version (plus haute que la dernière, par exemple `1.1.0`) et, si tu veux, les nouveautés.
3. Le workflow compile BaKey (x64 et ARM64), fabrique les installateurs `BaKey-<version>-<arch>-Setup.exe` et crée la release `v<version>`.

Les BaKey installés vérifient `github.com/thanhtran0302/BaKey/releases/latest` une fois par jour (ou tout de suite avec « Rechercher des mises à jour… » dans le menu), téléchargent l'installateur et l'installent quand on quitte BaKey. Réglage : Général → Mises à jour automatiques.
