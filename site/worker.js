// Runs EE2Native's own Python code in the browser, away from the page so that the page stays usable.
import { loadPyodide } from "./pyodide/pyodide.mjs";
import disassembler from "./tools/disasm.mjs";
import analyzer from "./tools/ps2_analyzer.mjs";
import recompiler from "./tools/ps2_recomp.mjs";
import { Store } from "./store.js";

const TOOLS = { ps2_analyzer: analyzer, ps2_recomp: recompiler };
const here = (path) => new URL(path, import.meta.url).href;
const tell = (kind, data) => postMessage({ kind, ...data });
const ready = {};                                // an instance of each tool, made ahead: Python cannot wait for one
const compiled = {};
let python, store, page, busy = false, turn = Promise.resolve();

/** A fresh instance of a tool, that sees the same files as Python. */
async function prepare() {
  for (const [name, make] of Object.entries(TOOLS)) {
    if (ready[name]) continue;
    const lines = [];
    const tool = await make({
      instantiateWasm: (imports, done) => { const made = new WebAssembly.Instance(compiled[name], imports); done(made, compiled[name]); return made.exports; },
      print: (line) => lines.push(line), printErr: (line) => lines.push(line), thisProgram: name,
    });
    tool.FS.mkdirTree("/ee2n");
    tool.FS.mount(tool.PROXYFS, { root: "/ee2n", fs: python.FS }, "/ee2n");
    ready[name] = { tool, lines };
  }
}

function runTool(name, args, folder) {
  const { tool, lines } = ready[name];
  delete ready[name];
  let code;
  try {
    tool.FS.chdir(folder);
    code = tool.callMain(JSON.parse(args));
  } catch (error) {
    if (typeof error === "object" && error?.name === "ExitStatus") code = error.status;
    else { lines.push(`The program ended by itself: ${error?.message || error}`); code = 1; }
  }
  return JSON.stringify([code, lines.join("\n")]);
}

async function start() {
  tell("progress", { text: "Starting Python" });
  const fetched = Promise.all([...Object.keys(TOOLS)].map(async (name) => {
    compiled[name] = await WebAssembly.compileStreaming(fetch(here(`./tools/${name}.wasm`)));
  }));
  const code = fetch(here("./ee2native.zip")).then((answer) => { if (!answer.ok) throw new Error("ee2native.zip is missing."); return answer.arrayBuffer(); });
  const words = disassembler({ locateFile: (name) => here(`./tools/${name}`) });
  python = await loadPyodide({ indexURL: here("./pyodide/") });
  tell("progress", { text: "Loading the recompiler" });
  python.FS.mkdirTree("/app");
  python.unpackArchive(await code, "zip", { extractDir: "/app" });
  await fetched;
  const dis = await words;
  python.registerJsModule("ee2n_page", {
    log: (text) => tell("log", { text }),
    job: (text) => tell("job", { job: JSON.parse(text) }),
    run_tool: runTool,
    decode: (word, address) => dis._decode(word, address) * 2 ** 32 + (dis._branch_target() >>> 0),
    instruction_text: (word, address, name) => { dis.stringToUTF8(name, dis._name_buffer(), 512); return dis.UTF8ToString(dis._text(word, address)); },
  });
  tell("progress", { text: "Opening your projects" });
  store = new Store(python.FS);
  await store.open();
  python.runPython("import sys; sys.path.insert(0, '/app')");
  page = python.pyimport("ee2n_web");
  await prepare();
  tell("ready");
}

/** Goes on with a job, and answers the page between its steps. */
async function work() {
  busy = true;
  let saved = Date.now(), more = true;
  while (more) {
    await new Promise((next) => setTimeout(next));
    await (turn = turn.then(async () => {
      const began = Date.now();
      more = page.step();
      await prepare();
      if (!more || Date.now() - began > 1000 || Date.now() - saved > 20000) { await store.save(page.current()); saved = Date.now(); }
    }));
  }
  busy = false;
  tell("rest");
}

let mounts = 0;
/** Files that the user chose, as files for Python. They are read in place, so a whole disc does not fill the memory. */
function mount(files) {
  const folder = `/chosen/${++mounts}`;
  python.FS.mkdirTree(folder);
  python.FS.mount(python.FS.filesystems.WORKERFS, { blobs: files.map(({ name, file }) => ({ name, data: file })) }, folder);
  return files.length === 1 && !files[0].name.includes("/") ? `${folder}/${files[0].name}` : `${folder}/${files[0].name.split("/")[0]}`;
}

async function answer({ id, name, options, files }) {
  try {
    if (name === "mount") return postMessage({ id, result: mount(files) });
    await store.load(options.slug);
    const reply = JSON.parse(page.request(name, JSON.stringify(options)));
    if (reply.error !== undefined) return postMessage({ id, error: reply.error });
    if (name === "pack") {
      const data = python.FS.readFile(reply.result.path);
      page.forget(reply.result.path);
      return postMessage({ id, result: { name: reply.result.name, data } }, [data.buffer]);
    }
    await store.save(options.slug);
    postMessage({ id, result: reply.result });
    if (name === "start" && !busy) work().catch((error) => tell("broken", { text: String(error?.message || error) }));
  } catch (error) {
    postMessage({ id, error: error?.name === "QuotaExceededError" ? "The browser has no more room for projects. Download and delete one." : String(error?.message || error) });
  }
}

onmessage = ({ data }) => {
  if (data.name === "cancel") { page?.cancel(); return; }
  turn = turn.then(() => answer(data));
};

// Two pages that write the same projects would undo each other's work.
navigator.locks.request("ee2native", { ifAvailable: true }, async (lock) => {
  if (!lock) return false;
  await start();
  return new Promise(() => {});
}).then(async (had) => {
  if (had !== false) return;
  tell("progress", { text: "EE2Native is already open in another tab. Close it there to go on here." });
  await navigator.locks.request("ee2native", async () => { await start(); return new Promise(() => {}); });
}).catch((error) => tell("broken", { text: String(error?.message || error) }));
