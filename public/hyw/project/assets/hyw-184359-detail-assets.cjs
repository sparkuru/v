const { chromium } = require('/app/projects/amahane-hikari/web/node_modules/playwright');
const fs = require('node:fs');

const assets = {
  brow: `<svg xmlns="http://www.w3.org/2000/svg" width="1254" height="1254" viewBox="0 0 1254 1254">
    <path d="M 916 413 Q 927 418 939 433 L 939 442 Q 926 431 916 424 Z" fill="#524671" />
  </svg>`,
  jaw: `<svg xmlns="http://www.w3.org/2000/svg" width="1254" height="1254" viewBox="0 0 1254 1254">
    <path d="M 907 500 C 895 535 879 583 877 615 C 874 653 857 680 837 700 C 815 723 791 743 778 755 C 771 762 766 770 759 772 C 737 773 719 765 695 755" fill="none" stroke="#58456d" stroke-width="46" stroke-linecap="round" stroke-linejoin="round" />
  </svg>`,
  browmask: `<svg xmlns="http://www.w3.org/2000/svg" width="1254" height="1254" viewBox="0 0 1254 1254">
    <path d="M 869 400 L 876 401 M 883 402 L 889 404 M 901 408 C 905 409 908 411 911 414" fill="none" stroke="white" stroke-width="4.5" stroke-linecap="round" />
  </svg>`,
};

(async () => {
  const browser = await chromium.launch({ headless: true, args: ['--no-sandbox'] });
  const page = await browser.newPage({ viewport: { width: 1254, height: 1254 }, deviceScaleFactor: 1 });
  for (const [name, svg] of Object.entries(assets)) {
    await page.setContent(`<style>html,body{margin:0;background:transparent}svg{display:block}</style>${svg}`);
    const path = `/app/.devhome/hyw-184359-${name}-overlay.png`;
    await page.locator('svg').screenshot({ path, omitBackground: true });
    const encoded = fs.readFileSync(path).toString('base64');
    const bbox = await page.evaluate(async (encodedImage) => {
      const img = new Image();
      img.src = `data:image/png;base64,${encodedImage}`;
      await img.decode();
      const canvas = document.createElement('canvas');
      canvas.width = img.width;
      canvas.height = img.height;
      const ctx = canvas.getContext('2d');
      ctx.drawImage(img, 0, 0);
      const data = ctx.getImageData(0, 0, canvas.width, canvas.height).data;
      let left = canvas.width, right = -1, top = canvas.height, bottom = -1;
      for (let y = 0; y < canvas.height; y++) for (let x = 0; x < canvas.width; x++) {
        if (data[(y * canvas.width + x) * 4 + 3] < 2) continue;
        left = Math.min(left, x); right = Math.max(right, x);
        top = Math.min(top, y); bottom = Math.max(bottom, y);
      }
      return { left, top, right, bottom, center: [(left + right + 1) / 2, (top + bottom + 1) / 2] };
    }, encoded);
    console.log(JSON.stringify({ name, bbox }));
  }
  await browser.close();
})().catch((error) => { console.error(error); process.exitCode = 1; });
