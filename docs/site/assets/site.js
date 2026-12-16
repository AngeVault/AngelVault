// navigation, sommaire, recherche et coloration du code, sans dépendance
const PAGES = [
  { group: "Commencer", file: "index.html", title: "Vue d'ensemble" },
  { group: "Commencer", file: "demarrage.html", title: "Installer et lancer" },
  { group: "Commencer", file: "architecture.html", title: "Architecture" },
  { group: "Moteur", file: "ecs.html", title: "ECS et code de jeu" },
  { group: "Moteur", file: "modules.html", title: "Modules" },
  { group: "Moteur", file: "composants.html", title: "Référence des composants" },
  { group: "Données", file: "formats.html", title: "Formats de fichiers" },
  { group: "Outils", file: "editeur.html", title: "Éditeur" },
  { group: "Outils", file: "recettes.html", title: "Recettes" },
];

const here = location.pathname.split("/").pop() || "index.html";

function slug(text) {
  return text.toLowerCase().normalize("NFD").replace(/[̀-ͯ]/g, "").replace(/[^a-z0-9]+/g, "-").replace(/^-|-$/g, "");
}

function buildSidebar() {
  const side = document.createElement("aside");
  side.className = "side";
  let html = `<a class="brand" href="index.html"><span class="logo">A</span><span>AngeVault<small>documentation du moteur</small></span></a>`;
  html += `<input class="search" type="search" placeholder="Rechercher  ( / )" aria-label="rechercher"><ul class="results"></ul><nav class="nav">`;
  let group = "";
  for (const p of PAGES) {
    if (p.group !== group) { group = p.group; html += `<div class="group">${group}</div>`; }
    const active = p.file === here;
    html += `<a class="page${active ? " active" : ""}" href="${p.file}">${p.title}</a>`;
    if (active) html += `<ul class="toc"></ul>`;
  }
  html += `</nav>`;
  side.innerHTML = html;
  document.body.prepend(side);

  const btn = document.createElement("button");
  btn.className = "menu-btn";
  btn.textContent = "☰";
  btn.onclick = () => document.body.classList.toggle("open");
  document.body.prepend(btn);
}

function buildToc() {
  const toc = document.querySelector(".toc");
  const heads = [...document.querySelectorAll("main h2, main h3")];
  for (const h of heads) {
    if (!h.id) h.id = slug(h.textContent);
    const a = document.createElement("a");
    a.className = "anchor";
    a.href = "#" + h.id;
    a.textContent = "#";
    h.append(a);
  }
  if (!toc) return;
  const h2s = heads.filter(h => h.tagName === "H2");
  for (const h of h2s) {
    const li = document.createElement("li");
    li.innerHTML = `<a href="#${h.id}">${h.firstChild.textContent.trim()}</a>`;
    toc.append(li);
  }
  const links = [...toc.querySelectorAll("a")];
  const spy = () => {
    let cur = 0;
    h2s.forEach((h, i) => { if (h.getBoundingClientRect().top < 120) cur = i; });
    links.forEach((l, i) => l.classList.toggle("on", i === cur));
  };
  addEventListener("scroll", spy, { passive: true });
  spy();
}

// coloration minimale : commentaires, chaînes, mots-clés, nombres
const KEYWORDS = {
  cpp: /\b(class|struct|public|private|protected|override|virtual|const|constexpr|inline|static|return|if|else|for|while|auto|template|typename|using|namespace|void|bool|int|float|double|unsigned|uint32_t|uint64_t|true|false|nullptr|new|delete|include|pragma|once|enum|explicit|this|operator)\b/g,
  json: /\b(true|false|null)\b/g,
  ini: /^$/g,
  cmake: /\b(add_subdirectory|find_package|av_game_module|av_module|project|cmake_minimum_required|if|endif|target_link_libraries|set)\b/g,
  sh: /\b(cmake|ctest|cpack|cd|git)\b/g,
  glsl: /\b(uniform|vec2|vec3|vec4|float|sampler2D|void|main|texture2D|gl_FragColor|gl_Color|gl_TexCoord|gl_FragCoord|if|return)\b/g,
};

function escapeHtml(s) { return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;"); }

function highlight(code, lang) {
  const tokens = [];
  const keep = (cls, text) => { tokens.push(`<span class="${cls}">${escapeHtml(text)}</span>`); return "\u0001" + String.fromCharCode(0xE000 + tokens.length - 1) + "\u0001"; };
  let src = code;
  // chaînes et commentaires en une passe : le premier qui commence gagne
  const hash = lang === "ini" || lang === "sh" || lang === "cmake";
  const re = hash ? /("(?:[^"\\\n]|\\.)*")|(#[^\n]*)/g : /("(?:[^"\\\n]|\\.)*")|(\/\/[^\n]*)/g;
  src = src.replace(re, (m, str) => keep(str ? "s" : "c", m));
  if (lang === "ini") src = src.replace(/^\[[^\]\n]+\]/gm, m => keep("t", m));
  if (lang === "cpp") src = src.replace(/\b(REGISTER_[A-Z]+|PROPERTY|FIELD)\b/g, m => keep("m", m));
  src = escapeHtml(src);
  const kw = KEYWORDS[lang];
  if (kw) src = src.replace(kw, m => `<span class="k">${m}</span>`);
  src = src.replace(/\b(\d+(?:\.\d+)?f?)\b/g, `<span class="n">$1</span>`);
  return src.replace(/\u0001([\uE000-\uF8FF])\u0001/g, (_, c) => tokens[c.charCodeAt(0) - 0xE000]);
}

function decorateCode() {
  for (const pre of document.querySelectorAll("pre")) {
    const code = pre.querySelector("code");
    if (!code) continue;
    const lang = (code.className.match(/lang-(\w+)/) || [])[1];
    const raw = code.textContent.replace(/^\n/, "").replace(/\s+$/, "");
    if (lang) code.innerHTML = highlight(raw, lang); else code.textContent = raw;
    const btn = document.createElement("button");
    btn.className = "copy";
    btn.textContent = "copier";
    btn.onclick = () => navigator.clipboard.writeText(raw).then(() => { btn.textContent = "copié"; setTimeout(() => btn.textContent = "copier", 1200); });
    pre.append(btn);
  }
}

function setupSearch() {
  const input = document.querySelector(".search");
  const list = document.querySelector(".results");
  const index = window.SEARCH_INDEX || [];
  let sel = 0;
  const norm = s => s.toLowerCase().normalize("NFD").replace(/[̀-ͯ]/g, "");
  const render = () => {
    const q = norm(input.value.trim());
    list.innerHTML = "";
    if (!q) return;
    const words = q.split(/\s+/);
    const hits = index
      .map(e => {
        const t = norm(e.title), k = norm(e.text);
        if (!words.every(w => t.includes(w) || k.includes(w))) return null;
        return { e, score: words.reduce((s, w) => s + (t.includes(w) ? 3 : 1), 0) + (t.startsWith(words[0]) ? 2 : 0) };
      })
      .filter(Boolean)
      .sort((a, b) => b.score - a.score)
      .slice(0, 12);
    sel = Math.min(sel, hits.length - 1);
    hits.forEach(({ e }, i) => {
      const li = document.createElement("li");
      li.innerHTML = `<a href="${e.url}" class="${i === sel ? "sel" : ""}">${e.title}<span>${e.page}</span></a>`;
      list.append(li);
    });
  };
  input.addEventListener("input", () => { sel = 0; render(); });
  input.addEventListener("keydown", ev => {
    const links = list.querySelectorAll("a");
    if (ev.key === "ArrowDown") { sel = Math.min(sel + 1, links.length - 1); render(); ev.preventDefault(); }
    if (ev.key === "ArrowUp") { sel = Math.max(sel - 1, 0); render(); ev.preventDefault(); }
    if (ev.key === "Enter" && links[sel]) location.href = links[sel].href;
    if (ev.key === "Escape") { input.value = ""; render(); input.blur(); }
  });
  addEventListener("keydown", ev => {
    if (ev.key === "/" && document.activeElement !== input) { ev.preventDefault(); input.focus(); }
  });
}

function buildPager() {
  const i = PAGES.findIndex(p => p.file === here);
  const footer = document.querySelector("main footer");
  if (i < 0 || !footer) return;
  const prev = PAGES[i - 1], next = PAGES[i + 1];
  const nav = document.createElement("nav");
  nav.className = "pager";
  if (prev) nav.innerHTML += `<a class="prev" href="${prev.file}"><small>← précédent</small>${prev.title}</a>`;
  if (next) nav.innerHTML += `<a class="next" href="${next.file}"><small>suivant →</small>${next.title}</a>`;
  footer.before(nav);
}

buildSidebar();
buildPager();
buildToc();
decorateCode();
setupSearch();
