/* bakey.dev */
(function () {
  "use strict";
  const $ = (s, r) => (r || document).querySelector(s);
  const $$ = (s, r) => Array.from((r || document).querySelectorAll(s));
  const E = window.BaKeyEngine;
  const REPO = "thanhtran0302/BaKey";
  const reduce = matchMedia("(prefers-reduced-motion: reduce)").matches;
  const finePointer = matchMedia("(pointer: fine)").matches;

  /* ---------------- i18n ---------------- */
  const I = window.BAKEY_I18N;
  const FR = Object.assign({ title: document.title }, I.fr_extra);
  $$("[data-i18n]").forEach((el) => (FR[el.dataset.i18n] = el.innerHTML));
  let lang = "fr";
  const t = (k) => (lang === "fr" ? FR[k] : (I[lang] && I[lang][k]) || FR[k]);
  function setLang(l) {
    lang = l;
    document.documentElement.lang = l;
    $$("[data-i18n]").forEach((el) => { const v = t(el.dataset.i18n); if (v != null) el.innerHTML = v; });
    document.title = t("title");
    $$(".lang-sw button").forEach((b) => b.classList.toggle("on", b.dataset.lang === l));
    try { localStorage.setItem("bakey-lang", l); } catch (e) {}
    const dark = $('[data-shot="dark-main-auto"]');
    if (dark) dark.hidden = l !== "fr";
    const on = $(".tabs .on");
    if (on && on.hidden) $('[data-shot="main-general"]').click(); else showShot(on ? on.dataset.shot : "main-general", true);
    updateDownloadMeta();
  }
  $$(".lang-sw button").forEach((b) => b.addEventListener("click", () => setLang(b.dataset.lang)));

  /* ---------------- token renderer (hero + playground) ---------------- */
  const LBL = { vi: "VI", fr: "FR", en: "EN" };
  function makeRenderer(host, opts) {
    const box = document.createElement("span"), caret = document.createElement("span");
    caret.className = "caret";
    host.textContent = ""; host.append(box, caret);
    let prev = [];
    function render(toks) {
      toks.forEach((tk, j) => {
        let sp = box.children[j];
        if (!sp) { sp = document.createElement("span"); box.appendChild(sp); }
        const p = prev[j];
        if (sp.textContent !== tk.out) sp.textContent = tk.out;
        if (!tk.w) { sp.className = "s"; return; }
        if (!sp.classList.contains("w")) sp.className = "w";
        ["vi", "fr", "en"].forEach((l) => sp.classList.toggle(l, tk.lang === l));
        sp.classList.toggle("live", !!tk.live);
        sp.dataset.l = LBL[tk.lang] || "";
        const finalized = p && p.w && p.live && !tk.live && p.raw.length <= tk.raw.length;
        const changed = p && p.w && !p.live && !tk.live && p.out !== tk.out && p.raw === tk.raw;
        if (finalized) {
          if (opts.pop && tk.lang) bump(sp, "pop");
          if (p.out !== tk.out) bump(sp, opts.fixedClass || "fixed");
          if (opts.onFinal) opts.onFinal(tk);
        } else if (changed) bump(sp, opts.fixedClass || "fixed");
      });
      while (box.children.length > toks.length) box.lastChild.remove();
      prev = toks.map((x) => ({ w: x.w, live: !!x.live, out: x.out, raw: x.raw }));
    }
    function bump(el, cls) { el.classList.remove(cls); void el.offsetWidth; el.classList.add(cls); }
    return { render, reset() { box.textContent = ""; prev = []; }, caret };
  }

  /* ---------------- hero: one word typed at a time ---------------- */
  function esc(s) { return s.replace(/[&<>]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;" })[c]); }
  (function hero() {
    const out = $(".word-out"), tag = $(".word-tag"), keys = $("#keys");
    const WORDS = ["truowfng", "dans", "meeting", "Haf Nooji", "mais", "ddepj", "is", "tieengs Vieejt"];
    const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
    let visible = true;
    new IntersectionObserver(([e]) => { visible = e.isIntersecting; }).observe(out.parentNode);
    function cap(label, mod) {
      const k = document.createElement("span");
      k.className = "cap" + (mod ? " mod" : "") + (label === "space" ? " sp" : "");
      k.textContent = label === "space" ? "" : label;
      keys.appendChild(k);
      requestAnimationFrame(() => { k.classList.add("down"); setTimeout(() => k.classList.remove("down"), 120); });
    }
    if (reduce) { out.textContent = "trường"; tag.textContent = "VI"; tag.className = "word-tag vi show"; return; }
    (async function loop() {
      for (let n = 0; ; n = (n + 1) % WORDS.length) {
        while (!visible || document.hidden) await sleep(400);
        const w = WORDS[n];
        let shown = "";
        for (let i = 1; i <= w.length; i++) {
          const ch = w[i - 1], prev = w[i - 2] || " ";
          const now = w.slice(0, i).split(" ").map((x) => E.telexWord(x).out).join(" ");
          const mod = "sfrxjwz".includes(ch.toLowerCase()) || ("aeod".includes(ch.toLowerCase()) && prev.toLowerCase() === ch.toLowerCase());
          cap(ch === " " ? "space" : ch, mod && now !== shown + ch);
          shown = now; out.textContent = now;
          await sleep(ch === " " ? 170 : 110 + Math.random() * 90);
        }
        await sleep(260);
        cap("space", false);
        const toks = E.convert(w + " ").filter((t) => t.w), fin = toks.map((t) => t.out).join(" ");
        const lang = toks[toks.length - 1].lang || "en";
        out.textContent = fin;
        tag.textContent = lang.toUpperCase(); tag.className = "word-tag " + lang + " show";
        await sleep(2000);
        tag.classList.remove("show");
        for (let i = fin.length; i >= 0; i--) { out.textContent = fin.slice(0, i); await sleep(22); }
        keys.textContent = "";
        await sleep(350);
      }
    })();
  })();

  /* ---------------- playground ---------------- */
  const ACC = { a: "àáâäæãåā", e: "éèêëēėę", i: "îïíīįì", o: "ôöòóœøōõ", u: "ûüùúū", c: "çćč", y: "ÿ", n: "ñń" };
  (function playground() {
    const inp = $("#pg-in"), box = $("#pg-box"), outEl = $("#pg-out"), rawEl = $("#pg-raw"), picker = $("#picker");
    let mode = "vi", R = null, pick = null;
    const SAMPLE = "Nos amis arrivent owr Haf Nooji demain, mais the meeting is at 9. Hejn gawpj laij nhes!";
    function render() {
      const raw = inp.value;
      if (!raw) { R = null; outEl.innerHTML = `<span class="ph" data-i18n="try.ph">${t("try.ph")}</span><span class="caret"></span>`; rawEl.textContent = ""; return; }
      if (!R) R = makeRenderer(outEl, { fixedClass: "flash" });
      R.render(E.convert(raw, { live: true, mode }));
      rawEl.textContent = raw.slice(-80);
    }
    function setMode(m) { mode = m; $$(".mode button").forEach((b) => b.classList.toggle("on", b.dataset.mode === m)); R = null; outEl.textContent = ""; render(); }
    $$(".mode button").forEach((b) => b.addEventListener("click", () => { setMode(b.dataset.mode); inp.focus(); }));
    const end = () => { const n = inp.value.length; inp.setSelectionRange(n, n); };
    inp.addEventListener("input", () => { closePicker(); render(); });
    inp.addEventListener("focus", () => { box.classList.add("focus"); setTimeout(end); });
    inp.addEventListener("blur", () => { box.classList.remove("focus"); closePicker(); });
    inp.addEventListener("click", end);
    inp.addEventListener("keyup", (e) => { if (e.key.startsWith("Arrow")) end(); });
    $("#pg-clear").addEventListener("click", () => { inp.value = ""; R = null; render(); inp.focus(); });
    $("#pg-sample").addEventListener("click", () => { typeInto(SAMPLE); });
    let typing = null;
    function typeInto(s) {
      clearTimeout(typing); inp.value = ""; R = null; render(); let i = 0;
      (function step() { inp.value = s.slice(0, ++i); render(); if (i < s.length) typing = setTimeout(step, 28); })();
    }

    inp.addEventListener("keydown", (e) => {
      if (e.altKey && (e.key === "z" || e.key === "Z" || e.code === "KeyZ")) { e.preventDefault(); setMode(mode === "vi" ? "en" : "vi"); return; }
      if (pick) {
        if (/^[1-9]$/.test(e.key)) { e.preventDefault(); choose(+e.key - 1); return; }
        if (e.key === "ArrowRight" || e.key === "ArrowLeft") { e.preventDefault(); pick.sel = (pick.sel + (e.key === "ArrowRight" ? 1 : -1) + pick.list.length) % pick.list.length; drawPicker(); return; }
        if (e.key === "Enter") { e.preventDefault(); choose(pick.sel); return; }
        if (e.repeat) { e.preventDefault(); return; }
        if (e.key === "Escape") { e.preventDefault(); closePicker(); return; }
        closePicker();
      }
      if (e.repeat && e.key.length === 1 && ACC[e.key.toLowerCase()]) {
        e.preventDefault();
        openPicker(e.key);
      }
    });
    function openPicker(k) {
      const up = k !== k.toLowerCase();
      pick = { list: ACC[k.toLowerCase()].split("").map((c) => (up ? c.toUpperCase() : c)), sel: -1 };
      drawPicker();
      picker.hidden = false;
      const caret = outEl.querySelector(".caret"), b = box.getBoundingClientRect();
      const c = caret ? caret.getBoundingClientRect() : b;
      const w = picker.offsetWidth;
      picker.style.left = Math.max(8, Math.min(b.width - w - 8, c.left - b.left - w / 2)) + "px";
      picker.style.top = (c.bottom - b.top + 10) + "px";
    }
    function drawPicker() {
      picker.innerHTML = pick.list.map((c, i) => `<button type="button" class="${i === pick.sel ? "sel" : ""}" data-i="${i}">${c}<i>${i + 1}</i></button>`).join("");
    }
    picker.addEventListener("mousedown", (e) => { e.preventDefault(); const b = e.target.closest("button"); if (b) choose(+b.dataset.i); });
    function choose(i) {
      if (!pick || !pick.list[i]) return;
      inp.value = inp.value.slice(0, -1) + pick.list[i];
      closePicker(); render();
    }
    function closePicker() { pick = null; picker.hidden = true; }
    render();
  })();

  /* ---------------- screenshots ---------------- */
  const shot = $("#shot");
  function showShot(name, instant) {
    const src = `/assets/shots/${name.startsWith("dark") ? "fr" : lang}-${name}.webp`;
    if (shot.getAttribute("src") === src) return;
    if (instant) { shot.src = src; return; }
    shot.classList.add("swap");
    const img = new Image(); img.onload = () => { shot.src = src; shot.classList.remove("swap"); }; img.src = src;
  }
  $$(".tabs button").forEach((b) => b.addEventListener("click", () => {
    $$(".tabs button").forEach((x) => { x.classList.toggle("on", x === b); x.setAttribute("aria-selected", x === b); });
    showShot(b.dataset.shot);
  }));

  /* ---------------- download ---------------- */
  let rel = null, arch = "x64";
  const isWin = /Windows/i.test(navigator.userAgent) || (navigator.userAgentData && navigator.userAgentData.platform === "Windows");
  const isMobile = /Android|iPhone|iPad|iPod/i.test(navigator.userAgent);
  if (!isWin) $(".not-win").hidden = false;
  if (navigator.userAgentData && navigator.userAgentData.getHighEntropyValues) {
    navigator.userAgentData.getHighEntropyValues(["architecture"]).then((v) => { if (v.architecture === "arm") { arch = "arm64"; updateDownloadMeta(); } }).catch(() => {});
  }
  const FALLBACK = { tag_name: "v1.1.0", published_at: null, assets: ["arm64-portable.zip", "arm64-Setup.exe", "x64-portable.zip", "x64-Setup.exe"].map((s) => ({
    name: "BaKey-1.1.0-" + s, size: 0, browser_download_url: `https://github.com/${REPO}/releases/download/v1.1.0/BaKey-1.1.0-${s}` })) };
  function asset(suffix) { const r = rel || FALLBACK; return r.assets.find((a) => a.name.endsWith("-" + suffix)); }
  function updateDownloadMeta() {
    const r = rel || FALLBACK;
    const ver = r.tag_name.replace(/^v/, "");
    $$(".ver").forEach((el) => (el.textContent = "v" + ver));
    const main = asset(arch + "-Setup.exe");
    if (main) {
      $$(".dl-main").forEach((a) => (a.href = main.browser_download_url));
      $(".dl-file").textContent = main.name;
      $(".dl-size").textContent = main.size ? `, ${(main.size / 1048576).toFixed(1).replace(".", lang === "en" ? "." : ",")} Mo`.replace("Mo", lang === "en" ? "MB" : lang === "vi" ? "MB" : "Mo") : "";
    }
    if (r.published_at) {
      const d = new Date(r.published_at);
      $(".dl-date").textContent = ", " + d.toLocaleDateString(lang === "vi" ? "vi-VN" : lang === "en" ? "en-GB" : "fr-FR", { day: "numeric", month: "long", year: "numeric" });
    }
    $$("a[data-asset]").forEach((a) => { const x = asset(a.dataset.asset); if (x) a.href = x.browser_download_url; });
  }
  fetch(`https://api.github.com/repos/${REPO}/releases/latest`, { headers: { Accept: "application/vnd.github+json" } })
    .then((r) => (r.ok ? r.json() : null)).then((j) => { if (j && j.assets && j.assets.length) { rel = j; updateDownloadMeta(); } }).catch(() => {});
  fetch(`https://api.github.com/repos/${REPO}`).then((r) => (r.ok ? r.json() : null)).then((j) => {
    if (j && j.stargazers_count > 0) { const s = $(".stars"); s.textContent = "★ " + j.stargazers_count; s.hidden = false; }
  }).catch(() => {});
  $("#copy-link").addEventListener("click", () => {
    const u = "https://bakey.dev/#download";
    (navigator.clipboard ? navigator.clipboard.writeText(u) : Promise.reject()).then(() => toast(t("toast.copied"))).catch(() => prompt("", u));
  });

  /* ---------------- toast ---------------- */
  let toastT;
  function toast(msg) { const el = $("#toast"); el.textContent = msg; el.hidden = false; clearTimeout(toastT); toastT = setTimeout(() => (el.hidden = true), 2600); }

  /* ---------------- start ---------------- */
  $("#yr").textContent = new Date().getFullYear();
  let start = "fr";
  try {
    const q = new URLSearchParams(location.search).get("lang");
    const saved = localStorage.getItem("bakey-lang");
    const nav0 = (navigator.language || "fr").slice(0, 2);
    start = q || saved || (nav0 === "vi" ? "vi" : nav0 === "fr" ? "fr" : "en");
  } catch (e) {}
  if (!["fr", "en", "vi"].includes(start)) start = "fr";
  setLang(start);
})();
