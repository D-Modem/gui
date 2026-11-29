// Renders assets/splash.svg (the logo of the start-up splash) two times, 400x120, with
// Playwright's Chromium: on black (build/splash/k.png) and on white (build/splash/w.png).
// The app finds the transparency of each pixel from the two renders (windows/src/splash.cpp).
// Source Code Pro (ExtraBold Italic) must be installed.
//   node tools/splash.js && python3 tools/splash.py
const { chromium } = require('playwright');
const fs = require('fs'), path = require('path');
const root = path.join(__dirname, '..');
const svg = fs.readFileSync(path.join(root, 'assets', 'splash.svg'), 'utf8');
const out = path.join(root, 'build', 'splash');
fs.mkdirSync(out, { recursive: true });

/** Render the logo at 1x on each background, and write the two PNGs. */
async function render() {
  const browser = await chromium.launch();
  for (const [name, bg] of [['k', '#000000'], ['w', '#ffffff']]) {
    const page = await browser.newPage({ viewport: { width: 400, height: 120 }, deviceScaleFactor: 1 });
    await page.setContent(`<html><body style="margin:0;background:${bg}">${svg}</body></html>`);
    await page.evaluate(() => document.fonts.ready);
    await page.screenshot({ path: path.join(out, `${name}.png`) });
    await page.close();
  }
  await browser.close();
}

render();
