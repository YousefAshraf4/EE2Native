"use strict";
// The app window. Text from the game goes into the page as text only, never as HTML.

const WEB = window.EE2N_WEB || null;      // on the website: everything up to the C++ code, without a build
const KEY = new URLSearchParams(location.search).get("key") || "";
const SAY = WEB ? { make: "Translate to C++", again: "Translate again", use: "Translate again to use it.", added: "Added to the project." }
  : { make: "Build the port", again: "Build again", use: "Build the port again to use it.", added: "Added. It works from the next run." };
const $ = (id) => document.getElementById(id);
const hex = (n) => (n >>> 0).toString(16).toUpperCase().padStart(8, "0");
const app = { state: null, project: null, job: null, position: 0, jobId: 0, logOpen: false, drawn: 0, names: { search: "", skip: 0 },
  form: { source: "", name: "" } };

function h(tag, options, ...children) {
  const node = document.createElement(tag);
  for (const [name, value] of Object.entries(options || {})) {
    if (value === false || value === null || value === undefined) continue;
    if (name.startsWith("on")) node.addEventListener(name.slice(2), value);
    else if (name === "value") node.value = value;
    else node.setAttribute(name === "cls" ? "class" : name, value === true ? "" : value);
  }
  node.append(...children.flat(3).filter((c) => c !== null && c !== undefined && c !== false));
  return node;
}

async function api(name, options = {}) {
  if (WEB) return WEB.api(name, options);
  let answer;
  try {
    answer = await fetch("/api/" + name, { method: "POST", headers: { "X-EE2Native-Key": KEY }, body: JSON.stringify(options) });
  } catch {
    throw new Error("EE2Native has ended. Start it again, then use the page that it opens.");
  }
  const data = await answer.json();
  if (!answer.ok) throw new Error(data.error);
  return data.result;
}

function toast(text, seconds = 6) {
  const box = h("div", { cls: "toast" }, text);
  $("toasts").append(box);
  setTimeout(() => box.remove(), seconds * 1000);
}

/** A click handler that shows what went wrong and keeps the button from being pressed twice. */
const act = (work) => async (event) => {
  const button = event.currentTarget;
  event.preventDefault();
  if (button.disabled) return;
  button.disabled = true;
  try { await work(event); } catch (error) { toast(error.message, 9); } finally { button.disabled = false; }
};

const slug = () => route().slug;
const running = () => app.job && app.job.state === "running";
const own = () => running() && app.job.project === slug();

function route() {
  const [, , name, tab, item] = location.hash.split("/");
  return { slug: name || null, tab: tab || "port", item: item || null };
}

function dialog(title, body, buttons = [], cls = "") {
  const box = h("dialog", { cls, "aria-label": title });
  const close = () => { box.close(); box.remove(); };
  box.append(h("div", { cls: "stack" }, h("h2", {}, title), body, h("div", { cls: "row" },
    buttons.map(([label, work, kind]) => h("button", { cls: kind, onclick: act(async () => { if (await work() !== false) close(); }) }, label)),
    h("button", { onclick: close }, buttons.length ? "Cancel" : "Close"))));
  box.addEventListener("cancel", (event) => { event.preventDefault(); close(); });
  document.body.append(box);
  box.showModal();
  return { box, close };
}

// ---- jobs and the log ----------------------------------------------------------------------------------------

async function start(what, options = {}) {
  await api("start", { what, slug: slug(), ...options });
  app.logOpen = what !== "run";
  await poll();
}

function clock(seconds) { return seconds < 60 ? `${seconds} s` : `${Math.floor(seconds / 60)} min ${seconds % 60} s`; }

function logLine(line) {
  const cls = line.startsWith("== ") ? "step" : line.startsWith("ERROR") ? "error" : "";
  return h("div", { cls }, line.startsWith("== ") ? line.slice(3) : line || " ");
}

let polling = false;
async function poll() {
  if (polling) return;
  polling = true;
  try {
    const before = app.job;
    const job = await api("job", { after: app.position });
    if (job && job.id !== app.jobId) {
      app.jobId = job.id;
      app.position = 0;
      $("log").replaceChildren();
      app.job = null;                        // so that the pages hear of the new job
      polling = false;
      return await poll();
    }
    app.job = job;
    if (job) {
      const pre = logPanel();
      const end = pre.scrollHeight - pre.scrollTop - pre.clientHeight < 40;
      pre.append(...job.lines.map(logLine));
      while (pre.childElementCount > 6000) pre.firstElementChild.remove();
      if (end) pre.scrollTop = pre.scrollHeight;
      app.position = job.position;
      if (before && before.id === job.id && before.state === "running" && job.state !== "running") await finished(job);
      else if (!before || before.state !== job.state || before.step !== job.step || before.project !== job.project) await jobChanged(job);
      const shot = document.querySelector("img[data-live]");
      if (shot && job.state === "running" && job.project === slug()) shot.src = screenUrl();
    }
    header();
    $("log").hidden = !(app.logOpen && job);
  } catch (error) {
    if (!app.lost) toast(error.message, 20);
    app.lost = true;
    polling = false;
    return;
  }
  app.lost = false;
  polling = false;
}

/** Goes to the project that is being made. */
function follow(job) {
  if (job.title !== "New project" || !job.project || route().slug) return false;
  app.form = { source: "", name: "" };
  location.hash = `#/p/${job.project}`;
  return true;
}

async function jobChanged(job) {
  app.state = await api("state");
  if (follow(job)) return;
  if (route().slug ? route().tab === "port" : !document.querySelector("dialog")) await draw(true);
}

async function finished(job) {
  app.state = await api("state");
  if (job.state === "failed") toast(job.error, 12);
  else if (job.title !== "Run the port") toast(job.state === "stopped" ? "Stopped." : `${job.title}: finished.`);
  if (job.state !== "failed" && follow(job)) return;
  if (route().tab !== "code") await draw(true);
}

function logPanel() {
  const log = $("log");
  let pre = log.querySelector("pre");
  if (!pre) {
    pre = h("pre", { tabindex: "0" });
    log.replaceChildren(h("div", { cls: "bar" }, h("h3", { cls: "grow" }, "Log"),
      h("button", { cls: "plain", onclick: act(async () => { await navigator.clipboard.writeText([...pre.children].map((l) => l.textContent).join("\n")); toast("Log copied."); }) }, "Copy"),
      h("button", { cls: "plain", onclick: () => { app.logOpen = false; log.hidden = true; header(); } }, "Close")), pre);
  }
  return pre;
}

function header() {
  const here = route();
  const link = (tab, label, count) => h("a", { href: `#/p/${here.slug}/${tab}`, "aria-current": here.tab === tab && "page" }, label,
    count ? h("span", { cls: "count" }, String(count)) : null);
  const problems = app.project && app.project.slug === here.slug ? (app.project.last.problems || []).length : null;
  const job = app.job;
  const busy = running();
  const state = JSON.stringify([here, problems, job && [job.id, job.state, job.step, busy && job.seconds], app.logOpen]);
  if ($("top").dataset.state === state) return;
  $("top").dataset.state = state;
  $("top").replaceChildren(
    h("div", { cls: "where" }, h("a", { cls: "brand", href: "#/", title: "All projects" }, "EE2Native"),
      problems !== null && app.project ? h("span", { cls: "soft" }, app.project.name) : null),
    h("nav", { "aria-label": "Project" }, here.slug ? [link("port", WEB ? "Project" : "Port"), WEB ? null : link("problems", "Problems", problems), link("code", "Code"),
      link("text", "Text"), link("changes", "Changes")] : []),
    job ? h("div", { cls: "job" },
      h("span", { cls: job.state === "failed" ? "bad" : "soft" }, busy ? `${job.step || (job.title === "Run the port" ? "The port is running" : job.title)}, ${clock(job.seconds)}`
        : job.state === "failed" ? `${job.title} failed` : job.state === "stopped" ? `${job.title}: stopped` : `${job.title}: finished`),
      busy ? h("button", { onclick: act(() => api("stop")) }, "Stop") : null,
      h("button", { "aria-expanded": String(app.logOpen), onclick: () => {
        app.logOpen = !app.logOpen; $("log").hidden = !app.logOpen; header();
        const pre = logPanel(); pre.scrollTop = pre.scrollHeight; } }, app.logOpen ? "Hide log" : "Show log")) : "");
}

// ---- start page ----------------------------------------------------------------------------------------------

function size(bytes) { return bytes > 1e9 ? `${(bytes / 1e9).toFixed(1)} GB` : bytes > 1e6 ? `${(bytes / 1e6).toFixed(1)} MB` : `${Math.ceil(bytes / 1000)} KB`; }

function chooseFile(title, onChoose, folders = false) {
  if (WEB) { WEB.choose(folders, onChoose, (error) => toast(error.message)); return; }
  const list = h("div", { cls: "list files" });
  const where = h("input", { "aria-label": "Folder", cls: "mono grow", onkeydown: (e) => { if (e.key === "Enter") show(where.value); } });
  let current = "";
  const choose = (path) => { window.close(); localStorage.setItem("folder", current); onChoose(path); };
  async function show(path) {
    let found;
    try { found = await api("browse", { path }); } catch (error) { if (current || !path) toast(error.message); else await show("~"); return; }
    current = where.value = found.path;
    up.disabled = found.parent === null;
    up.onclick = () => show(found.parent);
    list.replaceChildren(...found.folders.map((f) => h("button", { onclick: () => show(f.path) }, h("span", {}, f.name), h("span", { cls: "soft" }, "folder"))),
      ...found.files.map((f) => h("button", { onclick: () => choose(f.path) }, h("span", {}, f.name), h("span", { cls: "soft" }, size(f.size)))));
    if (!list.childElementCount) list.append(h("p", { cls: "empty" }, "This folder is empty."));
  }
  const up = h("button", {}, "Up");
  const window = dialog(title, h("div", { cls: "stack" }, h("div", { cls: "row" }, up, where), list),
    folders ? [["Use this folder", async () => choose(current), "main"]] : []);
  show(localStorage.getItem("folder") || "~");
}

const last = (path) => path.split(/[\\/]/).filter(Boolean).pop() || "";

function homePage() {
  const { ready, projects } = app.state;
  if (!ready) return setupPage();
  const source = h("input", { cls: "grow mono", placeholder: WEB ? "Nothing chosen yet" : "Path of the file or folder", "aria-label": "Disc image, folder or program", value: WEB ? last(app.form.source) : app.form.source, readonly: Boolean(WEB),
    oninput: () => { app.form.source = source.value; } });
  const name = h("input", { placeholder: "My Game", value: app.form.name, oninput: () => { app.form.name = name.value; } });
  const pick = (path) => {
    app.form.source = path;
    source.value = WEB ? last(path) : path;
    if (!name.value && !/\.zip$/i.test(path)) name.value = app.form.name = last(path).replace(/\.\w{2,4}$/, "").replace(/_+/g, " ");
  };
  const state = (p) => p.steps.picture === 2 ? h("span", { cls: "good" }, "Shows a picture") : p.steps.built ? "Built" :
    p.steps.recompiled ? "Translated" : p.steps.analyzed ? "Analysed" : "New";
  return h("div", { cls: "stack wide" },
    h("section", { cls: "stack" }, h("h1", {}, "Projects"),
      projects.length ? h("div", { cls: "list" }, projects.map((p) => h("a", { cls: "item", href: `#/p/${p.slug}` },
        h("strong", { cls: "grow" }, p.name), h("span", { cls: "mono soft" }, p.serial || p.program), h("span", {}, state(p)))))
        : h("p", { cls: "soft" }, WEB ? "Nothing here yet. Open your first game below." : "Nothing here yet. Make your first port below.")),
    h("form", { cls: "panel stack", onsubmit: (e) => e.preventDefault() }, h("h2", {}, WEB ? "New project" : "New port"),
      h("p", { cls: "soft" }, "Choose your own disc image (.iso, or the .bin of a CD game), a folder with the files of a disc, a PS2 program (.elf), or a project file (.zip)" + (WEB ? " that you downloaded here." : " from the website.")),
      WEB ? h("p", { cls: "soft" }, "Your files stay on this computer: this page reads them here and sends them nowhere. Projects are kept in this browser.") : null,
      h("div", { cls: "row" }, source, h("button", { type: "button", onclick: () => chooseFile("Choose a disc image or program", pick) }, "Choose file"),
        h("button", { type: "button", onclick: () => chooseFile("Choose a folder", pick, true) }, "Choose folder")),
      h("div", { cls: "row" }, h("label", { cls: "field" }, "Name", name)),
      h("div", { cls: "row" }, h("button", { cls: "main", disabled: running(), onclick: act(() => start("new", { source: app.form.source, name: name.value })) }, WEB ? "Open it" : "Make the port"),
        h("span", { cls: "soft" }, running() ? "Another job is running." : WEB ? "A small program takes a few seconds, a large game some minutes." : "A small program takes a few minutes, a large game much longer."),
        WEB ? h("button", { type: "button", cls: "plain", disabled: running(), onclick: act(() => WEB.demo((path) => start("new", { source: path, name: "Demo" }))) }, "Try it with the demo program") : null)),
    WEB ? h("p", { cls: "soft" }, "EE2Native is free software. ", h("a", { href: "https://github.com/YousefAshraf4/EE2Native/blob/main/docs/GUIDE.md" }, "Guide"), ", ",
      h("a", { href: "https://github.com/YousefAshraf4/EE2Native" }, "source code"), ".") : null);
}

function setupPage() {
  const list = h("div", { cls: "list" }, h("p", { cls: "soft" }, "Looking at this computer…"));
  const button = h("button", { cls: "main", disabled: true, onclick: act(() => start("setup")) }, "Set up EE2Native");
  api("check").then((items) => {
    const missing = items.filter((i) => i.required && !i.ok);
    button.disabled = missing.length > 0 || running();
    list.replaceChildren(...items.map((i) => h("div", {}, h("div", { cls: "grow stack" }, h("div", {}, h("strong", {}, i.name), " ", h("span", { cls: "soft" }, i.why)),
      !i.ok && i.hint ? h("div", { cls: "row" }, h("code", { cls: "grow" }, i.hint), h("button", { onclick: act(async () => { await navigator.clipboard.writeText(i.hint); toast("Copied. Paste it into a terminal."); }) }, "Copy")) : null),
      h("span", { cls: i.ok ? "good" : i.required ? "bad" : "warn" }, i.ok ? "Ready" : i.required ? "Missing" : "Optional, missing"))));
  }).catch((error) => toast(error.message));
  return h("div", { cls: "stack wide" }, h("h1", {}, "Set up this computer"),
    h("p", { cls: "soft" }, "EE2Native builds its recompiler once, which takes several minutes. Install what is missing first, then start EE2Native again."),
    list, h("div", { cls: "row" }, button));
}

// ---- one project ---------------------------------------------------------------------------------------------

const screenUrl = () => `/screen?slug=${slug()}&key=${encodeURIComponent(KEY)}&t=${Date.now()}`;

function portPage(p) {
  const { steps } = p;
  const busy = running();
  const playing = own() && ["Run the port", "Test and fix"].includes(app.job.title);
  const list = [["Read and analysed", `${p.functions.toLocaleString("en")} functions found`, steps.analyzed], ["Translated to C++", "The game's machine code as C++ files", steps.recompiled]];
  if (WEB) list.push(["Build and play", "On a computer, with the project that you download here", false]);
  else list.push(["Built", "A program for this computer", steps.built], ["Shows a picture", p.last.when ? result(p) : "Run it to find out", steps.picture === 2]);
  const next = list.findIndex((s) => !s[2]);
  const image = p.screen || playing ? h("img", { src: screenUrl(), alt: "Last picture of the port", "data-live": true, onerror: (e) => { e.target.style.visibility = "hidden"; }, onload: (e) => { e.target.style.visibility = ""; } }) : null;
  const job = (label, what, options = {}, cls = "") => h("button", { cls, disabled: busy, onclick: act(() => start(what, options)) }, label);
  return h("div", { cls: "stack wide" },
    h("div", { cls: "stack" }, h("h1", {}, p.name), p.candidates.length > 1 || p.candidates.length && !p.candidates.includes("disc/" + p.program) ? programChoice(p) : null,
      p.partial && !WEB ? discChoice(p) : null),
    h("div", { cls: "port" },
      h("div", { cls: "stack wide" },
        h("ol", { cls: "steps" }, list.map(([title, text, done], i) => h("li", { cls: done ? "done" : i === next ? "now" : "" },
          h("span", { cls: "dot" }, done ? "✓" : String(i + 1)), h("span", {}, title, h("br"), h("small", {}, text))))),
        WEB ? h("div", { cls: "row" }, steps.recompiled ? h("button", { cls: "main", disabled: busy, onclick: act(() => WEB.download(p.slug)) }, "Download the project") : null,
          job(steps.recompiled ? SAY.again : SAY.make, "make", {}, steps.recompiled ? "" : "main"))
          : h("div", { cls: "row" }, steps.built ? [job("Play", "run", {}, "main"), job("Test and fix", "autofix"), job("Build again", "make")] : job("Build the port", "make", {}, "main")),
        steps.built ? h("p", { cls: "soft" }, "“Test and fix” runs the port by itself, applies fixes that are safe to try, and repeats. The keys: arrows and WASD, X is Cross, C is Circle, Enter is Start.") : null),
      WEB ? h("div", { cls: "panel stack" }, h("h2", {}, "Build and play it"), h("ol", {},
        h("li", {}, "Download the project. It has the code, your names and your changes."),
        h("li", {}, "Get ", h("a", { href: "https://github.com/YousefAshraf4/EE2Native#readme", target: "_blank", rel: "noopener" }, "EE2Native for Windows or Linux"), " on the computer that will run the port."),
        h("li", {}, "Choose the downloaded file there under “New port”. For a game, add its disc when EE2Native asks for it.")))
        : h("div", { cls: "screen" }, image || h("p", {}, "The picture of the last run appears here."))),
    h("div", { cls: "port" },
      h("div", { cls: "panel stack" }, h("h2", {}, "Files"), h("div", { cls: "row" },
        WEB ? null : h("button", { onclick: act(() => api("open", { slug: p.slug })) }, "Open the project's folder"),
        steps.analyzed ? job(WEB ? "Decompile everything for the download" : "Write all code to files", "decompile") : null,
        steps.built ? h("button", { disabled: busy, onclick: () => pack(p) }, "Pack for another computer") : null,
        h("button", { cls: "danger", disabled: own(), onclick: () => remove(p) }, "Delete"))),
      h("div", { cls: "panel" }, h("dl", { cls: "facts" }, [["Program", p.program], ["Serial", p.serial && `${p.serial} (${p.region})`], ["CRC", p.crc], ["Made from", p.source],
        ["Loaded code", p.modules.map((m) => `${m.functions.toLocaleString("en")} functions ${m.program ? `of ${m.program}` : `at ${hex(m.addr)}`}`).join(", ")]]
        .filter((f) => f[1]).map(([k, v]) => [h("dt", {}, k), h("dd", { cls: "mono" }, v)])))));
}

function result(p) {
  const count = (p.last.problems || []).length;
  return (p.last.picture === 2 ? "Seen in the last run" : p.last.picture === 1 ? "The screen stayed one colour" : "No picture in the last run")
    + (count ? `, ${count} problem${count > 1 ? "s" : ""}` : "");
}

function programChoice(p) {
  const select = h("select", { "aria-label": "Program" }, p.candidates.map((c) => h("option", { value: c }, c.replace(/^disc\//, ""))));
  return h("div", { cls: "panel stack" }, h("p", {}, `This disc has more programs than ${p.program}. If the port ends at once, the game itself may be in another one.`),
    h("div", { cls: "row" }, select, h("button", { onclick: act(async () => { await api("use_program", { slug: p.slug, program: select.value }); toast(`Changed. ${SAY.again}.`); await draw(true); }) }, "Use this program")));
}

function discChoice(p) {
  const add = (path) => start("disc", { source: path }).catch((error) => toast(error.message));
  return h("div", { cls: "panel stack" }, h("p", {}, "This project came from the website with only the game's program. Choose your disc, so that the port finds the game's other files."),
    h("div", { cls: "row" }, h("button", { cls: "main", disabled: running(), onclick: () => chooseFile("Choose the disc image", add) }, "Choose the disc image"),
      h("button", { disabled: running(), onclick: () => chooseFile("Choose the folder with the disc's files", add, true) }, "Choose a folder")));
}

function pack(p) {
  const disc = h("input", { type: "checkbox" });
  dialog("Pack for another computer", h("div", { cls: "stack" },
    h("p", {}, "Makes a folder that runs without EE2Native. Without the disc files, whoever gets it needs their own copy of the disc."),
    h("label", { cls: "check" }, disc, "Include the disc files, for your own use")),
    [["Pack", () => start("export", { disc: disc.checked }), "main"]]);
}

function remove(p) {
  dialog(`Delete ${p.name}?`, h("p", {}, WEB ? "This removes the project with your names, notes and your own C++ code from this browser. The file you made it from stays." : "This removes the project's folder with the port, your names, notes and your own C++ code. The disc image you made it from stays."),
    [["Delete the project", async () => { await api("delete", { slug: p.slug }); app.state = await api("state"); location.hash = "#/"; }, "danger"]]);
}

function problemsPage(p) {
  const problems = p.last.problems || [];
  const on = (fix) => p.fixes.some((f) => f.addr === fix.addr && f.kind === fix.kind);
  const apply = (fix) => act(async () => {
    await api("add_fix", { slug: p.slug, kind: fix.kind, addr: fix.addr, note: "from the problems page" });
    toast(fix.kind === "entry" ? "Added. Build the port again to use it." : "Added. It works from the next run.");
    await draw(true);
  });
  return h("div", { cls: "stack" }, h("h1", {}, "Problems"),
    h("p", { cls: "soft" }, p.last.when ? `From the last run, ${new Date(p.last.when * 1000).toLocaleString()}. ${result(p)}.` : "Run the port to see what stops it."),
    problems.length ? problems.map((x) => h("article", { cls: "panel problem" }, h("div", { cls: "row" }, h("h2", { cls: "grow" }, x.title), x.count > 1 ? h("span", { cls: "tag" }, `${x.count.toLocaleString("en")} times`) : null),
      h("p", {}, x.detail), x.fixes.length ? h("div", { cls: "row" }, x.fixes.map((f) => [h("button", { disabled: on(f), onclick: apply(f) }, on(f) ? `${f.label}: added` : f.label),
        h("a", { cls: "mono", href: `#/p/${p.slug}/code/${hex(f.addr)}` }, hex(f.addr))])) : null)) : p.last.when ? h("p", {}, "The last run had no problems that EE2Native recognises.") : null,
    h("div", { cls: "row" }, h("button", { cls: "main", disabled: running() || !p.steps.built, onclick: act(() => start("autofix")) }, "Test and fix"),
      h("button", { disabled: running() || !p.steps.built, onclick: act(() => start("run")) }, "Play"),
      h("button", { disabled: running(), onclick: act(() => start("make")) }, "Build again")));
}

// ---- code ----------------------------------------------------------------------------------------------------

const WORDS = new Set("if else for while do return switch case default break continue goto struct union enum typedef sizeof static const void int char short long float double unsigned signed bool auto s8 u8 s16 u16 s32 u32 s64 u64 f32 f64 M2C_UNK M2C_ERROR true false nullptr".split(" "));
const TOKEN = /(\/\*[\s\S]*?\*\/|\/\/[^\n]*)|("(?:[^"\\\n]|\\.)*"|'(?:[^'\\\n]|\\.)*')|(\b0x[0-9a-fA-F]+\b|\b\d[\d.]*f?\b)|([A-Za-z_]\w*)/g;

function highlight(text, links) {
  const out = [];
  let end = 0;
  for (const m of text.matchAll(TOKEN)) {
    if (m.index > end) out.push(text.slice(end, m.index));
    end = m.index + m[0].length;
    const address = m[4] && (links.get(m[4]) ?? (/^(?:sub|func)_(?!0{8})([0-9A-Fa-f]{8})$/.exec(m[4]) || [])[1]);
    if (address !== undefined && address !== "") out.push(h("a", { href: `#/p/${slug()}/code/${typeof address === "number" ? hex(address) : address}` }, m[0]));
    else out.push(m[1] || m[2] || m[3] || WORDS.has(m[4]) ? h("span", { cls: m[1] ? "x" : m[2] ? "s" : m[3] ? "n" : "k" }, m[0]) : m[0]);
  }
  out.push(text.slice(end));
  return out;
}

async function nameRows(box, more = false) {
  const { search } = app.names;
  app.names.skip = more ? app.names.skip : 0;
  const found = await api("functions", { slug: slug(), search, skip: app.names.skip });
  if (search !== app.names.search) return;
  if (!more) box.replaceChildren(); else box.lastElementChild.remove();
  const current = parseInt(route().item, 16);
  box.append(...found.rows.map((f) => h("a", { href: `#/p/${slug()}/code/${hex(f.addr)}`, cls: f.own ? "own" : "", "data-addr": f.addr, title: f.name,
    "aria-current": f.addr === current && "true" }, h("span", {}, f.name + (f.note ? " *" : "")), h("span", {}, hex(f.addr)))));
  app.names.skip += found.rows.length;
  if (app.names.skip < found.total) box.append(h("button", { cls: "plain", onclick: act(() => nameRows(box, true)) }, `Show more (${(found.total - app.names.skip).toLocaleString("en")} left)`));
  if (!found.total) box.append(h("p", { cls: "empty" }, "No function matches."));
}

function codePage(p) {
  const rows = h("nav", { cls: "rows", "aria-label": "Functions" });
  let timer;
  const search = h("input", { type: "search", placeholder: "Find a name or address", "aria-label": "Find a function", value: app.names.search, oninput: () => {
    clearTimeout(timer);
    timer = setTimeout(() => { app.names.search = search.value; nameRows(rows).catch((e) => toast(e.message)); }, 150);
  } });
  nameRows(rows).catch((e) => toast(e.message));
  return h("div", { cls: "browser" }, h("div", { cls: "names" }, h("div", { cls: "search" }, search), rows),
    h("div", { cls: "reader", id: "reader" }, h("p", { cls: "empty" }, "Choose a function to read it as C, as assembly, or as the C++ that the port runs.")), h("aside", { cls: "side", id: "side" }));
}

async function showFunction(item) {
  const reader = $("reader");
  if (!reader || !item) return;
  const f = await api("function", { slug: slug(), addr: item });
  document.querySelectorAll(".names a[aria-current]").forEach((a) => a.removeAttribute("aria-current"));
  const row = document.querySelector(`.names a[data-addr="${f.addr}"]`);
  if (row) { row.setAttribute("aria-current", "true"); row.scrollIntoView({ block: "nearest" }); }
  const links = new Map(f.calls.map((c) => [c.name, c.addr]));
  const pre = h("pre", { cls: "code", tabindex: "0" });
  const views = [["c", "C"], ["asm", "Assembly"], ["cpp", WEB ? "C++" : "C++ of the port"]];
  const tabs = h("div", { cls: "tabs", role: "group", "aria-label": "View" });
  async function show(view) {
    localStorage.setItem("view", view);
    tabs.replaceChildren(...views.map(([id, label]) => h("button", { "aria-pressed": String(id === view), onclick: () => show(id) }, label)));
    pre.replaceChildren(h("span", { cls: "x" }, view === "c" ? "Decompiling…" : "Loading…"));
    let text;
    try { text = await api("code", { slug: slug(), addr: f.addr, view }); } catch (error) { text = `// ${error.message}`; }
    if (localStorage.getItem("view") === view && pre.isConnected) { pre.replaceChildren(...highlight(text, links)); pre.scrollTop = 0; }
  }
  const title = h("input", { cls: "title", value: f.name, "aria-label": "Name of the function", spellcheck: "false", title: "Click to give it a name of your own",
    onkeydown: (e) => { if (e.key === "Enter") title.blur(); if (e.key === "Escape") { title.value = f.name; title.blur(); } },
    onblur: async () => {
      const name = title.value.trim();
      if (name === f.name) return;
      try { await api("rename", { slug: slug(), addr: f.addr, name: name === f.original ? "" : name }); } catch (error) { toast(error.message); title.value = f.name; return; }
      await nameRows(document.querySelector(".names .rows"));
      await showFunction(item);
    } });
  const fix = (kind) => act(async () => { await api("add_fix", { slug: slug(), kind, addr: f.addr }); toast(SAY.added); await showFunction(item); });
  const skipped = f.fixes.find((x) => x.kind !== "entry" && x.addr === f.addr);
  reader.replaceChildren(h("div", { cls: "head" }, h("div", {}, title, h("div", { cls: "mono soft" }, `${hex(f.addr)} to ${hex(f.end)}, ${((f.end - f.addr) / 4).toLocaleString("en")} instructions`)),
    h("div", { cls: "row" }, tabs, h("span", { cls: "grow" }),
      skipped ? h("button", { onclick: act(async () => { await api("remove_fix", { slug: slug(), kind: skipped.kind, addr: f.addr }); await showFunction(item); }) }, "Stop skipping it")
        : [h("button", { onclick: fix("ret0") }, "Skip it"), h("button", { onclick: () => bind(f, item) }, "Bind")],
      h("button", { onclick: act(async () => { const path = await api("own_code", { slug: slug(), addr: f.addr }); await edit(path); await showFunction(item); }) }, f.sources.length ? "Edit your C++" : "Rewrite in C++"))), pre);
  const note = h("textarea", { "aria-label": "Note", placeholder: "What does it do?", value: f.note, onchange: async () => {
    try { await api("note", { slug: slug(), addr: f.addr, text: note.value }); toast("Note saved.", 2); } catch (error) { toast(error.message); } } });
  const group = (label, items, empty) => h("section", {}, h("h3", {}, label), items.length ? h("ul", {}, items.slice(0, 60).map((x) =>
    h("li", { title: x.name || x }, x.addr === undefined ? JSON.stringify(x) : h("a", { href: `#/p/${slug()}/code/${hex(x.addr)}` }, x.name)))) : h("p", { cls: "soft" }, empty));
  $("side").replaceChildren(h("section", { cls: "stack" }, h("h3", {}, "Note"), note),
    group("Called by", f.callers, f.pointers ? "Used through a pointer in data." : "Nothing calls it directly."), group("Calls", f.calls, "Nothing."), f.texts.length ? group("Text it uses", f.texts) : "");
  await show(localStorage.getItem("view") || "c");
}

function bind(f, item) {
  const name = h("input", { cls: "mono", placeholder: "sceCdRead" });
  dialog(`Bind ${f.name}`, h("div", { cls: "stack" }, h("p", {}, "When you recognise a function of the PS2 library, the engine can run its own version instead. Type the library's name of the function."),
    h("label", { cls: "field" }, "Library function", name)), [["Bind", async () => {
    await api("add_fix", { slug: slug(), kind: "bind", addr: f.addr, handler: name.value }); toast(SAY.added); await showFunction(item); }, "main"]]);
}

async function edit(path) {
  const area = h("textarea", { spellcheck: "false", "aria-label": path, value: await api("read_source", { slug: slug(), path }), onkeydown: (e) => {
    if (e.key === "Tab" && !e.shiftKey) { e.preventDefault(); area.setRangeText("    ", area.selectionStart, area.selectionEnd, "end"); } } });
  return new Promise((done) => {
    const { box } = dialog(path, area, [["Save", async () => { await api("write_source", { slug: slug(), path, text: area.value }); toast(`Saved. ${SAY.use}`); }, "main"],
      ...(WEB ? [] : [["Show the file", async () => { await api("open", { slug: slug(), what: "source", path }); return false; }]])], "editor");
    box.addEventListener("close", done);
    area.setSelectionRange(0, 0);
    area.scrollTop = 0;
  });
}

// ---- text and changes ----------------------------------------------------------------------------------------

function textPage(p) {
  const body = h("tbody");
  const total = h("span", { cls: "soft" });
  let skip = 0, timer;
  const search = h("input", { type: "search", cls: "grow", placeholder: "Find text", "aria-label": "Find text", oninput: () => { clearTimeout(timer); timer = setTimeout(() => fill(false), 150); } });
  const more = h("button", { onclick: act(() => fill(true)) }, "Show more");
  async function fill(add) {
    if (!add) skip = 0;
    const wanted = search.value;
    const found = await api("strings", { slug: p.slug, search: wanted, skip });
    if (wanted !== search.value) return;
    if (!add) body.replaceChildren();
    skip += found.rows.length;
    body.append(...found.rows.map((s) => h("tr", {}, h("td", { cls: "mono soft" }, hex(s.addr)), h("td", { cls: "text" }, s.text),
      h("td", {}, s.users.map((u) => h("a", { cls: "mono", href: `#/p/${p.slug}/code/${hex(u.addr)}` }, u.name))))));
    total.textContent = `${found.total.toLocaleString("en")} found`;
    more.hidden = skip >= found.total;
  }
  fill(false).catch((e) => toast(e.message));
  return h("div", { cls: "stack" }, h("h1", {}, "Text in the program"), h("div", { cls: "row" }, search, total),
    h("div", { cls: "list" }, h("table", {}, h("thead", {}, h("tr", {}, h("th", {}, "Address"), h("th", {}, "Text"), h("th", {}, "Used by"))), body)), h("div", {}, more));
}

function changesPage(p) {
  const LABELS = { ret0: "Skipped, answers 0", ret1: "Skipped, answers 1", reta0: "Skipped, answers its first value", entry: "Extra entry point" };
  const again = async (text) => { if (text) toast(text); await draw(true); };
  const place = (addr) => h("a", { cls: "mono", href: `#/p/${p.slug}/code/${hex(addr)}` }, p.names[hex(addr)] || hex(addr));
  const section = (title, text, rows, ...tools) => h("section", { cls: "stack" }, h("h2", {}, title), h("p", { cls: "soft" }, text),
    rows.length ? h("div", { cls: "list" }, rows) : null, tools.length ? h("div", { cls: "row fields" }, tools) : null);
  const field = (label, options) => { const input = h("input", options); return [h("label", { cls: "field" }, label, input), input]; };
  const [addrBox, addr] = field("Address", { cls: "mono", size: 10, placeholder: "00100000" });
  const [valueBox, value] = field("Value (hexadecimal)", { cls: "mono", size: 10, placeholder: "00000000" });
  const width = h("select", {}, h("option", { value: 4 }, "4 bytes"), h("option", { value: 2 }, "2 bytes"), h("option", { value: 1 }, "1 byte"));
  const when = h("select", {}, h("option", { value: "boot" }, "Once at the start"), h("option", { value: "frame" }, "In every frame"));
  const need = p.fixes.some((f) => f.kind === "entry") || p.patches.some((x) => x.code) || p.sources.length;
  return h("div", { cls: "stack wide" }, h("div", { cls: "row" }, h("h1", { cls: "grow" }, "Changes to the game"), h("button", { disabled: running(), onclick: act(() => start("make")) }, SAY.again)),
    need ? h("p", { cls: "soft" }, WEB ? "Extra entry points and patches to code work after translating again. The rest takes effect when the port is built on a computer."
      : "Your own C++, extra entry points and patches to code work after a new build. The rest works from the next run.") : null,
    section("Your own C++", "Rewrite a function from the Code page. The rest of the game keeps running as it is.",
      p.sources.map((s) => h("div", {}, h("code", { cls: "grow" }, s.path), s.replaces.map(place), s.hooks.map(place), h("button", { onclick: act(async () => { await edit(s.path); }) }, "Edit"),
        h("button", { cls: "danger", onclick: () => dialog(`Delete ${s.path}?`, h("p", {}, "The game's own function runs again after the next build."), [["Delete the file", async () => { await api("delete_source", { slug: p.slug, path: s.path }); await again(); }, "danger"]]) }, "Delete")))),
    section("Fixes", "Functions that the port skips or gets from the engine, and places that the recompiler had to be told about.",
      p.fixes.map((f) => h("div", {}, place(f.addr), h("span", { cls: "grow" }, f.kind === "bind" ? `Runs the engine's ${f.handler}` : LABELS[f.kind]), h("span", { cls: "soft" }, f.note),
        h("button", { onclick: act(async () => { await api("remove_fix", { slug: p.slug, kind: f.kind, addr: f.addr }); await again(); }) }, "Remove")))),
    section("Memory patches", "Values to write into the game's memory. Patch files made for PCSX2 (.pnach) work too.",
      p.patches.map((x) => h("div", {}, h("code", {}, `${hex(x.addr)} = ${x.value.toString(16).toUpperCase().padStart(x.size * 2, "0")}`), h("span", { cls: "grow" }, x.code ? "Changes code" : x.when === "boot" ? "Once at the start" : "In every frame"),
        h("span", { cls: "soft" }, x.note), h("button", { onclick: act(async () => { await api("remove_patch", { slug: p.slug, addr: x.addr }); await again(); }) }, "Remove"))),
      addrBox, valueBox, h("label", { cls: "field" }, "Size", width), h("label", { cls: "field" }, "When", when),
      h("button", { onclick: act(async () => { if (!addr.value || !value.value) throw new Error("Type an address and a value."); const code = await api("add_patch", { slug: p.slug, addr: addr.value, value: value.value, size: width.value, when: when.value }); await again(code ? `Added. ${SAY.use}` : SAY.added); }) }, "Add"),
      h("button", { onclick: () => chooseFile("Choose a .pnach file", async (path) => { try { const [n, skipped] = await api("import_pnach", { slug: p.slug, path }); await again(`${n} patches added${skipped ? `, ${skipped} not supported` : ""}.`); } catch (e) { toast(e.message); } }) }, "Import .pnach")),
    section("Function list from Ghidra", "When the program has no names, a list from Ghidra gives the recompiler better limits of the functions. The guide says how to make one.", [],
      h("button", { onclick: () => chooseFile("Choose the function list (.csv)", async (path) => { try { const n = await api("import_map", { slug: p.slug, path }); await again(`${n} functions imported. ${SAY.again} to use them.`); } catch (e) { toast(e.message); } }) }, "Import list")));
}

// ---- pages ---------------------------------------------------------------------------------------------------

async function draw(keep = false) {
  const here = route();
  const number = ++app.drawn;
  const page = $("page");
  let body;
  const slow = WEB && running() && setTimeout(() => {      // one worker does the job and answers the page
    if (number === app.drawn && !keep) page.replaceChildren(h("p", { cls: "soft" }, "EE2Native is busy. This page opens when the current step is done."));
  }, 700);
  try {
    if (!app.state || !here.slug) app.state = await api("state");
    if (here.slug) {
      const project = await api("project", { slug: here.slug });
      if (number !== app.drawn) return;
      app.project = project;
      const pages = { port: portPage, problems: problemsPage, code: codePage, text: textPage, changes: changesPage };
      const make = pages[here.tab] || portPage;
      body = make === portPage || project.steps.analyzed ? make(project)
        : h("div", { cls: "stack" }, h("h1", {}, project.name), h("p", {}, `This program has not been analysed yet. ${SAY.make} first.`), h("div", {}, h("button", { cls: "main", disabled: running(), onclick: act(() => start("make")) }, SAY.make)));
      document.title = `${project.name}, EE2Native`;
    } else {
      app.project = null;
      body = homePage();
      document.title = "EE2Native";
    }
  } catch (error) {
    body = h("div", { cls: "stack" }, h("h1", {}, "This page cannot be shown"), h("p", {}, error.message), h("div", {}, h("a", { href: "#/" }, "All projects")));
  }
  clearTimeout(slow);
  if (number !== app.drawn) return;
  const top = page.scrollTop;
  page.className = body.classList.contains("browser") ? "full" : "";
  page.replaceChildren(body);
  page.scrollTop = keep ? top : 0;
  header();
  if (here.tab === "code") await showFunction(here.item).catch((e) => toast(e.message));
}

window.addEventListener("hashchange", () => {
  const here = route();
  if (here.tab === "code" && here.slug === (app.project || {}).slug && $("reader")) {
    header();
    showFunction(here.item).catch((e) => toast(e.message));
  } else draw();
});

(async () => {
  await poll();
  await draw();
  setInterval(() => { if (!document.hidden && !app.lost) poll(); }, 1000);
})();
