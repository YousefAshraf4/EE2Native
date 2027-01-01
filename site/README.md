# The website version

EE2Native without an installation: a folder of plain files that any web server can offer. Everything runs in the visitor's browser.

| File | What it is |
| --- | --- |
| `build.py` | Makes the folder. |
| `CMakeLists.txt`, `disasm.c` | The recompiler, the analyzer and the disassembler as WebAssembly, from the sources in `engine`. |
| `worker.js` | Runs Python ([Pyodide](https://pyodide.org)) in a worker and connects it with the tools. |
| `ee2n_web.py`, `rabbitizer.py` | Replace what a page cannot have: processes, threads and the native disassembler. |
| `store.js` | Keeps the projects in the browser (IndexedDB). |
| `page.js`, `index.html` | The page. The rest of it is the same `app.js` and `style.css` that the desktop version uses. |

To make it, install Git, CMake, Ninja and [Emscripten](https://emscripten.org/docs/getting_started/downloads.html), and run this in the main folder:

```
python site/build.py --out website --serve
```

It needs a web server; opening `index.html` as a file does not work. The server has to send `.wasm` files as `application/wasm` and `.mjs` files as `text/javascript`, which common ones do.

`.github/workflows/site.yml` builds the website after every change, uses it in Chrome (`tests/site.mjs`), and publishes the main branch on GitHub Pages. In a copy of this repository, turn that on once under *Settings > Pages > Source: GitHub Actions*.
