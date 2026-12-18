# bakey.dev

Le site de BaKey : HTML, CSS et JavaScript statiques, sans étape de build.

- `index.html` : la page (texte français ; anglais et vietnamien dans `js/i18n.js`).
- `js/engine.js` : un petit Telex + bascule FR/EN/VI pour la démo et la zone « Essayez ». Version simplifiée du vrai moteur (`Engine/`).
- `js/app.js` : animations, démo, zone de test, bouton de téléchargement (lit la dernière release GitHub).
- Captures : `assets/shots/` viennent de la branche `claude/ui-shots` (`BaKey.exe --ui-shots`).

Tester en local : `python3 -m http.server -d web 8000` puis http://localhost:8000.

Police : Be Vietnam Pro (SIL Open Font License), servie depuis `fonts/`.

Déploiement : Cloudflare Pages (projet `bakey`), dossier de sortie `web`, aucune commande de build, domaine `bakey.dev`.
