// Uses the website as a visitor does. Needs Playwright and a folder made by site/build.py:
//   node tests/site.mjs <folder of the site> <file for the downloaded project>
import { spawn } from "node:child_process";
import { createRequire } from "node:module";
import assert from "node:assert/strict";
import path from "node:path";
import { fileURLToPath } from "node:url";

const load = createRequire(import.meta.url);
let playwright;
try { playwright = load("playwright"); } catch { playwright = load("playwright-core"); }
const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const [site, saved] = process.argv.slice(2);
const server = spawn(process.platform === "win32" ? "python" : "python3", [path.join(root, "site", "build.py"), "--out", site, "--only-serve", "--port", "8123"], { stdio: ["ignore", "pipe", "inherit"] });
await new Promise((done) => server.stdout.once("data", done));
const address = "http://127.0.0.1:8123/";
const browser = await playwright.chromium.launch(process.env.EE2N_CHANNEL ? { channel: process.env.EE2N_CHANNEL } : {});
const context = await browser.newContext({ acceptDownloads: true, viewport: { width: 1280, height: 860 } });
const errors = [], asked = new Set();
let page;

async function visit() {
  const tab = await context.newPage();
  tab.on("pageerror", (error) => errors.push(error.message));
  tab.on("console", (message) => { if (message.type() === "error") errors.push(message.text()); });
  tab.on("request", (request) => { if (/^https?:/.test(request.url())) asked.add(new URL(request.url()).origin); });
  await tab.goto(address);
  return tab;
}
const button = (name) => page.getByRole("button", { name, exact: false });
const text = (selector) => page.locator(selector).innerText();
async function choose(label, files) {
  const [chooser] = await Promise.all([page.waitForEvent("filechooser"), button(label).click()]);
  await chooser.setFiles(files);
}
async function make(label, files) {
  await choose(label, files);
  await page.waitForFunction(() => document.querySelector("form input").value);
  await button("Open it").click();
  await button("Download the project").waitFor({ timeout: 90000 });
}
async function code(view) {
  await page.locator(".tabs").getByRole("button", { name: view, exact: true }).click();
  await page.waitForFunction(() => !/^(Decompiling|Loading)/.test(document.querySelector("pre.code").textContent));
  return text("pre.code");
}
const step = (name) => console.log("ok", name);

try {
  page = await visit();
  await page.getByText("Nothing here yet").waitFor({ timeout: 60000 });
  step("starts");

  await button("Try it with the demo").click();
  await button("Download the project").waitFor({ timeout: 90000 });
  assert.match(await text(".steps"), /5\d\d functions found/);
  step("translates the demo");

  await page.getByRole("link", { name: "Code" }).click();
  await page.getByLabel("Find a function").fill("draw_clear");
  await page.locator(".rows a", { hasText: "draw_clear" }).first().click();
  await page.locator("pre.code").waitFor();
  assert.match(await code("C"), /draw_clear\(/);
  assert.match(await code("Assembly"), /glabel draw_clear[\s\S]*jr \$ra/);
  assert.match(await code("C++"), /void draw_clear_0x[0-9a-f]+\(uint8_t\* rdram/);
  step("shows C, assembly and C++");

  await page.getByLabel("Name of the function").fill("wipe_screen");
  await page.getByLabel("Name of the function").press("Enter");
  await page.locator(".rows a.own", { hasText: "wipe_screen" }).waitFor().catch(() => {});
  await page.getByLabel("Note").fill("clears everything");
  await page.getByLabel("Note").blur();
  await page.getByText("Note saved.").waitFor();
  await button("Rewrite in C++").click();
  assert.match(await page.locator("dialog textarea").inputValue(), /EE2N_REPLACE\(0x/);
  await button("Cancel").click();
  await page.getByRole("link", { name: "Text" }).click();
  await page.getByLabel("Find text").fill("hello");
  await page.locator("tbody a", { hasText: "main" }).first().waitFor();
  step("takes names, notes and code, and finds text");

  const second = await visit();
  await second.getByText("already open in another tab").waitFor();
  await page.close();
  page = second;
  await page.getByRole("link", { name: "Demo" }).click({ timeout: 60000 });
  await page.getByRole("link", { name: "Changes" }).click();
  await page.getByText("replacements/wipe_screen.cpp").waitFor();
  step("keeps the project, one tab at a time");

  await page.getByRole("link", { name: "Project", exact: true }).click();
  await button("Decompile everything").click();
  await page.waitForTimeout(1500);
  await button("Stop").click();
  await page.getByText("Decompile everything: stopped").waitFor({ timeout: 20000 });
  await button("Decompile everything").click();
  await page.waitForTimeout(3000);                  // a stop must not reach the job that comes after it
  assert.equal(await button("Stop").count(), 1, await text("#top"));
  await button("Stop").click();
  await page.getByText("Decompile everything: stopped").waitFor({ timeout: 20000 });
  const [download] = await Promise.all([page.waitForEvent("download"), button("Download the project").click()]);
  await download.saveAs(saved);
  step("stops a job and saves the project");

  await page.getByTitle("All projects").click();
  await make("Choose folder", path.join(root, "tests", "loader", "disc"));
  assert.match(await text("#page"), /This disc has more programs than LOADER.ELF/);
  await button("Delete").click();
  await button("Delete the project").click();
  await page.getByText("New project").first().waitFor();
  await make("Choose file", saved);
  assert.equal(await text("h1"), "Demo");
  step("opens a folder and a saved project");

  assert.deepEqual(errors, []);
  assert.deepEqual([...asked], [address.slice(0, -1)], "the site asked another server");
  console.log("The website works.");
} catch (error) {
  console.error(error, errors);
  if (page) { await page.screenshot({ path: "site-error.png" }).catch(() => {}); console.error((await text("body").catch(() => "")).slice(0, 3000)); }
  process.exitCode = 1;
} finally {
  await browser.close();
  server.kill();
}
