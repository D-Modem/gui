// Renders assets/splash.svg (the logo of the start-up splash) to build/splash/splash.png,
// 400x120, with Playwright's Chromium. Source Code Pro (ExtraBold Italic) must be installed.
//   node tools/splash.js && python3 tools/splash.py
const { chromium } = require('playwright');
const fs = require('fs'), path = require('path');
const root = path.join(__dirname, '..');
const svg = fs.readFileSync(path.join(root, 'assets', 'splash.svg'), 'utf8');
const out = path.join(root, 'build', 'splash');
fs.mkdirSync(out, { recursive: true });

/** Render the logo once, at 1x, and write the PNG. */
async function render() {
  const browser = await chromium.launch();
  const page = await browser.newPage({ viewport: { width: 400, height: 120 }, deviceScaleFactor: 1 });
  await page.setContent(`<html><body style="margin:0;background:#0a0f1c">${svg}</body></html>`);
  await page.evaluate(() => document.fonts.ready);
  await page.screenshot({ path: path.join(out, 'splash.png') });
  await browser.close();
}

render();
