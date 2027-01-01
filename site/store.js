// Keeps the projects in this browser (IndexedDB). EE2Native's Python code sees them as ordinary files under ROOT.
const ROOT = "/ee2n/projects";
const PACKED = "port/generated/";                 // thousands of files that always change together: one record
const SKIPPED = ["port/output/", "cache/copies/"]; // made again when they are needed
const MARKS = ["cache/analysis.json", "port/generated/register_functions.cpp"]; // what the list of projects looks at

const wait = (request) => new Promise((done, failed) => {
  request.onsuccess = () => done(request.result);
  request.onerror = () => failed(request.error);
});
const through = (stream, data) => new Response(new Blob([data]).stream().pipeThrough(stream)).arrayBuffer();

export class Store {
  constructor(fs) { this.fs = fs; this.known = new Map(); this.loaded = new Set(); }

  async open() {
    const request = indexedDB.open("ee2native", 1);
    request.onupgradeneeded = () => request.result.createObjectStore("files");
    this.db = await wait(request);
    const keys = await wait(this.files("readonly").getAllKeys());
    const heads = keys.filter((k) => /^[^/]+\/project\.json$/.test(k));
    for (const key of heads) {
      this.write(key, await wait(this.files("readonly").get(key)));
      const slug = key.split("/")[0];
      for (const mark of MARKS) if (keys.includes(`${slug}/${mark}`) || mark.startsWith(PACKED) && keys.includes(`${slug}/${PACKED}`)) this.write(`${slug}/${mark}`, new Uint8Array());
    }
  }

  files(mode) { return this.db.transaction("files", mode, { durability: "relaxed" }).objectStore("files"); }

  write(key, data) {
    const path = `${ROOT}/${key}`;
    this.fs.mkdirTree(path.slice(0, path.lastIndexOf("/")));
    this.fs.writeFile(path, new Uint8Array(data));
  }

  /** Brings all files of a project into memory, once. */
  async load(slug) {
    if (!slug || this.loaded.has(slug)) return;
    const range = IDBKeyRange.bound(`${slug}/`, `${slug}0`);   // "0" follows "/"
    const files = this.files("readonly");
    const [keys, values] = await Promise.all([wait(files.getAllKeys(range)), wait(files.getAll(range))]);
    if (!keys.length) return;
    for (const [i, key] of keys.entries()) {
      if (key.endsWith(PACKED)) await this.unpack(key, values[i]);
      else this.write(key, values[i]);
    }
    this.loaded.add(slug);
    this.known.set(slug, this.look(slug));
  }

  /** {path inside the project: a mark that changes with the file}. */
  look(slug) {
    const found = new Map();
    const walk = (folder, prefix) => {
      for (const name of this.fs.readdir(folder)) {
        if (name === "." || name === "..") continue;
        const stat = this.fs.stat(`${folder}/${name}`);
        if (!this.fs.isDir(stat.mode)) found.set(prefix + name, `${stat.size} ${+stat.mtime}`);
        else if (!SKIPPED.includes(`${prefix}${name}/`)) walk(`${folder}/${name}`, `${prefix}${name}/`);
      }
    };
    if (this.fs.analyzePath(`${ROOT}/${slug}`).exists) walk(`${ROOT}/${slug}`, "");
    return found;
  }

  /** Writes what has changed in a project since the last time. */
  async save(slug) {
    if (!slug) return;
    const before = this.known.get(slug) || new Map(), now = this.look(slug);
    const changed = [...now].filter(([path, mark]) => before.get(path) !== mark).map(([path]) => path);
    const gone = [...before.keys()].filter((path) => !now.has(path));
    if (!changed.length && !gone.length) return;
    const pack = [...changed, ...gone].some((path) => path.startsWith(PACKED));
    const made = pack && [...now.keys()].filter((path) => path.startsWith(PACKED));
    const packed = made && made.length ? await this.pack(slug, made) : null;
    const files = this.files("readwrite");
    for (const path of changed) if (!path.startsWith(PACKED)) files.put(this.fs.readFile(`${ROOT}/${slug}/${path}`), `${slug}/${path}`);
    for (const path of gone) if (!path.startsWith(PACKED)) files.delete(`${slug}/${path}`);
    if (packed) files.put(packed, `${slug}/${PACKED}`);
    else if (pack) files.delete(`${slug}/${PACKED}`);
    await new Promise((done, failed) => {
      files.transaction.oncomplete = done;
      files.transaction.onabort = () => failed(files.transaction.error);
    });
    this.known.set(slug, now);
    if (now.size) this.loaded.add(slug); else { this.loaded.delete(slug); this.known.delete(slug); }
  }

  async pack(slug, paths) {
    const data = paths.map((path) => this.fs.readFile(`${ROOT}/${slug}/${path}`));
    const head = new TextEncoder().encode(JSON.stringify(paths.map((path, i) => [path, data[i].length])));
    return through(new CompressionStream("gzip"), new Blob([new Uint32Array([head.length]), head, ...data]));
  }

  async unpack(key, value) {
    const data = new Uint8Array(await through(new DecompressionStream("gzip"), value));
    const size = new DataView(data.buffer).getUint32(0, true);
    let at = 4 + size;
    for (const [path, length] of JSON.parse(new TextDecoder().decode(data.subarray(4, at)))) {
      this.write(key.slice(0, -PACKED.length) + path, data.subarray(at, at + length));
      at += length;
    }
  }
}
