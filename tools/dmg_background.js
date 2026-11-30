// Renders assets/dmg-background.svg to the backgrounds of the disk
// images, with Playwright's Chromium: for macOS at 1x and 2x (Retina),
// and for Mac OS X 10.4 at 1x, with "Mac OS X" for "macOS":
//   node tools/dmg_background.js
const { chromium } = require('playwright');
const fs = require('fs'), path = require('path');
const root = path.join(__dirname, '..');
const svg = fs.readFileSync(path.join(root, 'assets', 'dmg-background.svg'), 'utf8');
const out = path.join(root, 'winport', 'data');

/** Renders the SVG (or THIS one) at this scale to the file NAME in winport/data. */
async function render(browser, scale, name, image = svg) {
  const page = await browser.newPage({ viewport: { width: 640, height: 400 }, deviceScaleFactor: scale });
  await page.setContent(`<html><body style="margin:0">${image}</body></html>`);
  await page.screenshot({ path: path.join(out, name) });
  await page.close();
}

(async () => {
  const browser = await chromium.launch();
  await render(browser, 1, 'dmg-background.png');
  await render(browser, 2, 'dmg-background@2x.png');
  await render(browser, 1, 'dmg-background-legacy.png', svg.replace('>macOS<', '>Mac OS X<'));
  await browser.close();
})();
