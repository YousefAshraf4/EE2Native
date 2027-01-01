"use strict";
// Connects the app window (app.js) with the worker that runs EE2Native in this browser.
window.EE2N_WEB = (() => {
  const questions = new Map();
  const chosen = [];                              // files that the user chose, for a new worker after a stop
  let worker, ready, number = 0, job = null, lines = [], dropped = 0, began = 0, ended = 0, resting = true, broken = "";

  const progress = (text) => { const place = document.getElementById("starting"); if (place) place.textContent = text; };

  function log(text) {
    lines.push(...text.split("\n"));
    if (lines.length > 20000) { dropped += lines.length - 15000; lines = lines.slice(-15000); }
  }

  function begin() {
    resting = true;
    worker = new Worker("worker.js", { type: "module" });
    ready = new Promise((done, failed) => {
      const fail = (text) => { broken = text; progress(text); failed(new Error(text)); stop(text); };
      worker.onerror = (event) => fail(event.message || "This browser cannot run EE2Native. Use a current version of Chrome, Edge, Firefox or Safari.");
      worker.onmessage = ({ data }) => {
        if (data.kind === "progress") progress(data.text + (data.text.endsWith(".") ? "" : "…"));
        else if (data.kind === "ready") done();
        else if (data.kind === "log") log(data.text);
        else if (data.kind === "rest") resting = true;
        else if (data.kind === "broken") fail(`EE2Native could not go on: ${data.text}`);
        else if (data.kind === "job") {
          if (!job || job.id !== data.job.id) { lines = []; dropped = 0; began = Date.now(); resting = false; }
          job = data.job;
          ended = Date.now();
        } else if (questions.has(data.id)) {
          const [answer, refuse] = questions.get(data.id);
          questions.delete(data.id);
          if (data.error !== undefined) refuse(new Error(data.error)); else answer(data.result);
        }
      };
    });
    ready.catch(() => {});
  }

  /** Nothing can interrupt Python in a worker, so a job that does not listen ends together with its worker. */
  function stop(text) {
    worker.terminate();
    for (const [, refuse] of questions.values()) refuse(new Error(text));
    questions.clear();
    if (job && job.state === "running") { job = { ...job, state: "stopped" }; ended = Date.now(); log("Stopped."); }
  }

  async function ask(name, options = {}, files) {
    await ready;
    return new Promise((answer, refuse) => {
      const id = ++number;
      questions.set(id, [answer, refuse]);
      worker.postMessage({ id, name, options, files });
    });
  }

  const own = {
    job: ({ after = 0 }) => job && { ...job, seconds: Math.round(((job.state === "running" ? Date.now() : ended) - began) / 1000),
      lines: lines.slice(Math.max(0, after - dropped)).slice(-4000), position: dropped + lines.length },
    async stop() {
      if (!job || job.state !== "running") return;
      const { id } = job;
      worker.postMessage({ name: "cancel" });
      await new Promise((next) => setTimeout(next, 1500));
      if (job.id !== id || job.state !== "running") return;      // it has ended, and another one may run by now
      stop("Stopped.");
      begin();
      for (const files of chosen) await ask("mount", {}, files);
    },
    async start(options) {
      if (!resting) throw new Error(`“${job.title}” is still running. Stop it or wait for it to finish.`);
      navigator.storage?.persist?.();              // asks the browser to keep the projects when it runs out of space
      await ask("start", options);
    },
  };

  async function take(files) {
    chosen.push(files);
    return ask("mount", {}, files);
  }

  begin();
  return {
    api: async (name, options = {}) => {
      if (broken) throw new Error(broken);
      if (name === "start" || name === "job" && job) return own[name](options);
      if (own[name]) { await ready; return own[name](options); }
      return ask(name, options);
    },

    /** Lets the user choose a file or a folder. Calls back with the path that Python sees. */
    choose(folder, back, failed) {
      const input = document.createElement("input");
      input.type = "file";
      input.webkitdirectory = folder;
      input.onchange = () => {
        const files = [...input.files].map((file) => ({ name: file.webkitRelativePath || file.name, file }));
        if (files.length) take(files).then(back, failed);
      };
      input.click();
    },

    /** For visitors without a disc at hand. */
    async demo(back) {
      const answer = await fetch("demo.elf");
      if (!answer.ok) throw new Error("The demo program could not be loaded.");
      await back(await take([{ name: "demo.elf", file: new File([await answer.blob()], "demo.elf") }]));
    },

    async download(slug) {
      const { name, data } = await ask("pack", { slug });
      const link = document.createElement("a");
      link.href = URL.createObjectURL(new Blob([data], { type: "application/zip" }));
      link.download = name;
      link.click();
      setTimeout(() => URL.revokeObjectURL(link.href), 60000);
    },
  };
})();
