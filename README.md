<p align="center">
  <img src="design/BaKey-256.png" width="128" height="128" alt="BaKey">
</p>

<h1 align="center">BaKey</h1>

<p align="center">
  <b>Tapez en français, en anglais et en vietnamien sans jamais changer de clavier.</b><br>
  <sub>Type French, English and Vietnamese, mixed, without switching keyboards. · Gõ tiếng Pháp, tiếng Anh và tiếng Việt lẫn nhau, không cần chuyển bàn phím.</sub>
</p>

<p align="center">
  <a href="https://github.com/thanhtran0302/BaKey/releases/latest">Télécharger pour Windows</a> ·
  <a href="TRILINGUE.md">Comment ça marche</a> ·
  <a href="https://github.com/thanhtran0302/BaKey/issues">Signaler un problème</a>
</p>

---

« Ba » veut dire « trois » en vietnamien : BaKey est un clavier pour trois langues. Vous tapez le vietnamien en Telex,
comme d'habitude. Quand un mot français ou anglais arrive au milieu, BaKey le reconnaît, le remet tel que vous l'avez
tapé et bascule tout seul. Plus besoin d'appuyer sur la touche de bascule tous les trois mots.

## Ce que fait BaKey

- **Bascule automatique entre trois langues :**
  - `dans` reste `dans` (et ne devient pas `dán`), `mais` reste `mais` ;
  - `treen` → `trên`, `truowfng` → `trường` ;
  - `Nó amis` → `Nos amis` : un mot que seul le français connaît corrige aussi le mot ambigu juste avant.
- **Accents français :** les lettres accentuées (é, è, ç, ô…) marquent le mot comme français. Avec le clavier
  US-International, les touches mortes ' ` ^ " ~ fonctionnent avec Telex sans se battre.
- **Panneau d'accents :** gardez une lettre appuyée pour choisir son accent (1-9), comme sur macOS.
- **Telex** moderne ou classique (hoà / hòa), vérification de l'orthographe, et vos touches rendues telles quelles quand
  un mot n'est pas du vietnamien.
- **Pensé pour le code :** `var`, `const`, `git push`, `obj.dir` et `my_var` ne sont pas touchés.
- **Annuler :** Retour arrière juste après une correction automatique la défait.
- **Se souvient de la langue** pour chaque application et chaque site web.
- **Raccourci de bascule :** Alt+Z par défaut, ou la combinaison de votre choix.
- **Interface en français, anglais et vietnamien**, claire ou sombre selon Windows.

## Installer (Windows)

1. Téléchargez `BaKey-<version>-x64-Setup.exe` (ou `arm64` pour les PC ARM) depuis la
   [dernière version](https://github.com/thanhtran0302/BaKey/releases/latest).
2. Lancez-le : l'installation se fait pour votre compte, sans droits d'administrateur.
3. BaKey s'installe dans la zone de notification, près de l'horloge : **VI** en violet quand vous tapez en
   vietnamien, **EN** quand vous tapez en anglais ou en français.

BaKey se met à jour tout seul depuis les versions publiées ici. Si Vikey est déjà installé, BaKey reprend vos réglages
et propose de fermer Vikey au lancement (les deux en même temps modifieraient chaque mot deux fois).

## Compiler

Windows (Visual Studio 2022, CMake et Ninja), depuis une invite « x64 Native Tools » :

```bat
cmake -S Windows -B Windows/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build Windows/build --target bakey
```

L'application est dans `Windows/build/App/BaKey.exe`. L'installeur se fait avec Inno Setup 6.7 ou plus récent :
`iscc /DVersion=1.0.0 /DArch=x64 /DSrc=..\build\App Windows\installer\BaKey.iss`.
Ses images de fond sont dans `Windows/installer/art/` (`make_art.py` les redessine) ; le workflow **installer** capture
chaque écran sur la branche `claude/installer-shots`.

Pour publier une version : Actions → **Publier BaKey** → Run workflow, avec le numéro de version.

macOS, sans Xcode : `bash Tools/macos/build_app.sh` (outils en ligne de commande d'Apple, Swift 5.8 ou plus). L'app est
dans `build/BaKey.app`, signée pour ce Mac seulement. Elle n'a pas de mise à jour automatique : relancez le script.

Avec Xcode : `xcodegen generate` puis `xcodebuild -project Vikey.xcodeproj -scheme Vikey -configuration Release build`.

## Tests du moteur

Chaque règle de frappe est verrouillée par des tests (cas étiquetés par règle, instantanés d'un corpus mélangé,
toutes les syllabes vietnamiennes) :

```sh
Tools/autoswitch/check.sh                 # les règles de Vikey, inchangées
Tools/autoswitch/trilingual/run.sh        # 100 messages mélangés français / vietnamien / anglais
```

Sous Windows : `pwsh Windows/check.ps1`. Les règles et leurs raisons sont dans [DECISIONS.md](DECISIONS.md), et
l'ajout du français dans [TRILINGUE.md](TRILINGUE.md).

## Le logo

Une touche de clavier blanche sur fond indigo, avec « Ba » et trois points : trois langues sur une seule touche.
Sources dans [`design/`](design/) (`BaKey.svg`, et `BaKey-small.svg` pour 16 à 24 px). Règles dans
[design/BRAND.md](design/BRAND.md).

## Licence et crédits

BaKey est créé par [Thanh Tran](https://github.com/thanhtran0302).

C'est un fork de [Vikey](https://github.com/tonyminibot/Vikey), créé par [Tony Dinh](https://tonydinh.com)
(Đinh Quang Trung), lui-même basé sur [OpenKey](https://github.com/tuyenvm/OpenKey) de Tuyen Mai. Merci à eux :
le moteur Telex, la bascule automatique et la plupart de l'application viennent de leur travail.

Comme Vikey et OpenKey, BaKey est un logiciel libre distribué sous la licence GNU General Public License v3.0.
Voir [LICENSE](LICENSE) et [ACKNOWLEDGEMENTS.md](ACKNOWLEDGEMENTS.md).
