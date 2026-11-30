const { chromium } = require('/app/projects/amahane-hikari/web/node_modules/playwright');
const fs = require('node:fs');
const path = require('node:path');

const out = '/app/.devhome/hyw-key-details-assets';
const keys = {
  Q: { x: -205, y: 405, w: 174, h: 166, font: 113, label: 'Q', angle: -3 },
  W: { x: -24, y: 374, w: 174, h: 166, font: 113, label: 'W', angle: -9 },
  E: { x: 157, y: 343, w: 174, h: 166, font: 113, label: 'E', angle: -11 },
  A: { x: -205, y: 585, w: 174, h: 166, font: 113, label: 'A', angle: -3 },
  S: { x: -24, y: 554, w: 174, h: 166, font: 113, label: 'S', angle: -7 },
  D: { x: 157, y: 523, w: 174, h: 166, font: 113, label: 'D', angle: -10 },
  Space: { x: -24, y: 729, w: 505, h: 104, font: 62, label: 'SPACE', angle: -7 },
  Shift: { x: -190, y: 915, w: 240, h: 100, font: 82, label: 'Shift', angle: -11, style: 'label' },
  Ctrl: { x: -155, y: 1115, w: 225, h: 100, font: 82, label: 'Ctrl', angle: -11, style: 'label' },
  Alt: { x: 15, y: 985, w: 185, h: 100, font: 82, label: 'Alt', angle: -11, style: 'label' },
  MouseLeft: { x: 1215, y: 610, w: 151, h: 143, font: 98, label: 'L', angle: 7 },
  MouseRight: { x: 1218, y: 775, w: 151, h: 143, font: 98, label: 'R', angle: -10 },
};

function tile(k, active) {
  if (k.style === 'label') {
    const width = k.w + 80, height = k.h + 90;
    const cx = width / 2, cy = height / 2;
    return `<svg xmlns="http://www.w3.org/2000/svg" width="${width}" height="${height}" viewBox="0 0 ${width} ${height}">
      <g transform="rotate(${k.angle} ${cx} ${cy})"><text x="${cx}" y="${cy}" text-anchor="middle" dominant-baseline="central" font-family="Trebuchet MS,Arial,sans-serif" font-style="italic" font-weight="700" font-size="${k.font}" fill="${active ? '#c747a3' : '#6c4d87'}" stroke="#fff5fd" stroke-width="2" paint-order="stroke fill">${k.label}</text></g></svg>`;
  }
  const width = Math.ceil(k.w + 54);
  const height = Math.ceil(k.h + Math.abs(k.w * Math.sin(k.angle * Math.PI / 180)) + 40);
  const cx = width / 2;
  const cy = height / 2;
  const fill = active ? '#dbaddc' : '#f8edf8';
  const fill2 = active ? '#c083c5' : '#e6d5ec';
  const ink = active ? '#452657' : '#51316a';
  const edge = active ? '#83519c' : '#9c69ad';
  const rx = Math.min(16, k.h * 0.25);
  const x = cx - k.w / 2;
  const y = cy - k.h / 2;
  return `<svg xmlns="http://www.w3.org/2000/svg" width="${width}" height="${height}" viewBox="0 0 ${width} ${height}">
  <defs><linearGradient id="face" x1="0" y1="0" x2="0.3" y2="1"><stop stop-color="${fill}"/><stop offset="1" stop-color="${fill2}"/></linearGradient></defs>
  <g transform="rotate(${k.angle} ${cx} ${cy})">
    <rect x="${x + 2}" y="${y + 11}" width="${k.w - 4}" height="${k.h - 8}" rx="${rx}" fill="#644078" opacity=".34"/>
    <rect x="${x + 2}" y="${y + 7}" width="${k.w - 4}" height="${k.h - 8}" rx="${rx}" fill="#ae83ba" stroke="#865499" stroke-width="2.5"/>
    <rect x="${x + 2}" y="${y + 1}" width="${k.w - 4}" height="${k.h - 9}" rx="${rx}" fill="url(#face)" stroke="${edge}" stroke-width="3"/>
    <path d="M ${x + rx + 6} ${y + 7} H ${x + k.w - rx - 7}" fill="none" stroke="#fff" stroke-opacity=".76" stroke-width="3" stroke-linecap="round"/>
    <text x="${cx}" y="${cy - 3}" fill="${ink}" text-anchor="middle" dominant-baseline="central" font-family="Arial,sans-serif" font-weight="700" font-size="${k.font}">${k.label}</text>
  </g></svg>`;
}

(async () => {
  fs.mkdirSync(out, { recursive: true });
  const browser = await chromium.launch({ headless: true, args: ['--no-sandbox'] });
  const page = await browser.newPage({ viewport: { width: 1400, height: 1400 }, deviceScaleFactor: 1 });
  for (const [name, spec] of Object.entries(keys)) {
    for (const state of ['idle', 'pressed']) {
      const svg = tile(spec, state === 'pressed');
      await page.setContent(`<html><style>html,body{margin:0;background:transparent}svg{display:block}</style><body>${svg}</body></html>`);
      await page.locator('svg').screenshot({ path: path.join(out, `${state}-${name}.png`), omitBackground: true });
      fs.writeFileSync(path.join(out, `${state}-${name}.svg`), svg);
    }
  }
  const ornaments = {
    'left-rays': `<svg xmlns="http://www.w3.org/2000/svg" width="110" height="70" viewBox="0 0 110 70"><path d="M34 55 L16 29 M56 50 L47 15 M78 48 L81 10" fill="none" stroke="#5c3a78" stroke-width="9" stroke-linecap="round"/></svg>`,
    'right-rays': `<svg xmlns="http://www.w3.org/2000/svg" width="110" height="70" viewBox="0 0 110 70"><path d="M30 50 L36 14 M52 55 L72 24 M73 61 L98 41" fill="none" stroke="#5c3a78" stroke-width="9" stroke-linecap="round"/></svg>`,
    'space-line': `<svg xmlns="http://www.w3.org/2000/svg" width="500" height="95" viewBox="0 0 500 95"><g fill="none" stroke-linecap="round"><path d="M15 12 C-1 72 175 95 482 12" stroke="#785392" stroke-width="8"/><path d="M140 85 C255 88 380 55 474 25" stroke="#c294ce" stroke-width="7"/></g><circle cx="8" cy="24" r="6" fill="#bd8fcb"/><circle cx="19" cy="45" r="5" fill="#bd8fcb"/></svg>`,
    'modifier-line': `<svg xmlns="http://www.w3.org/2000/svg" width="410" height="190" viewBox="0 0 410 190"><g fill="none" stroke-linecap="round"><path d="M25 23 C110 12 240 5 387 9" stroke="#ac7fbd" stroke-width="6"/><path d="M20 167 C100 186 197 184 295 156" stroke="#785392" stroke-width="8"/><path d="M65 182 C145 187 219 180 290 166" stroke="#c294ce" stroke-width="6"/></g></svg>`,
    'right-line': `<svg xmlns="http://www.w3.org/2000/svg" width="260" height="75" viewBox="0 0 260 75"><g fill="none" stroke-linecap="round"><path d="M15 43 C70 14 164 11 238 21" stroke="#6f4b8c" stroke-width="8"/><path d="M60 62 C115 37 180 31 230 33" stroke="#c294ce" stroke-width="7"/></g><circle cx="247" cy="48" r="6" fill="#bd8fcb"/></svg>`,
  };
  for (const [name, svg] of Object.entries(ornaments)) {
    await page.setContent(`<html><style>html,body{margin:0;background:transparent}svg{display:block}</style><body>${svg}</body></html>`);
    await page.locator('svg').screenshot({ path: path.join(out, `ornament-${name}.png`), omitBackground: true });
    fs.writeFileSync(path.join(out, `ornament-${name}.svg`), svg);
  }
  fs.writeFileSync(path.join(out, 'layout.json'), JSON.stringify(keys, null, 2) + '\n');
  await browser.close();
  console.log(`Created ${Object.keys(keys).length} pairs of vector keycaps.`);
})().catch(error => { console.error(error); process.exitCode = 1; });
