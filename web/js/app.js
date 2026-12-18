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

  /* ---------------- nav + spotlight ---------------- */
  const nav = $(".nav");
  const onScroll = () => nav.classList.toggle("scrolled", scrollY > 10);
  addEventListener("scroll", onScroll, { passive: true }); onScroll();
  let mx = innerWidth / 2, my = innerHeight / 3;
  addEventListener("pointermove", (e) => {
    mx = e.clientX; my = e.clientY;
    document.documentElement.style.setProperty("--mx", mx + "px");
    document.documentElement.style.setProperty("--my", my + "px");
  }, { passive: true });

  /* ---------------- sky: drifting diacritics ---------------- */
  (function sky() {
    const c = $("#sky"), ctx = c.getContext("2d");
    const G = "ăâđêôơưàáảãạéèêëçîïœùûÿ".split("").concat(["Ba", "VI", "EN", "FR", "•••"]);
    let W, H, P = [], dpr;
    function size() {
      dpr = Math.min(2, devicePixelRatio || 1);
      W = c.width = innerWidth * dpr; H = c.height = innerHeight * dpr;
      const n = Math.round(Math.min(46, innerWidth / 32));
      P = Array.from({ length: n }, () => mk(true));
    }
    function mk(any) {
      const z = Math.random();
      return { g: G[(Math.random() * G.length) | 0], x: Math.random() * W, y: any ? Math.random() * H : H + 40 * dpr, z,
        s: (14 + z * 30) * dpr, v: (0.08 + z * 0.35) * dpr, r: (Math.random() - 0.5) * 0.6, a: 0.04 + z * 0.12 };
    }
    let last = 0;
    function frame(ts) {
      if (document.hidden) { requestAnimationFrame(frame); return; }
      const dt = Math.min(50, ts - last || 16); last = ts;
      ctx.clearRect(0, 0, W, H);
      const ox = (mx / innerWidth - 0.5) * 30 * dpr, oy = (my / innerHeight - 0.5) * 20 * dpr;
      for (const p of P) {
        if (!reduce) p.y -= p.v * dt / 16;
        if (p.y < -60 * dpr) Object.assign(p, mk(false));
        ctx.save();
        ctx.translate(p.x + ox * p.z, p.y + oy * p.z);
        ctx.rotate(p.r);
        ctx.font = `700 ${p.s}px -apple-system, "Segoe UI", sans-serif`;
        ctx.fillStyle = `rgba(160,155,255,${p.a})`;
        ctx.fillText(p.g, 0, 0);
        ctx.restore();
      }
      requestAnimationFrame(frame);
    }
    size(); addEventListener("resize", size); requestAnimationFrame(frame);
  })();

  /* ---------------- reveal + counters ---------------- */
  const io = new IntersectionObserver((es) => es.forEach((e) => {
    if (!e.isIntersecting) return;
    e.target.classList.add("in");
    io.unobserve(e.target);
    $$(".count", e.target).forEach(count);
    if (e.target.classList.contains("shot-stage")) e.target.classList.add("in");
  }), { threshold: 0.15, rootMargin: "0px 0px -40px 0px" });
  $$(".reveal").forEach((el, i) => { el.style.setProperty("--d", ((i % 4) * 0.07) + "s"); io.observe(el); });
  function count(el) {
    const to = parseFloat(el.dataset.to), dec = +el.dataset.dec || 0, t0 = performance.now(), dur = 1600;
    const fmt = (v) => v.toFixed(dec).replace(".", lang === "en" ? "." : ",");
    (function step(now) {
      const k = Math.min(1, (now - t0) / dur), e = 1 - Math.pow(1 - k, 4);
      el.textContent = fmt(to * e);
      if (k < 1) requestAnimationFrame(step);
    })(t0);
  }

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

  /* ---------------- 3D keyboard ---------------- */
  const KB = $("#kb"), keyEl = {};
  (function buildKb() {
    const rows = [
      [["`"], ..."1234567890-=".split("").map((c) => [c]), ["⌫", "w18"]],
      [["Tab", "w15"], ..."qwertyuiop[]\\".split("").map((c) => [c])],
      [["Caps", "w18"], ..."asdfghjkl;'".split("").map((c) => [c]), ["Enter", "w22"]],
      [["Shift", "w22"], ..."zxcvbnm,./".split("").map((c) => [c]), ["Shift", "w22"]],
      [["Ctrl", "w15"], ["Alt", "w15"], [" ", "sp"], ["Alt", "w15"], ["Ctrl", "w15"]],
    ];
    rows.forEach((r) => {
      const row = document.createElement("div"); row.className = "row";
      r.forEach(([c, w]) => {
        const k = document.createElement("div");
        k.className = "k" + (w ? " " + w : "") + ("sfrxjwz".includes(c) && c.length === 1 ? " telex" : "");
        k.textContent = c === " " ? "" : c.length === 1 ? c.toUpperCase() : c;
        row.appendChild(k);
        if (c === "Shift") (keyEl.shift = keyEl.shift || []).push(k); else if (!keyEl[c]) keyEl[c] = k;
      });
      KB.appendChild(row);
    });
  })();
  function press(ch) {
    const lo = ch.toLowerCase();
    const k = keyEl[lo === "\n" ? "Enter" : lo];
    const ks = [k];
    if (ch !== lo || /[!?:]/.test(ch)) ks.push(keyEl.shift[0]);
    if (ch === "!") ks.push(keyEl["1"]);
    if (ch === "?") ks.push(keyEl["/"]);
    ks.filter(Boolean).forEach((el) => { el.classList.add("down"); setTimeout(() => el.classList.remove("down"), 110); });
  }

  /* ---------------- hero demo ---------------- */
  const SCRIPTS = [
    "Nos amis arrivent owr Haf Nooji demain, mais the meeting is at 9. Hejn gawpj laij nhes!",
    "Tooi ddang code, git push xong roofi. Ce soir on va au cinema? Yes, let's go!",
    "Chef, le dossier est sur ton bureau. Caamf thanh toasn truowsc thuws hai nhes. Thanks!",
  ];
  (function demo() {
    const out = $(".demo-out"), rawEl = $(".demo-raw"), tray = $(".tray-key");
    const R = makeRenderer(out, {
      pop: true,
      onFinal(tk) { tray.textContent = tk.lang === "vi" ? "VI" : "EN"; tray.classList.toggle("en", tk.lang !== "vi"); },
    });
    let si = 0, i = 0, running = true, timer;
    const vis = new IntersectionObserver(([e]) => { running = e.isIntersecting; if (running && !timer) tick(); });
    vis.observe(out);
    function tick() {
      timer = null;
      if (!running) return;
      const s = SCRIPTS[si];
      if (i <= s.length) {
        const part = s.slice(0, i);
        R.render(E.convert(part, { live: true }));
        rawEl.innerHTML = esc(part.slice(-46)).replace(/([sfrxjwz])(?=[^a-z]|$)/gi, "<b>$1</b>");
        if (i > 0) press(s[i - 1]);
        i++;
        const ch = s[i - 1] || "";
        const d = reduce ? 20 : ch === " " ? 140 : /[,.!?]/.test(ch) ? 260 : 55 + Math.random() * 70;
        timer = setTimeout(tick, d);
      } else {
        timer = setTimeout(() => { i = 0; si = (si + 1) % SCRIPTS.length; R.reset(); tick(); }, 3200);
      }
    }
    if (reduce) { R.render(E.convert(SCRIPTS[0])); return; }
    tick();
  })();
  function esc(s) { return s.replace(/[&<>]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;" })[c]); }

  /* ---------------- marquee ---------------- */
  (function marquee() {
    const pairs = [["treen", "vi"], ["dans", "fr"], ["truowfng", "vi"], ["mais", "fr"], ["meeting", "en"], ["Haf Nooji", "vi"],
      ["git push", "en"], ["tres", "fr"], ["ddepj", "vi"], ["the", "en"], ["Vieejt Nam", "vi"], ["chef", "fr"], ["is", "en"], ["nguowfi", "vi"], ["les", "fr"]];
    const html = pairs.map(([r, l]) => {
      const o = E.convert(r).map((x) => x.out).join("");
      return `<span class="mq-item"><code>${esc(r)}</code><span class="to">→</span><b>${esc(o)}</b><small>${LBL[l]}</small></span>`;
    }).join("");
    $("#mq").innerHTML = html + html;
  })();

  /* ---------------- feature flips + tilt ---------------- */
  const fds = $$(".fd");
  let fdi = 0;
  setInterval(() => { if (fds.length) { fds[fdi % fds.length].classList.toggle("on"); fdi++; } }, 900);
  if (finePointer && !reduce) $$(".tilt").forEach((c) => {
    c.addEventListener("pointermove", (e) => {
      const r = c.getBoundingClientRect(), x = (e.clientX - r.left) / r.width, y = (e.clientY - r.top) / r.height;
      c.style.setProperty("--cx", x * 100 + "%"); c.style.setProperty("--cy", y * 100 + "%");
      c.style.transform = `perspective(900px) rotateX(${(0.5 - y) * 5}deg) rotateY(${(x - 0.5) * 6}deg) translateY(-3px)`;
    });
    c.addEventListener("pointerleave", () => { c.style.transform = ""; });
  });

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
    $$(".tabs button").forEach((x) => x.classList.toggle("on", x === b));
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
      $(".dl-file").textContent = `${main.name}`;
      $(".dl-size").textContent = main.size ? `${(main.size / 1048576).toFixed(1).replace(".", lang === "en" ? "." : ",")} Mo`.replace("Mo", lang === "en" ? "MB" : lang === "vi" ? "MB" : "Mo") : "";
    }
    if (r.published_at) {
      const d = new Date(r.published_at);
      $(".dl-date").textContent = "· " + d.toLocaleDateString(lang === "vi" ? "vi-VN" : lang === "en" ? "en-GB" : "fr-FR", { day: "numeric", month: "long", year: "numeric" });
    }
    $$(".alt").forEach((a) => { const x = asset(a.dataset.asset); if (x) a.href = x.browser_download_url; });
  }
  fetch(`https://api.github.com/repos/${REPO}/releases/latest`, { headers: { Accept: "application/vnd.github+json" } })
    .then((r) => (r.ok ? r.json() : null)).then((j) => { if (j && j.assets && j.assets.length) { rel = j; updateDownloadMeta(); } }).catch(() => {});
  fetch(`https://api.github.com/repos/${REPO}`).then((r) => (r.ok ? r.json() : null)).then((j) => {
    if (j && j.stargazers_count > 0) { const s = $(".stars"); s.textContent = "★ " + j.stargazers_count; s.hidden = false; }
  }).catch(() => {});
  $$(".dl-main, .alt").forEach((a) => a.addEventListener("click", (e) => {
    if (isMobile) return;
    burst(e.clientX, e.clientY, 40);
  }));
  $("#copy-link").addEventListener("click", () => {
    const u = "https://bakey.dev/#download";
    (navigator.clipboard ? navigator.clipboard.writeText(u) : Promise.reject()).then(() => toast(t("toast.copied"))).catch(() => prompt("", u));
  });

  /* ---------------- toast + confetti + easter egg ---------------- */
  let toastT;
  function toast(msg) { const el = $("#toast"); el.textContent = msg; el.hidden = false; clearTimeout(toastT); toastT = setTimeout(() => (el.hidden = true), 2600); }
  const CONF = "ăâđêôơưéèçàœ•".split("").concat(["Ba", "VI", "FR", "EN"]);
  function burst(x, y, n) {
    if (reduce) return;
    const parts = Array.from({ length: n }, () => {
      const el = document.createElement("span");
      el.className = "confetti";
      el.textContent = CONF[(Math.random() * CONF.length) | 0];
      el.style.fontSize = 14 + Math.random() * 22 + "px";
      el.style.color = Math.random() < 0.5 ? "#8C87FF" : Math.random() < 0.5 ? "#fff" : "#6366F1";
      document.body.appendChild(el);
      const a = Math.random() * Math.PI * 2, v = 4 + Math.random() * 9;
      return { el, x, y, vx: Math.cos(a) * v, vy: Math.sin(a) * v - 6, r: Math.random() * 360, vr: (Math.random() - 0.5) * 20, life: 0 };
    });
    (function step() {
      let alive = 0;
      parts.forEach((p) => {
        if (p.life > 90) { if (p.el.parentNode) p.el.remove(); return; }
        alive++; p.life++; p.vy += 0.32; p.vx *= 0.985; p.x += p.vx; p.y += p.vy; p.r += p.vr;
        p.el.style.transform = `translate(${p.x}px,${p.y}px) rotate(${p.r}deg)`;
        p.el.style.opacity = String(1 - p.life / 90);
      });
      if (alive) requestAnimationFrame(step);
    })();
  }
  let egg = "";
  addEventListener("keydown", (e) => {
    if (e.target.closest && e.target.closest("textarea,input")) return;
    if (e.key.length !== 1) return;
    egg = (egg + e.key.toLowerCase()).slice(-5);
    if (egg === "bakey") {
      egg = "";
      for (let i = 0; i < 5; i++) setTimeout(() => burst(Math.random() * innerWidth, innerHeight * (0.2 + Math.random() * 0.4), 36), i * 180);
      toast(t("toast.egg"));
    }
  });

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
