const fs = require('node:fs');
const { spawn } = require('node:child_process');
const { chromium } = require('/app/projects/amahane-hikari/web/node_modules/playwright');

const vite = spawn('/usr/local/bin/bun', ['./node_modules/vite/bin/vite.js', '--host', '127.0.0.1', '--port', '5187'], { stdio: 'ignore' });
(async () => {
  const browser = await chromium.launch({ headless: true, args: ['--no-sandbox'] });
  try {
    const page = await browser.newPage();
    let loaded = false;
    for (let attempt = 0; attempt < 60 && !loaded; attempt++) {
      try { await page.goto('http://127.0.0.1:5187/Amahane_Hikari/qa-mirror-tracking-sdk.html', { timeout: 1000 }); loaded = true; }
      catch { await new Promise(resolve => setTimeout(resolve, 250)); }
    }
    if (!loaded) throw Error('Vite did not start');
    await page.waitForFunction(() => window.trackingSDK?.ready, { timeout: 60000 });
    const output = await page.evaluate(() => window.trackingSDK);
    if (output.error) throw Error(output.error);
    fs.writeFileSync('/app/.devhome/hyw-mirror-tracking-qa/qa-sdk.json', JSON.stringify(output.result, null, 2) + '\n');
    console.log(JSON.stringify(output.result, null, 2));
    if (!output.result.pass) process.exitCode = 1;
  } finally { await browser.close(); vite.kill(); }
})().catch(error => { console.error(error); process.exitCode = 1; vite.kill(); });
