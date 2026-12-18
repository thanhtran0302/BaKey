/* BaKey web demo engine: Telex + a small trilingual auto-switch.
   A simplified copy of what the real C++ engine (Engine/) does, for the website only. */
(function (root) {
  "use strict";

  const TONE_KEYS = { s: 1, f: 2, r: 3, x: 4, j: 5 }; // sắc huyền hỏi ngã nặng
  const TT = {
    a: "aáàảãạ", "ă": "ăắằẳẵặ", "â": "âấầẩẫậ", e: "eéèẻẽẹ", "ê": "êếềểễệ", i: "iíìỉĩị",
    o: "oóòỏõọ", "ô": "ôốồổỗộ", "ơ": "ơớờởỡợ", u: "uúùủũụ", "ư": "ưứừửữự", y: "yýỳỷỹỵ",
  };
  const VOWELS = new Set(Object.keys(TT));
  const HAT = { a: "â", e: "ê", o: "ô" };
  const HORN = { a: "ă", o: "ơ", u: "ư" };
  const PLAIN = { "â": "a", "ê": "e", "ô": "o", "ă": "a", "ơ": "o", "ư": "u" };
  const MARKED = new Set(["ă", "â", "ê", "ô", "ơ", "ư"]);

  const INITIALS = ["ngh", "ng", "nh", "ch", "gh", "gi", "kh", "ph", "th", "tr", "qu", "b", "c", "d", "đ", "g", "h", "k", "l", "m", "n", "p", "r", "s", "t", "v", "x", ""];
  const FINALS = ["ng", "nh", "ch", "c", "m", "n", "p", "t", ""];
  // vowel cluster -> F: needs a final consonant, N: no final, O: either
  const CLUSTERS = {
    a: "O", "ă": "F", "â": "F", e: "O", "ê": "O", i: "O", o: "O", "ô": "O", "ơ": "O", u: "O", "ư": "O", y: "O",
    ai: "N", ao: "N", au: "N", ay: "N", "âu": "N", "ây": "N", eo: "N", "êu": "N", ia: "N", iu: "N", "iê": "F",
    oa: "O", "oă": "F", oe: "O", oi: "N", "ôi": "N", "ơi": "N", ua: "N", "uâ": "F", "uê": "O", ui: "N", "uô": "F",
    uy: "O", "ưa": "N", "ưi": "N", "ưu": "N", "ươ": "F", "yê": "F",
    "iêu": "N", "yêu": "N", oai: "N", oay: "N", oeo: "N", "uây": "N", "uôi": "N", "ươi": "N", "ươu": "N",
    "uyê": "F", uya: "N", uyu: "N",
  };
  const FRONT = new Set(["i", "e", "ê", "y"]);

  // Words that Telex would turn into valid Vietnamese but are (also) English or French.
  const FR = new Set(("dans mais les des nos vos ses mes tes cas chef sans sous sur tres pas plus fois tous tout toute toutes " +
    "vous nous avec pour par une est sont mon ton son ma ta sa leur leurs aux ces cet cette qui que quoi quand comme " +
    "bien bon bonne jour soir merci salut amis ami arrivent demain aujourd hui oui non tes ici voila alors aussi apres " +
    "avant encore jamais toujours rien chose faire fait dire dit voir vois aller vais vas va venir viens peux veux sais " +
    "moi toi lui elle elles ils eux suis es sommes etes ont avons avez mot mots soit rose roses fils dos bas gros vers " +
    "jus prix choix doux faux deux trois six dix nuit lit lire livre chez fin pain vin main mer mere pere " +
    "sur sauf tard tot vite voici bisous bises bref donc car ni ou si se ne de du la le en et au un pressé").split(/\s+/));
  const EN = new Set(("the is as was were has his this that these those its it's at as us our yes less miss kiss boss class pass " +
    "glass grass mass cross loss press dress guess sees does goes was has bus plus less tax fax box fox mix fix six wax " +
    "max sex ox tea tree free see meeting meet week sleep keep need feed good food book look cook took cool pool room " +
    "soon moon noon door floor add odd off all will well tell sell full call ball fall wall hello world what where " +
    "when why who how new now know show snow slow low row bow draw law saw raw jaw few dew sew view and are you to of " +
    "for with on in not but or be have can just from get got about your so do if my me we he she they them their there " +
    "here our out up one two three time work job jobs task tasks team code coffee okay ok yes no thanks thank love too bee fee tee").split(/\s+/));
  const AMB_EXTRA = new Set(["is", "as", "has", "was", "dans", "mais", "les", "nos", "cas", "chef", "tres", "sans", "sur", "sous", "pas", "plus", "fois", "tous", "mes", "tes", "ses", "des", "vos", "jus", "dos", "bas", "mix", "max", "box", "six", "tax", "fix"]);

  const FR_LOOK = /(eau|eaux|ier|iers|aient|ait|ez|oir|eur|euse|ette|tion|ment|ques?|oux|ois|ais|aux|eux|ille|elle)$/;
  const FR_ACCENTS = /[àâäæçéèêëîïôœùûüÿÀÂÄÆÇÉÈÊËÎÏÔŒÙÛÜŸ]/;

  function telexWord(raw) {
    const L = []; // { c: base lowercase letter, up: bool }
    let tone = 0, literal = false;
    const isV = (x) => VOWELS.has(x.c);
    const lastVowel = () => { for (let i = L.length - 1; i >= 0; i--) if (isV(L[i])) return i; return -1; };
    const push = (k) => L.push({ c: k.toLowerCase(), up: k !== k.toLowerCase() });

    for (const k of raw) {
      const lo = k.toLowerCase();
      if (literal) { push(k); continue; }
      if (lo === "d" && L.length === 1 && (L[0].c === "d" || L[0].c === "đ")) {
        if (L[0].c === "d") { L[0].c = "đ"; continue; }
        L[0].c = "d"; push(k); literal = true; continue;
      }
      if (HAT[lo]) {
        let i = lastVowel(), hit = -1;
        while (i >= 0 && isV(L[i])) { if (L[i].c === lo || L[i].c === HAT[lo]) { hit = i; break; } i--; }
        if (hit >= 0 && L.slice(hit + 1).filter((x) => !isV(x)).length <= 2) {
          if (L[hit].c === lo) { L[hit].c = HAT[lo]; continue; }
          L[hit].c = lo; push(k); literal = true; continue;
        }
      }
      if (lo === "w") {
        let done = false;
        for (let i = 0; i < L.length - 1; i++) {
          if ((L[i].c === "u" || L[i].c === "ư") && (L[i + 1].c === "o")) { L[i].c = "ư"; L[i + 1].c = "ơ"; done = true; break; }
        }
        if (!done) {
          const i = lastVowel();
          if (i >= 0 && HORN[L[i].c]) { L[i].c = HORN[L[i].c]; done = true; }
          else if (i >= 0 && (L[i].c === "ă" || L[i].c === "ơ" || L[i].c === "ư")) { L[i].c = PLAIN[L[i].c]; push(k); literal = true; continue; }
          else if (i < 0) { L.push({ c: "ư", up: k !== lo }); done = true; }
        }
        if (done) continue;
      }
      if (TONE_KEYS[lo] && lastVowel() >= 0) {
        if (tone === TONE_KEYS[lo]) { tone = 0; push(k); literal = true; continue; }
        tone = TONE_KEYS[lo]; continue;
      }
      if (lo === "z" && tone) { tone = 0; continue; }
      push(k);
    }

    const base = L.map((x) => x.c).join("");
    const parse = parseSyllable(base);
    let valid = !!parse;
    if (parse && tone && (/^(c|ch|p|t)$/.test(parse.fin)) && tone !== 1 && tone !== 5) valid = false;
    if (literal) valid = false;

    // place the tone
    if (tone && parse) {
      const s = parse.ini.length, cl = parse.vow, e = s + cl.length;
      let pos = -1;
      for (let i = e - 1; i >= s; i--) if (MARKED.has(L[i].c)) { pos = i; break; }
      if (pos < 0) {
        if (parse.fin) pos = e - 1;
        else if (cl.length === 3) pos = s + 1;
        else if (cl.length === 2) pos = ["oa", "oe", "uy"].includes(cl) ? s + 1 : s;
        else pos = s;
      }
      L[pos].c = TT[L[pos].c][tone];
    } else if (tone) {
      const i = lastVowel();
      if (i >= 0) L[i].c = TT[L[i].c][tone];
    }
    const out = L.map((x) => (x.up ? x.c.toUpperCase() : x.c)).join("");
    return { out, valid };
  }

  function parseSyllable(w) {
    for (const ini of INITIALS) {
      if (!w.startsWith(ini)) continue;
      let rest = w.slice(ini.length);
      if (!rest && ini === "gi") return { ini: "g", vow: "i", fin: "" };
      for (const fin of FINALS) {
        if (!rest.endsWith(fin)) continue;
        const vow = rest.slice(0, rest.length - fin.length);
        const k = CLUSTERS[vow];
        if (!k) continue;
        if (k === "F" && !fin) continue;
        if (k === "N" && fin) continue;
        if (ini === "qu" && vow[0] === "u") continue;
        if ((ini === "k" || ini === "gh" || ini === "ngh") && !FRONT.has(vow[0])) continue;
        if ((ini === "c" || ini === "g" || ini === "ng") && FRONT.has(vow[0]) && vow !== "y") continue;
        if (ini === "gi" && vow[0] === "i") continue;
        if ((fin === "ch" || fin === "nh") && !/^(a|ê|i|uy|oa|uê|y)$/.test(vow)) continue;
        return { ini, vow, fin };
      }
    }
    return null;
  }

  // Classify one raw word: returns { out, lang: 'vi'|'en'|'fr'|null, amb }
  function word(raw) {
    const lo = raw.toLowerCase();
    if (FR_ACCENTS.test(raw)) return { out: raw, lang: "fr" };
    const t = telexWord(raw);
    const dictLang = FR.has(lo) ? "fr" : EN.has(lo) ? "en" : null;
    if (t.out === raw) return { out: raw, lang: dictLang };
    if (!t.valid) return { out: raw, lang: dictLang || (FR_LOOK.test(lo) ? "fr" : "en"), vi: t.out };
    if (dictLang || AMB_EXTRA.has(lo)) return { out: raw, lang: dictLang || "en", amb: true, vi: t.out };
    return { out: t.out, lang: "vi" };
  }

  // Tokenize raw text into words and separators, decide each word's language with its neighbours.
  function convert(raw, opts) {
    opts = opts || {};
    const toks = [];
    const re = /([A-Za-zÀ-ỹđĐœŒæÆ]+)|([^A-Za-zÀ-ỹđĐœŒæÆ]+)/g;
    let m;
    while ((m = re.exec(raw))) toks.push(m[1] ? Object.assign({ raw: m[1], w: true }, word(m[1])) : { raw: m[2], out: m[2], w: false });
    if (opts.mode === "en") return toks.map((t) => ({ raw: t.raw, out: t.raw, w: t.w, lang: t.w ? (FR.has(t.raw.toLowerCase()) ? "fr" : null) : null }));
    const words = toks.filter((t) => t.w);
    words.forEach((t, i) => {
      if (!t.amb) return;
      let left = null, right = null;
      for (let j = i - 1; j >= 0 && !left; j--) if (words[j].lang && !words[j].amb) left = words[j].lang;
      for (let j = i + 1; j < words.length && !right; j++) if (words[j].lang && !words[j].amb) right = words[j].lang;
      const run = (words[i - 1] && words[i - 1].amb) || (words[i + 1] && words[i + 1].amb);
      if (run || (right && right !== "vi")) return;
      if (left === "vi" || right === "vi") { t.out = t.vi; t.lang = "vi"; }
    });
    // the word being typed (no separator after it yet) shows plain Telex, like the real keyboard
    if (opts.live && toks.length && toks[toks.length - 1].w) {
      const t = toks[toks.length - 1];
      if (!FR_ACCENTS.test(t.raw)) {
        const tw = telexWord(t.raw);
        if (tw.valid && tw.out !== t.raw) { t.out = tw.out; t.lang = "vi"; t.live = true; }
      }
    }
    return toks;
  }

  const api = { telexWord, parseSyllable, word, convert };
  if (typeof module !== "undefined") module.exports = api; else root.BaKeyEngine = api;
})(this);
