// BaKey's interface text in Vietnamese, English and French. One row per key: { key, vi, en, fr }.
// Vietnamese stays the reference (Vikey's wording, D31); English and French say the same thing, as plainly.
#include "I18n.h"
#include "Prefs.h"
#include <windows.h>
#include <string.h>
#include <unordered_map>
#include <vector>

namespace vikey { namespace i18n {

struct Row { const char* key; const wchar_t* text[3]; };

static const Row ROWS[] = {
    // ---- tray menu (main.cpp) ----
    {"tray.vietnamese", {L"Tiếng Việt", L"Vietnamese", L"Vietnamien"}},
    {"tray.autoswitch", {L"Tự chuyển ngôn ngữ", L"Auto-switch languages", L"Bascule automatique"}},
    {"tray.excluded", {L"{0}: đã loại trừ", L"{0}: excluded", L"{0} : exclue"}},
    {"tray.autoswitch_in", {L"Tự chuyển ở {0}", L"Auto-switch in {0}", L"Bascule auto dans {0}"}},
    {"tray.chat", {L"Cuộc trò chuyện: {0}", L"Conversation: {0}", L"Conversation : {0}"}},
    {"tray.open", {L"Mở BaKey…", L"Open BaKey…", L"Ouvrir BaKey…"}},
    {"tray.guide", {L"Hướng dẫn…", L"Getting started…", L"Guide de démarrage…"}},
    {"tray.feedback", {L"Gửi góp ý…", L"Send feedback…", L"Envoyer un avis…"}},
    {"tray.update", {L"Kiểm tra cập nhật…", L"Check for updates…", L"Rechercher des mises à jour…"}},
    {"tray.about", {L"Giới thiệu BaKey", L"About BaKey", L"À propos de BaKey"}},
    {"tray.debug", {L"Gỡ lỗi", L"Debug", L"Débogage"}},
    {"tray.log_toggle", {L"Ghi nhật ký gõ", L"Record typing log", L"Enregistrer le journal de frappe"}},
    {"tray.log_view", {L"Xem nhật ký gõ…", L"View typing log…", L"Voir le journal de frappe…"}},
    {"tray.quit", {L"Thoát BaKey", L"Quit BaKey", L"Quitter BaKey"}},
    {"tray.tip_vi", {L"BaKey – Tiếng Việt", L"BaKey – Vietnamese", L"BaKey – Vietnamien"}},
    {"tray.tip_en", {L"BaKey – Tiếng Anh", L"BaKey – English", L"BaKey – Anglais"}},
    {"tray.tip_enfr", {L"BaKey – Anh · Pháp", L"BaKey – English · French", L"BaKey – Anglais · Français"}},
    {"vikey_running", {L"Vikey đang chạy. Đóng Vikey và mở BaKey? Chạy cả hai cùng lúc thì mỗi từ bị sửa hai lần.",
                       L"Vikey is running. Close Vikey and open BaKey? With both running, every word would be changed twice.",
                       L"Vikey est ouvert. Fermer Vikey et ouvrir BaKey ? Avec les deux en même temps, chaque mot serait modifié deux fois."}},
    {"hook_fail", {L"Không cài được bộ bắt phím (SetWindowsHookEx).", L"Couldn't install the keyboard hook (SetWindowsHookEx).", L"Impossible d'installer le hook clavier (SetWindowsHookEx)."}},

    // ---- typing mode ----
    {"mode.label", {L"Đang gõ", L"Typing in", L"Saisie en"}},
    {"mode.vi", {L"Tiếng Việt", L"Vietnamese", L"Vietnamien"}},
    {"mode.en", {L"English", L"English", L"Anglais"}},
    {"mode.enfr", {L"Anh · Pháp", L"EN · FR", L"EN · FR"}},
    {"hint", {L"Bấm {0} để chuyển", L"Press {0} to switch", L"{0} pour basculer"}},

    // ---- main window: navigation ----
    {"nav.general", {L"Chung", L"General", L"Général"}},
    {"nav.auto", {L"Tự chuyển", L"Auto-switch", L"Bascule auto"}},
    {"nav.viet", {L"Gõ tiếng Việt", L"Vietnamese typing", L"Saisie vietnamienne"}},
    {"nav.emoji", {L"Emoji", L"Emoji", L"Emoji"}},
    {"nav.excluded", {L"Loại trừ", L"Excluded apps", L"Applications exclues"}},
    {"page.general", {L"Phím tắt, ngôn ngữ giao diện, đồng bộ và khởi động.", L"Shortcut, interface language, sync and startup.", L"Raccourci, langue de l'interface, synchronisation et démarrage."}},
    {"page.auto", {L"BaKey nhận ra từ tiếng Việt, tiếng Anh và tiếng Pháp ngay khi bạn gõ.", L"BaKey recognizes Vietnamese, English and French words as you type.", L"BaKey reconnaît les mots vietnamiens, anglais et français pendant la frappe."}},
    {"page.viet", {L"Kiểu gõ Telex và cách bỏ dấu.", L"Telex input and tone marks.", L"Saisie Telex et placement des tons."}},
    {"page.emoji", {L"Mở bảng emoji ở bất kỳ đâu bằng một phím tắt.", L"Open an emoji picker anywhere with a shortcut.", L"Ouvrez le sélecteur d'emoji n'importe où avec un raccourci."}},
    {"page.excluded", {L"Trong các ứng dụng này BaKey không gõ tiếng Việt và không tự chuyển (hợp với phần mềm điều khiển máy từ xa). Phím chuyển vẫn dùng được.",
                       L"In these apps BaKey doesn't type Vietnamese and doesn't auto-switch (handy for remote-desktop software). The switch shortcut still works.",
                       L"Dans ces applications, BaKey ne tape pas en vietnamien et ne bascule pas tout seul (pratique pour le bureau à distance). Le raccourci de bascule fonctionne toujours."}},
    {"sec.switch", {L"Chuyển ngôn ngữ", L"Switching", L"Bascule"}},
    {"sec.interface", {L"Giao diện", L"Interface", L"Interface"}},
    {"sec.app", {L"Ứng dụng", L"App", L"Application"}},
    {"sec.languages", {L"Ngôn ngữ", L"Languages", L"Langues"}},
    {"sec.memory", {L"Ghi nhớ", L"Memory", L"Mémoire"}},
    {"sec.telex", {L"Telex", L"Telex", L"Telex"}},
    {"sec.spelling", {L"Chính tả", L"Spelling", L"Orthographe"}},

    // ---- General ----
    {"hotkey", {L"Phím chuyển ngôn ngữ", L"Switch shortcut", L"Raccourci de bascule"}},
    {"hotkey.d", {L"Chuyển giữa tiếng Việt và tiếng Anh/Pháp. Bấm vào ô để đặt phím khác.", L"Switches between Vietnamese and English/French. Click the box to record another one.", L"Passe du vietnamien à l'anglais/français. Cliquez sur la case pour en enregistrer un autre."}},
    {"beep", {L"Âm báo khi chuyển", L"Sound when switching", L"Son lors de la bascule"}},
    {"beep.d", {L"Một âm ngắn mỗi lần bấm phím chuyển: lên giọng khi sang tiếng Việt, xuống giọng khi ra khỏi tiếng Việt.", L"A short sound each time you press the shortcut: rising into Vietnamese, falling out of it.", L"Un son court à chaque bascule : montant vers le vietnamien, descendant en le quittant."}},
    {"uilang", {L"Ngôn ngữ giao diện", L"Interface language", L"Langue de l'interface"}},
    {"uilang.d", {L"Ngôn ngữ của menu và các cửa sổ BaKey.", L"The language of BaKey's menus and windows.", L"La langue des menus et des fenêtres de BaKey."}},
    {"uilang.auto", {L"Theo Windows", L"Same as Windows", L"Comme Windows"}},
    {"login", {L"Mở BaKey khi đăng nhập", L"Open BaKey at sign-in", L"Lancer BaKey à l'ouverture de session"}},
    {"login.d", {L"Tự mở BaKey mỗi khi bạn đăng nhập vào Windows.", L"BaKey starts each time you sign in to Windows.", L"BaKey démarre à chaque ouverture de session Windows."}},
    {"update", {L"Tự động cập nhật", L"Automatic updates", L"Mises à jour automatiques"}},
    {"update.d", {L"Mỗi ngày kiểm tra bản mới, tự tải về và cài khi bạn thoát hoặc tắt máy.", L"Checks for a new version every day, downloads it and installs it when you quit or shut down.", L"Recherche une nouvelle version chaque jour, la télécharge et l'installe quand vous quittez ou éteignez."}},
    {"guide", {L"Hướng dẫn", L"Getting started", L"Guide de démarrage"}},
    {"guide.d", {L"Xem lại bảng Telex và gõ thử.", L"See the Telex table again and try typing.", L"Revoir le tableau Telex et faire un essai."}},
    {"feedback", {L"Góp ý", L"Feedback", L"Avis"}},
    {"feedback.d", {L"Báo lỗi hoặc góp ý, trong trình duyệt.", L"Report a bug or suggest an idea, in your browser.", L"Signalez un bug ou proposez une idée, dans votre navigateur."}},
    {"about", {L"Giới thiệu", L"About", L"À propos"}},
    {"btn.open", {L"Mở", L"Open", L"Ouvrir"}},
    {"btn.send", {L"Gửi góp ý…", L"Send…", L"Envoyer…"}},
    {"btn.view", {L"Xem", L"View", L"Afficher"}},

    // ---- Auto-switch ----
    {"auto", {L"Tự chuyển ngôn ngữ", L"Auto-switch languages", L"Bascule automatique"}},
    {"auto.d", {L"Gõ một từ tiếng Anh hay tiếng Pháp khi đang ở tiếng Việt (hoặc ngược lại), BaKey tự sửa từ đó và chuyển. Bấm Xoá ngay sau đó để hoàn tác.",
                L"Type an English or French word while in Vietnamese (or the other way round): BaKey fixes that word and switches. Press Backspace right after to undo.",
                L"Tapez un mot anglais ou français en mode vietnamien (ou l'inverse) : BaKey corrige le mot et bascule. Retour arrière juste après pour annuler."}},
    {"french", {L"Nhận ra tiếng Pháp", L"Recognize French", L"Reconnaître le français"}},
    {"french.d", {L"Từ tiếng Pháp (dans, mais, très…) được giữ nguyên, không bị bỏ dấu Telex. Dấu tiếng Pháp gõ bằng phím chết của bàn phím US-International.",
                  L"French words (dans, mais, très…) stay as typed instead of getting Telex marks. French accents come from the US-International dead keys.",
                  L"Les mots français (dans, mais, très…) restent tels quels, sans accents Telex. Les accents se tapent avec les touches mortes du clavier US-International."}},
    {"nav.accents", {L"Dấu", L"Accents", L"Accents"}},
    {"page.accents", {L"Giữ một chữ cái để chọn dấu của nó: é, è, ç, ñ… Như trên Mac, ở mọi ứng dụng.",
                      L"Hold a letter to pick one of its accents: é, è, ç, ñ… Like on a Mac, in every app.",
                      L"Maintenez une lettre pour choisir un de ses accents : é, è, ç, ñ… Comme sur Mac, dans toutes les applications."}},
    {"acc.hero.title", {L"Giữ phím, rồi chọn", L"Hold, then pick", L"Maintenez, puis choisissez"}},
    {"acc.hold", {L"giữ", L"hold", L"maintenir"}},
    {"acc.hero", {L"Bảng dấu hiện ra ngay trên con trỏ chữ.", L"The panel opens right above the text cursor.", L"Le panneau s'ouvre juste au-dessus du curseur."}},
    {"sec.acc.how", {L"Cách dùng", L"How it works", L"Mode d'emploi"}},
    {"acc.how1", {L"1. Giữ một chữ cái", L"1. Hold a letter", L"1. Maintenez une lettre"}},
    {"acc.how1.d", {L"Giữ e, a, c, o, u, i, n, y, s, z, l hoặc d. Chữ hoa cũng được: giữ Shift để có É, Ç…",
                    L"Hold e, a, c, o, u, i, n, y, s, z, l or d. Capitals work too: with Shift you get É, Ç…",
                    L"Maintenez e, a, c, o, u, i, n, y, s, z, l ou d. Les majuscules aussi : avec Maj, vous obtenez É, Ç…"}},
    {"acc.how2", {L"2. Chọn dấu", L"2. Pick an accent", L"2. Choisissez l'accent"}},
    {"acc.how2.d", {L"Bấm số hiện dưới dấu (1\u00a0đến\u00a09, rồi\u00a00), hoặc dùng ← → rồi Enter, hoặc bấm chuột. Chữ cái được thay bằng dấu bạn chọn.",
                    L"Press the number under it (1\u00a0to\u00a09, then\u00a00), or use ← → then Enter, or click it. The letter is replaced by your choice.",
                    L"Tapez le chiffre affiché dessous (1\u00a0à\u00a09, puis\u00a00), ou utilisez ← → puis Entrée, ou cliquez. La lettre est remplacée par votre choix."}},
    {"acc.how3", {L"3. Hoặc cứ gõ tiếp", L"3. Or keep typing", L"3. Ou continuez à taper"}},
    {"acc.how3.d", {L"Esc đóng bảng. Phím khác cũng đóng bảng và được gõ bình thường. Khi gõ tiếng Việt, ă ơ ư đ đi qua Telex để từ vẫn đúng.",
                    L"Esc closes the panel. Any other key closes it and is typed as usual. In Vietnamese mode, ă ơ ư đ go through Telex so the word stays right.",
                    L"Échap ferme le panneau. Toute autre touche le ferme et s'écrit normalement. En mode vietnamien, ă ơ ư đ passent par Telex pour que le mot reste correct."}},
    {"sec.settings", {L"Cài đặt", L"Settings", L"Réglages"}},
    // ---- BaKey: text shortcuts ----
    {"nav.shortcuts", {L"Gõ tắt", L"Text shortcuts", L"Raccourcis"}},
    {"page.shortcuts", {L"Gõ chữ viết tắt rồi bấm Dấu cách: BaKey thay nó bằng cả câu, ở mọi ứng dụng. Ví dụ: tl → trả lời.",
                        L"Type an abbreviation, then Space: BaKey replaces it with the full text, in every app. For example: btw → by the way.",
                        L"Tapez une abréviation puis Espace : BaKey la remplace par le texte complet, dans toutes les applications. Par exemple : mtn → maintenant."}},
    {"sc.on", {L"Dùng gõ tắt", L"Use text shortcuts", L"Activer les raccourcis"}},
    {"sc.on.d", {L"Bấm Backspace hai lần ngay sau đó để lấy lại chữ viết tắt.", L"Press Backspace twice right after to get the abbreviation back.",
                 L"Appuyez deux fois sur Retour arrière juste après pour retrouver l'abréviation."}},
    {"sec.sc.new", {L"Thêm gõ tắt", L"New shortcut", L"Nouveau raccourci"}},
    {"sc.key.cue", {L"Viết tắt (vd. tl)", L"Abbreviation (e.g. btw)", L"Abréviation (ex. mtn)"}},
    {"sc.text.cue", {L"Thay bằng (vd. trả lời)", L"Replace with (e.g. by the way)", L"Remplacer par (ex. maintenant)"}},
    {"sc.add", {L"Thêm", L"Add", L"Ajouter"}},
    {"sec.sc.list", {L"Gõ tắt của bạn ({0})", L"Your shortcuts ({0})", L"Vos raccourcis ({0})"}},
    {"sec.sc.list.edit", {L"Gõ tắt của bạn ({0}) · bấm vào để sửa", L"Your shortcuts ({0}) · click one to change it", L"Vos raccourcis ({0}) · cliquez pour modifier"}},
    {"sc.empty", {L"Chưa có gõ tắt nào.", L"No shortcuts yet.", L"Aucun raccourci pour l'instant."}},
    {"sc.empty.d", {L"Thêm một gõ tắt ở trên, ví dụ tl → trả lời.", L"Add one above, for example btw → by the way.", L"Ajoutez-en un ci-dessus, par exemple mtn → maintenant."}},
    {"sc.remove", {L"Xoá {0}", L"Remove {0}", L"Supprimer {0}"}},
    {"sc.try.d", {L"Gõ một chữ viết tắt rồi bấm Dấu cách.", L"Type an abbreviation, then Space.", L"Tapez une abréviation puis Espace."}},
    {"sec.acc.try", {L"Thử ngay", L"Try it", L"Essayez"}},
    {"acc.try", {L"Ô thử", L"Test field", L"Zone d'essai"}},
    {"acc.try.d", {L"Bấm vào ô, giữ phím E rồi bấm 2.", L"Click the field, hold E, then press 2.", L"Cliquez dans la zone, maintenez E puis tapez 2."}},
    {"sec.acc.letters", {L"Các chữ có dấu", L"Letters with accents", L"Lettres accentuées"}},
    {"onb.accent.title", {L"Dấu bằng cách giữ phím", L"Accents by holding a key", L"Accents par appui long"}},
    {"onb.accent.body", {L"Cần é, ç hay ñ? Giữ chữ cái đó: một bảng hiện ra với các dấu của nó. Bấm số (1\u00a0đến\u00a09, rồi\u00a00), dùng mũi tên hoặc bấm chuột để chọn.",
                         L"Need é, ç or ñ? Hold the letter: a panel shows its accents. Press a number (1\u00a0to\u00a09, then\u00a00), use the arrows or click to pick one.",
                         L"Besoin de é, ç ou ñ ? Maintenez la lettre : un panneau affiche ses accents. Tapez un chiffre (1\u00a0à\u00a09, puis\u00a00), utilisez les flèches ou cliquez pour choisir."}},
    {"onb.accent.try", {L"Thử: giữ phím E, rồi bấm 2", L"Try it: hold E, then press 2", L"Essayez : maintenez E, puis tapez 2"}},
    {"onb.accent.where", {L"Bật, tắt hoặc đổi thời gian giữ trong Cài đặt → Dấu.", L"Turn it on or off, or change the hold time, in Settings → Accents.", L"Activez-le, désactivez-le ou changez la durée d'appui dans Réglages → Accents."}},
    {"onb.accent.off", {L"Tính năng đang tắt. Bật lại trong Cài đặt → Dấu.", L"It's turned off. Turn it on in Settings → Accents.", L"La fonction est désactivée. Réactivez-la dans Réglages → Accents."}},
    {"fracc", {L"Tự thêm dấu tiếng Pháp", L"Add French accents automatically", L"Accents français automatiques"}},
    {"fracc.d", {L"Gõ “tres” thành “très”, “deja” thành “déjà”. Từ có hai cách viết (a/à, ou/où) được giữ nguyên. Bấm Backspace hai lần ngay sau để bỏ.",
                 L"Type “tres”, get “très”; “deja” becomes “déjà”. Words with two spellings (a/à, ou/où) stay as typed. Press Backspace twice right after to undo.",
                 L"Tapez « tres », obtenez « très » ; « deja » devient « déjà ». Les mots à deux orthographes (a/à, ou/où) restent tels quels. Deux fois Retour arrière juste après pour annuler."}},
    {"accent", {L"Giữ phím để chọn dấu", L"Hold a key for accents", L"Appui long pour les accents"}},
    {"accent.d", {L"Tắt: giữ một phím thì chữ lặp lại như thường lệ.",
                  L"Off: holding a key repeats the letter, as usual.",
                  L"Désactivé : maintenir une touche répète la lettre, comme d'habitude."}},
    {"accentms", {L"Thời gian giữ", L"Hold time", L"Durée de l'appui"}},
    {"accentms.d", {L"Giữ phím bao lâu thì bảng dấu hiện ra.", L"How long to hold a letter before the accents show.", L"Durée pendant laquelle maintenir la lettre avant que les accents s'affichent."}},
    {"accentms.n", {L"{0} ms", L"{0} ms", L"{0} ms"}},
    {"pause", {L"Tạm dừng 5 giây", L"Pause for 5 seconds", L"Pause de 5 secondes"}},
    {"pause.d", {L"Khi bạn tự bấm chuyển, BaKey không tự chuyển trong 5 giây, để giữ đúng lựa chọn của bạn.", L"After you switch by hand, BaKey doesn't auto-switch for 5 seconds, to keep your choice.", L"Après une bascule manuelle, BaKey ne bascule plus tout seul pendant 5 secondes, pour respecter votre choix."}},
    {"smart", {L"Nhớ theo ứng dụng", L"Remember per app", L"Mémoriser par application"}},
    {"smart.d", {L"Nhớ bạn dùng ngôn ngữ nào ở mỗi ứng dụng và tự chuyển lại khi bạn quay về.", L"Remembers the language you use in each app and goes back to it when you return.", L"Retient la langue utilisée dans chaque application et la reprend quand vous y revenez."}},
    {"site", {L"Nhớ theo trang web", L"Remember per website", L"Mémoriser par site web"}},
    {"site.d", {L"Trong Chrome, Edge, Brave, Vivaldi, Opera, Firefox: nhớ ngôn ngữ cho từng trang. Chỉ đọc địa chỉ tab đang mở, ngay trên máy bạn.",
                L"In Chrome, Edge, Brave, Vivaldi, Opera and Firefox: remembers the language of each website. Only the open tab's address is read, on your computer.",
                L"Dans Chrome, Edge, Brave, Vivaldi, Opera et Firefox : retient la langue de chaque site. Seule l'adresse de l'onglet ouvert est lue, sur votre ordinateur."}},
    {"chat", {L"Nhớ theo cuộc trò chuyện", L"Remember per conversation", L"Mémoriser par conversation"}},
    {"chat.d", {L"Trong WhatsApp, Telegram, Messenger, Discord, Slack, Teams…: nhớ ngôn ngữ bạn dùng với từng người. Tên của họ không được lưu lại.",
                L"In WhatsApp, Telegram, Messenger, Discord, Slack, Teams…: remembers the language you use with each person. Their names are not stored.",
                L"Dans WhatsApp, Telegram, Messenger, Discord, Slack, Teams… : retient la langue utilisée avec chaque personne. Leur nom n'est pas enregistré."}},

    // ---- Vietnamese typing ----
    {"style", {L"Kiểu gõ", L"Input style", L"Méthode de saisie"}},
    {"style.d", {L"Telex: [ ra ơ, ] ra ư, w ra ư. Đơn giản 1: [ ] là dấu ngoặc, w đứng riêng vẫn là w. Đơn giản 2: [ ] là dấu ngoặc, w vẫn ra ư.",
                 L"Telex: [ gives ơ, ] gives ư, w gives ư. Simple 1: [ ] are brackets, w alone stays w. Simple 2: [ ] are brackets, w still gives ư.",
                 L"Telex : [ donne ơ, ] donne ư, w donne ư. Simple 1 : [ ] sont des crochets, w seul reste w. Simple 2 : [ ] sont des crochets, w donne toujours ư."}},
    {"style.0", {L"Telex", L"Telex", L"Telex"}},
    {"style.1", {L"Telex đơn giản 1", L"Simple Telex 1", L"Telex simple 1"}},
    {"style.2", {L"Telex đơn giản 2", L"Simple Telex 2", L"Telex simple 2"}},
    {"mark", {L"Đặt dấu", L"Tone placement", L"Position du ton"}},
    {"mark.d", {L"Vị trí dấu thanh với oa, oe, uy: kiểu mới (hoà, thuý) hoặc kiểu cũ (hòa, thúy).", L"Where the tone goes on oa, oe, uy: new style (hoà, thuý) or old style (hòa, thúy).", L"Place du ton sur oa, oe, uy : style moderne (hoà, thuý) ou ancien (hòa, thúy)."}},
    {"spell", {L"Kiểm tra chính tả", L"Spell check", L"Vérification orthographique"}},
    {"spell.d", {L"Chỉ bỏ dấu khi từ đang gõ đúng quy tắc chính tả tiếng Việt.", L"Only adds marks when the word follows Vietnamese spelling rules.", L"N'ajoute les accents que si le mot respecte l'orthographe vietnamienne."}},
    {"restore", {L"Trả lại phím khi sai", L"Restore keys when wrong", L"Rendre les touches si erroné"}},
    {"restore.d", {L"Gõ xong một từ sai chính tả tiếng Việt, BaKey trả lại đúng các phím bạn đã gõ.", L"When a finished word isn't valid Vietnamese, BaKey gives back exactly the keys you typed.", L"Quand un mot terminé n'est pas du vietnamien valide, BaKey rend exactement les touches tapées."}},
    {"teen", {L"Chính tả teencode", L"Teencode spelling", L"Orthographe teencode"}},
    {"teen.d", {L"Giữ các từ kiểu chat như zui zẻ, zậy, dzô, gòy, thík. Chỉ những từ quen thuộc, nên zero, look vẫn giữ nguyên.",
                L"Keeps chat-style words like zui zẻ, zậy, dzô, gòy, thík. Only well-known ones, so zero or look stay as typed.",
                L"Garde les mots de style chat comme zui zẻ, zậy, dzô, gòy, thík. Seulement les plus courants : zero ou look restent intacts."}},

    // ---- Emoji ----
    {"emoji", {L"Bảng emoji", L"Emoji picker", L"Sélecteur d'emoji"}},
    {"emoji.d", {L"Tìm bằng tiếng Việt hoặc tiếng Anh, gõ Telex vẫn được: \"ngựa\", \"horse\" đều ra 🐴. Enter để chèn, Esc để đóng.",
                 L"Search in Vietnamese or English, Telex works too: \"ngựa\" and \"horse\" both give 🐴. Enter inserts, Esc closes.",
                 L"Recherche en vietnamien ou en anglais, Telex compris : « ngựa » et « horse » donnent 🐴. Entrée insère, Échap ferme."}},
    {"emojikey", {L"Phím mở bảng emoji", L"Emoji shortcut", L"Raccourci emoji"}},
    {"emojikey.d", {L"Một phím kèm Ctrl, Alt hoặc Win, ví dụ Ctrl+Alt+E.", L"A key with Ctrl, Alt or Win, for example Ctrl+Alt+E.", L"Une touche avec Ctrl, Alt ou Win, par exemple Ctrl+Alt+E."}},

    // ---- Excluded apps ----
    {"excl.add", {L"Thêm ứng dụng", L"Add an app", L"Ajouter une appli"}},
    {"excl.defaults", {L"Mặc định", L"Defaults", L"Par défaut"}},
    {"excl.remove", {L"Bỏ {0}", L"Remove {0}", L"Retirer {0}"}},
    {"excl.other", {L"Chọn ứng dụng khác…", L"Choose another app…", L"Choisir une autre application…"}},
    {"excl.filetype", {L"Ứng dụng", L"Applications", L"Applications"}},
    {"excl.pick_title", {L"Chọn ứng dụng mà BaKey không gõ tiếng Việt", L"Choose apps where BaKey won't type Vietnamese", L"Choisissez les applications où BaKey ne tape pas en vietnamien"}},
    {"excl.pick_ok", {L"Thêm", L"Add", L"Ajouter"}},
    {"excl.empty", {L"Chưa có ứng dụng nào được loại trừ.", L"No excluded apps yet.", L"Aucune application exclue pour l'instant."}},

    // ---- controls ----
    {"on", {L"Bật", L"On", L"Activé"}},
    {"off", {L"Tắt", L"Off", L"Désactivé"}},
    {"key.space", {L"Space", L"Space", L"Espace"}},
    {"key.enter", {L"Enter", L"Enter", L"Entrée"}},
    {"key.shift", {L"Shift", L"Shift", L"Maj"}},

    // ---- shortcut recorder ----
    {"rec.recording", {L"Bấm phím tắt…", L"Press keys…", L"Appuyez…"}},
    {"rec.none", {L"Chưa đặt", L"Not set", L"Non défini"}},

    // ---- onboarding ----
    {"onb.tagline", {L"Gõ tiếng Việt, tự chuyển sang tiếng Anh và tiếng Pháp cho bạn.", L"Type Vietnamese; BaKey switches to English and French for you.", L"Tapez en vietnamien, BaKey bascule vers l'anglais et le français pour vous."}},
    {"onb.step", {L"Bước {0}/{1}", L"Step {0} of {1}", L"Étape {0} sur {1}"}},
    {"onb.welcome.title", {L"BaKey dùng kiểu gõ Telex", L"BaKey uses Telex", L"BaKey utilise Telex"}},
    {"onb.welcome.body", {L"Telex là kiểu gõ tiếng Việt phổ biến nhất. Bạn cứ gõ tiếng Anh, tiếng Pháp bình thường: BaKey tự nhận ra và không bỏ dấu nhầm.",
                          L"Telex is the most common way to type Vietnamese. Type English and French as usual: BaKey recognizes them and doesn't add marks by mistake.",
                          L"Telex est la façon la plus répandue de taper le vietnamien. Tapez l'anglais et le français normalement : BaKey les reconnaît et n'ajoute pas d'accents par erreur."}},
    {"tone.s", {L"sắc", L"rising", L"montant"}},
    {"tone.f", {L"huyền", L"falling", L"descendant"}},
    {"tone.r", {L"hỏi", L"dipping", L"interrogatif"}},
    {"tone.x", {L"ngã", L"broken", L"retombant"}},
    {"tone.j", {L"nặng", L"heavy", L"lourd"}},
    {"tone.z", {L"xoá dấu", L"remove", L"retirer"}},
    {"onb.practice.title", {L"Gõ thử", L"Try it", L"Essayez"}},
    {"onb.practice.vi", {L"Gõ đúng các phím bên dưới, kể cả tiếng Anh. BaKey bỏ dấu cho tiếng Việt và để nguyên tiếng Anh.",
                         L"Type exactly the keys below, English words included. BaKey adds the Vietnamese marks and leaves English alone.",
                         L"Tapez exactement les touches ci-dessous, mots anglais compris. BaKey ajoute les accents vietnamiens et laisse l'anglais tel quel."}},
    {"onb.practice.en", {L"Bạn đang ở tiếng Anh: bấm {0} để sang tiếng Việt, rồi gõ các phím bên dưới.", L"You're in English: press {0} to switch to Vietnamese, then type the keys below.", L"Vous êtes en anglais : appuyez sur {0} pour passer au vietnamien, puis tapez les touches ci-dessous."}},
    {"onb.type", {L"Gõ", L"Type", L"Tapez"}},
    {"onb.hotkey.title", {L"Phím chuyển ngôn ngữ", L"Switch shortcut", L"Raccourci de bascule"}},
    {"onb.hotkey.body", {L"BaKey tự chuyển khi bạn gõ lẫn các ngôn ngữ. Khi muốn tự chuyển, bấm phím tắt này. Bấm vào ô để đổi phím.",
                         L"BaKey switches by itself when you mix languages. To switch yourself, press this shortcut. Click the box to change it.",
                         L"BaKey bascule tout seul quand vous mélangez les langues. Pour basculer vous-même, utilisez ce raccourci. Cliquez sur la case pour le changer."}},
    {"onb.now", {L"Đang gõ: {0}", L"Now typing: {0}", L"Saisie actuelle : {0}"}},
    {"onb.emoji.body", {L"Bấm một phím tắt để mở bảng emoji ở giữa màn hình. Tìm bằng tiếng Việt hay tiếng Anh đều được: \"ngựa\" hay \"horse\" đều ra 🐴.",
                        L"Press a shortcut to open the emoji picker in the middle of the screen. Search in Vietnamese or English: \"ngựa\" or \"horse\" both give 🐴.",
                        L"Un raccourci ouvre le sélecteur d'emoji au centre de l'écran. Cherchez en vietnamien ou en anglais : « ngựa » ou « horse » donnent 🐴."}},
    {"onb.optional", {L"không bắt buộc", L"optional", L"facultatif"}},
    {"onb.emoji.on", {L"Bật bảng emoji", L"Turn on the emoji picker", L"Activer le sélecteur d'emoji"}},
    {"onb.emoji.hint", {L"Bấm một phím kèm Ctrl, Alt hoặc Win, ví dụ Ctrl+Alt+E.", L"Press a key with Ctrl, Alt or Win, for example Ctrl+Alt+E.", L"Appuyez sur une touche avec Ctrl, Alt ou Win, par exemple Ctrl+Alt+E."}},
    {"onb.back", {L"Quay lại", L"Back", L"Retour"}},
    {"onb.start", {L"Bắt đầu", L"Get started", L"Commencer"}},
    {"onb.next", {L"Tiếp tục", L"Continue", L"Continuer"}},
    {"onb.done", {L"Xong", L"Done", L"Terminé"}},

    // ---- About / Acknowledgements ----
    {"about.title", {L"Giới thiệu BaKey", L"About BaKey", L"À propos de BaKey"}},
    {"about.version", {L"Phiên bản {0}", L"Version {0}", L"Version {0}"}},
    {"about.tagline", {L"Gõ tiếng Việt, tiếng Anh và tiếng Pháp", L"Vietnamese, English and French typing", L"Saisie vietnamienne, anglaise et française"}},
    {"about.made", {L"Tạo bởi ", L"Made by ", L"Créé par "}},
    {"about.fork", {L"Bản ba ngôn ngữ của ", L"Trilingual fork of ", L"Version trilingue de "}},
    {"about.fork_by", {L" (Tony Dinh)", L" by Tony Dinh", L", par Tony Dinh"}},
    {"about.based", {L"Dựa trên ", L"Based on ", L"Basé sur "}},
    {"about.based_by", {L" của Tuyen Mai", L" by Tuyen Mai", L", de Tuyen Mai"}},
    {"about.license", {L"Mã nguồn mở theo giấy phép GPL-3.0", L"Open source under the GPL-3.0 license", L"Open source sous licence GPL-3.0"}},
    {"about.ack", {L"Ghi nhận", L"Acknowledgements", L"Remerciements"}},
    {"ack.code", {L"Mã nguồn", L"Code", L"Code source"}},
    {"ack.code.d", {L"BaKey dùng mã nguồn của:", L"BaKey uses code from:", L"BaKey utilise le code de :"}},
    {"ack.words", {L"Dữ liệu từ ngữ", L"Word data", L"Données lexicales"}},
    {"ack.words.d", {L"BaKey tự chuyển ngôn ngữ nhờ thống kê từ ngữ đếm từ các nguồn này. Trong ứng dụng chỉ có số liệu thống kê, không có văn bản nào.",
                     L"BaKey auto-switches thanks to word statistics counted from these sources. The app holds only statistics, no text.",
                     L"BaKey bascule automatiquement grâce à des statistiques de mots tirées de ces sources. L'application ne contient que des statistiques, aucun texte."}},
    {"ack.test", {L"Dữ liệu kiểm thử", L"Test data", L"Données de test"}},
    {"ack.test.d", {L"Chỉ dùng để đo và cải thiện độ chính xác, không có trong ứng dụng.", L"Used only to measure and improve accuracy; not in the app.", L"Servent uniquement à mesurer et améliorer la précision ; absentes de l'application."}},

    // ---- typing log ----
    {"log.title", {L"Nhật ký gõ", L"Typing log", L"Journal de frappe"}},
    {"log.summary", {L"Hôm nay: {0} lần chuyển tay, {1} lần tự chuyển", L"Today: {0} manual switches, {1} auto-switches", L"Aujourd'hui : {0} bascules manuelles, {1} automatiques"}},
    {"log.words", {L"Từ đã gõ", L"Words typed", L"Mots tapés"}},
    {"log.manual", {L"Chuyển tay", L"Manual switches", L"Bascules manuelles"}},
    {"log.auto", {L"Tự chuyển", L"Auto-switches", L"Bascules auto"}},
    {"log.vi2en", {L"    Tiếng Việt → Anh (cả từ)", L"    Vietnamese → English (whole word)", L"    Vietnamien → anglais (mot entier)"}},
    {"log.en2vi", {L"    Anh → Tiếng Việt (cả từ)", L"    English → Vietnamese (whole word)", L"    Anglais → vietnamien (mot entier)"}},
    {"log.double", {L"    Gõ dấu hai lần → Anh", L"    Mark key typed twice → English", L"    Touche d'accent doublée → anglais"}},
    {"log.undo", {L"Hoàn tác bằng Xoá", L"Undone with Backspace", L"Annulées par Retour arrière"}},
    {"log.context", {L"Đổi theo ứng dụng / trang web", L"Changed by app / website", L"Changements par appli / site"}},
    {"log.rate", {L"Chuyển tay mỗi 100 từ", L"Manual switches per 100 words", L"Bascules manuelles pour 100 mots"}},
    {"log.today", {L"Hôm nay", L"Today", L"Aujourd'hui"}},
    {"log.7days", {L"7 ngày", L"7 days", L"7 jours"}},
    {"log.all", {L"Tất cả", L"All time", L"Total"}},
    {"log.keys", {L"Ghi lại phím gõ của từng từ", L"Record each word's keys", L"Enregistrer les touches de chaque mot"}},
    {"log.keys.d", {L"Mặc định tắt. Không ghi trong ô mật khẩu, trình quản lý mật khẩu và Terminal.\nTerminal tích hợp trong IDE (VS Code, Cursor…) không được nhận biết, nên mật khẩu gõ ở đó có thể bị ghi.",
                    L"Off by default. Never recorded in password fields, password managers or Terminal.\nTerminals inside IDEs (VS Code, Cursor…) aren't detected, so passwords typed there may be recorded.",
                    L"Désactivé par défaut. Rien n'est enregistré dans les champs de mot de passe, les gestionnaires de mots de passe ni le Terminal.\nLes terminaux intégrés aux IDE (VS Code, Cursor…) ne sont pas détectés : un mot de passe tapé là peut être enregistré."}},
    {"log.recent", {L"Sự kiện gần đây", L"Recent events", L"Événements récents"}},
    {"log.col.time", {L"Thời gian", L"Time", L"Heure"}},
    {"log.col.place", {L"Ứng dụng / trang", L"App / site", L"Appli / site"}},
    {"log.col.event", {L"Sự kiện", L"Event", L"Événement"}},
    {"log.col.detail", {L"Chi tiết", L"Details", L"Détails"}},
    {"log.refresh", {L"Làm mới", L"Refresh", L"Actualiser"}},
    {"log.open", {L"Mở file log", L"Open log file", L"Ouvrir le fichier"}},
    {"log.clear", {L"Xoá log…", L"Clear log…", L"Effacer…"}},
    {"log.clear.title", {L"Xoá toàn bộ nhật ký gõ?", L"Clear the whole typing log?", L"Effacer tout le journal de frappe ?"}},
    {"log.clear.body", {L"Số liệu thống kê và file log sẽ bị xoá.", L"The statistics and the log file will be deleted.", L"Les statistiques et le fichier journal seront supprimés."}},
    {"log.lang.vi", {L"Tiếng Việt", L"Vietnamese", L"vietnamien"}},
    {"log.lang.en", {L"Anh", L"English", L"anglais"}},
    {"log.word.vi", {L"Từ (Việt)", L"Word (VI)", L"Mot (VI)"}},
    {"log.word.en", {L"Từ (Anh)", L"Word (EN)", L"Mot (EN)"}},
    {"log.ev.auto", {L"Tự chuyển → {0}", L"Auto-switch → {0}", L"Bascule auto → {0}"}},
    {"log.rule.vi2en", {L"từ tiếng Anh gõ khi đang ở Tiếng Việt", L"English word typed in Vietnamese", L"mot anglais tapé en vietnamien"}},
    {"log.rule.en2vi", {L"từ tiếng Việt gõ khi đang ở Anh", L"Vietnamese word typed in English", L"mot vietnamien tapé en anglais"}},
    {"log.rule.double", {L"gõ dấu hai lần", L"mark key typed twice", L"touche d'accent doublée"}},
    {"log.ev.manual", {L"Chuyển tay → {0}", L"Manual switch → {0}", L"Bascule manuelle → {0}"}},
    {"log.via.menu", {L"bằng menu", L"from the menu", L"par le menu"}},
    {"log.via.key", {L"bằng phím tắt", L"with the shortcut", L"par le raccourci"}},
    {"log.after_auto", {L", ngay sau tự chuyển", L", right after an auto-switch", L", juste après une bascule auto"}},
    {"log.ev.undo", {L"Hoàn tác → {0}", L"Undo → {0}", L"Annulation → {0}"}},
    {"log.undo.d", {L"bằng Xoá", L"with Backspace", L"par Retour arrière"}},
    {"log.ev.context", {L"Theo app/web → {0}", L"By app/site → {0}", L"Par appli/site → {0}"}},

    // ---- updater (Updater.cpp) ----
    {"upd.dl_fail", {L"Không tải được bản cập nhật.", L"Couldn't download the update.", L"Impossible de télécharger la mise à jour."}},
    {"upd.size", {L"File tải về không đúng kích thước.", L"The downloaded file has the wrong size.", L"Le fichier téléchargé n'a pas la bonne taille."}},
    {"upd.sig", {L"File tải về không phải là bộ cài BaKey.", L"The downloaded file isn't a BaKey installer.", L"Le fichier téléchargé n'est pas un programme d'installation de BaKey."}},
    {"upd.write", {L"Không ghi được file cập nhật.", L"Couldn't save the update file.", L"Impossible d'enregistrer le fichier de mise à jour."}},
    {"upd.check_fail", {L"Không kiểm tra được cập nhật. Kiểm tra kết nối mạng rồi thử lại.", L"Couldn't check for updates. Check your network connection and try again.", L"Impossible de rechercher les mises à jour. Vérifiez votre connexion réseau et réessayez."}},
    {"upd.latest", {L"Bạn đang dùng bản mới nhất ({0}).", L"You have the latest version ({0}).", L"Vous avez la dernière version ({0})."}},
    {"upd.found", {L"Đã có bản {0}", L"Version {0} is available", L"La version {0} est disponible"}},
    {"upd.current", {L"Bạn đang dùng {0}.", L"You have {0}.", L"Vous avez la version {0}."}},
    {"upd.will", {L"BaKey sẽ tải về, cài đặt và tự mở lại.", L"BaKey will download it, install it and reopen.", L"BaKey va la télécharger, l'installer et redémarrer."}},
    {"upd.install", {L"Cài đặt", L"Install", L"Installer"}},
    {"upd.later", {L"Để sau", L"Later", L"Plus tard"}},
    {"upd.run_fail", {L"Không chạy được trình cài đặt.", L"Couldn't run the installer.", L"Impossible de lancer le programme d'installation."}},

    // ---- crash reports (CrashReporter.cpp) ----
    {"crash.main", {L"BaKey vừa bị thoát đột ngột", L"BaKey quit unexpectedly", L"BaKey s'est fermé de manière inattendue"}},
    {"crash.body", {L"Gửi báo cáo lỗi để sửa lỗi này? Báo cáo chỉ có thông tin kỹ thuật: vị trí lỗi trong mã, phiên bản ứng dụng và Windows. Không có chữ bạn đã gõ.",
                    L"Send a crash report so this can be fixed? It holds only technical details: where the error is in the code and the app and Windows versions. Nothing you typed.",
                    L"Envoyer un rapport d'erreur pour corriger ce problème ? Il ne contient que des informations techniques : l'endroit de l'erreur dans le code, les versions de l'application et de Windows. Rien de ce que vous avez tapé."}},
    {"crash.send", {L"Gửi báo cáo", L"Send report", L"Envoyer le rapport"}},
    {"crash.dont", {L"Không gửi", L"Don't send", L"Ne pas envoyer"}},
    {"crash.always", {L"Luôn gửi, không hỏi lại", L"Always send, don't ask again", L"Toujours envoyer sans demander"}},
    // BaKey: words learned from corrections (LearnedWords.h)
    {"sec.learn", {L"Từ bạn sửa", L"Words you correct", L"Mots que vous corrigez"}},
    {"learn", {L"Học từ bạn sửa", L"Learn from your corrections", L"Apprendre de vos corrections"}},
    {"learn.d", {L"Bấm Xoá hai lần để hoàn tác một lần tự chuyển rồi gõ tiếp: BaKey ghi nhớ. Sau 2 lần với cùng một từ, BaKey không đổi từ đó nữa.",
                 L"Press Backspace twice to undo an automatic switch, then keep typing: BaKey takes note. After 2 times on the same word, BaKey stops changing it.",
                 L"Appuyez deux fois sur Retour arrière pour annuler une bascule automatique, puis continuez : BaKey le note. Après 2 fois sur le même mot, BaKey ne le change plus."}},
    {"sec.learn.list", {L"Từ đã học ({0})", L"Learned words ({0})", L"Mots appris ({0})"}},
    {"learn.vi", {L"Luôn giữ tiếng Việt: {0}", L"Always stays Vietnamese: {0}", L"Reste toujours en vietnamien : {0}"}},
    {"learn.typed", {L"Luôn giữ như đã gõ, không chuyển sang tiếng Việt", L"Always stays as typed, never turned Vietnamese", L"Reste toujours tel que tapé, jamais converti en vietnamien"}},
    {"learn.empty", {L"Chưa học từ nào.", L"Nothing learned yet.", L"Aucun mot appris pour l'instant."}},
    {"learn.empty.d", {L"Ví dụ: bạn gõ dans, BaKey đổi thành dán, bạn bấm Xoá hai lần rồi gõ tiếp. Lần thứ hai, BaKey học từ này.",
                       L"For example: you type dans, BaKey makes it dán, you press Backspace twice and go on. The second time, BaKey learns the word.",
                       L"Par exemple : vous tapez dans, BaKey écrit dán, vous appuyez deux fois sur Retour arrière et continuez. La deuxième fois, BaKey apprend le mot."}},
    {"learn.remove", {L"Quên {0}", L"Forget {0}", L"Oublier {0}"}},
    {"learn.clear", {L"Quên tất cả", L"Forget everything", L"Tout oublier"}},
    {"learn.clear.d", {L"Xoá các từ đã học và các lần sửa đang đếm.", L"Removes the learned words and the corrections being counted.",
                       L"Efface les mots appris et les corrections en cours de comptage."}},
    {"learn.clear.btn", {L"Xoá hết", L"Clear all", L"Tout effacer"}},
    {"learn.clear.title", {L"Quên tất cả?", L"Forget everything?", L"Tout oublier ?"}},
    {"learn.clear.body", {L"BaKey sẽ quên mọi từ đã học. Không thể hoàn tác.", L"BaKey will forget every learned word. This can't be undone.",
                          L"BaKey va oublier tous les mots appris. Impossible d'annuler."}},
    // ---- settings sync and export (Sync.h, main window > General) ----
    {"sec.sync", {L"Đồng bộ và sao lưu", L"Sync and backup", L"Synchronisation et sauvegarde"}},
    {"sync", {L"Đồng bộ giữa các máy", L"Sync across your PCs", L"Synchroniser entre vos PC"}},
    {"sync.d", {L"Chọn một thư mục đã được đồng bộ (OneDrive, Dropbox, Google Drive…): BaKey lưu cài đặt và gõ tắt ở đó, và tự lấy về trên các máy khác của bạn.",
                L"Pick a folder that is already synced (OneDrive, Dropbox, Google Drive…): BaKey keeps your settings and text shortcuts there and picks them up on your other PCs.",
                L"Choisissez un dossier déjà synchronisé (OneDrive, Dropbox, Google Drive…) : BaKey y garde vos réglages et raccourcis, et les reprend tout seul sur vos autres PC."}},
    {"sync.on", {L"Đang đồng bộ với {0}", L"Syncing with {0}", L"Synchronisé avec {0}"}},
    {"sync.nofolder", {L"Không tìm thấy thư mục {0}. BaKey sẽ đồng bộ lại khi thư mục có mặt.", L"Can't find the folder {0}. BaKey will sync again once it is back.", L"Dossier {0} introuvable. BaKey synchronisera de nouveau dès qu'il sera là."}},
    {"sync.unreadable", {L"Không đọc được file BaKey-sync.txt trong {0}. BaKey sẽ thử lại.", L"Can't read BaKey-sync.txt in {0}. BaKey will try again.", L"Impossible de lire BaKey-sync.txt dans {0}. BaKey réessaiera."}},
    {"sync.unwritable", {L"Không ghi được vào {0}.", L"Can't write to {0}.", L"Impossible d'écrire dans {0}."}},
    {"sync.choose", {L"Chọn thư mục…", L"Choose folder…", L"Choisir un dossier…"}},
    {"sync.stop", {L"Ngừng", L"Stop", L"Arrêter"}},
    {"sync.started", {L"Cài đặt và gõ tắt của bạn được lưu trong {0}.\n\nTrên máy khác, mở BaKey và chọn cùng thư mục này.",
                      L"Your settings and text shortcuts are now kept in {0}.\n\nOn your other PC, open BaKey and choose this same folder.",
                      L"Vos réglages et raccourcis sont maintenant gardés dans {0}.\n\nSur votre autre PC, ouvrez BaKey et choisissez ce même dossier."}},
    {"sync.merged", {L"Đã lấy cài đặt và gõ tắt từ {0}. Gõ tắt của máy này được giữ lại và gộp vào.",
                     L"Settings and text shortcuts taken from {0}. This PC's shortcuts were kept and added to them.",
                     L"Réglages et raccourcis repris de {0}. Les raccourcis de ce PC sont gardés et ajoutés aux autres."}},
    {"sync.failed", {L"Không dùng được thư mục này: BaKey không đọc hoặc ghi được file đồng bộ ở đó.", L"This folder can't be used: BaKey can't read or write its sync file there.", L"Ce dossier ne peut pas servir : BaKey n'arrive pas à y lire ou écrire son fichier de synchronisation."}},
    {"export", {L"Xuất ra file", L"Export to a file", L"Exporter vers un fichier"}},
    {"export.d", {L"Một file văn bản chứa cài đặt và gõ tắt của bạn, để sao lưu hoặc chép sang máy khác.", L"A text file with your settings and text shortcuts, as a backup or to copy to another PC.", L"Un fichier texte avec vos réglages et raccourcis, pour une sauvegarde ou pour un autre PC."}},
    {"export.file", {L"BaKey-cai-dat.txt", L"BaKey-settings.txt", L"BaKey-reglages.txt"}},
    {"export.done", {L"Đã lưu vào {0}.", L"Saved to {0}.", L"Enregistré dans {0}."}},
    {"export.fail", {L"Không lưu được file.", L"Couldn't save the file.", L"Impossible d'enregistrer le fichier."}},
    {"import", {L"Nhập từ file", L"Import a file", L"Importer un fichier"}},
    {"import.d", {L"Lấy cài đặt từ một file đã xuất. Gõ tắt trong file được thêm vào gõ tắt của bạn.", L"Takes the settings of an exported file. Its text shortcuts are added to yours.", L"Reprend les réglages d'un fichier exporté. Ses raccourcis s'ajoutent aux vôtres."}},
    {"import.done", {L"Đã nhập: {0} cài đặt và {1} gõ tắt được thay đổi.", L"Imported: {0} settings and {1} text shortcuts changed.", L"Importé : {0} réglages et {1} raccourcis modifiés."}},
    {"import.fail", {L"File này không phải là file cài đặt của BaKey.", L"This isn't a BaKey settings file.", L"Ce fichier n'est pas un fichier de réglages BaKey."}},
    {"btn.export", {L"Xuất…", L"Export…", L"Exporter…"}},
    {"btn.import", {L"Nhập…", L"Import…", L"Importer…"}},
    {"file.text", {L"File văn bản", L"Text files", L"Fichiers texte"}},

};

static int _override = -1;

int setting() { int v = prefs::getInt(L"UILanguage", 0); return v >= 0 && v <= 3 ? v : 0; }
void setSetting(int value) { prefs::setInt(L"UILanguage", value); }
void overrideLang(int l) { _override = l; }

static Lang systemLang() {
    switch (PRIMARYLANGID(GetUserDefaultUILanguage())) {
    case LANG_VIETNAMESE: return VI;
    case LANG_FRENCH: return FR;
    default: return EN;
    }
}
Lang lang() {
    if (_override >= 0 && _override <= 2) return (Lang)_override;
    int s = setting();
    return s == 0 ? systemLang() : (Lang)(s - 1);
}

struct Key { size_t operator()(const char* s) const { size_t h = 1469598103934665603ULL; while (*s) { h ^= (unsigned char)*s++; h *= 1099511628211ULL; } return h; } };
struct Eq { bool operator()(const char* a, const char* b) const { return strcmp(a, b) == 0; } };
/// French typography: a no-break space before : ; ? ! and inside « », so a line never starts with them.
static std::wstring frenchSpaces(std::wstring s) {
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] != L' ') continue;
        wchar_t next = i + 1 < s.size() ? s[i + 1] : 0, prev = i ? s[i - 1] : 0;
        if (next == L':' || next == L';' || next == L'?' || next == L'!' || next == L'\u00BB' || prev == L'\u00AB') s[i] = L'\u00A0';
    }
    return s;
}
struct Entry { const wchar_t* text[3]; };
static const std::unordered_map<const char*, Entry, Key, Eq>& table() {
    static std::vector<std::wstring> french;   // the French texts with no-break spaces (the table points into it)
    static const std::unordered_map<const char*, Entry, Key, Eq> m = [] {   // built once (thread-safe static)
        std::unordered_map<const char*, Entry, Key, Eq> r;
        french.reserve(sizeof(ROWS) / sizeof(*ROWS));
        for (const Row& row : ROWS) { french.push_back(frenchSpaces(row.text[FR])); r[row.key] = {{row.text[VI], row.text[EN], french.back().c_str()}}; }
        return r;
    }();
    return m;
}

const wchar_t* t(const char* key) {
    auto it = table().find(key);
    if (it == table().end()) {
        static thread_local std::wstring missing; missing.assign(key, key + strlen(key)); return missing.c_str();
    }
    return it->second.text[lang()];
}

std::wstring f(const char* key, std::initializer_list<std::wstring> args) {
    std::wstring s = t(key); int i = 0;
    for (const std::wstring& a : args) {
        std::wstring tag = L"{" + std::to_wstring(i++) + L"}";
        for (size_t p = s.find(tag); p != std::wstring::npos; p = s.find(tag, p + a.size())) s.replace(p, tag.size(), a);
    }
    return s;
}

const wchar_t* appName() { return L"BaKey"; }

}} // namespace
