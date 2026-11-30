const fs = require('node:fs');
const { chromium } = require('/app/projects/amahane-hikari/web/node_modules/playwright');

const root = '/app/.devhome/hyw-mirror-tracking-qa';
const files = {
  normal: '/app/public/hyw/hyw/hyw.moc3',
  previous: `${root}/previous/hyw_mirror.moc3`,
  fixed: `${root}/candidate/hyw_mirror.moc3`,
};

(async () => {
  const browser = await chromium.launch({ headless: true, args: ['--no-sandbox', '--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
  try {
    const page = await browser.newPage();
    await page.setContent('<!doctype html><html><body></body></html>');
    await page.addScriptTag({ path: '/app/projects/amahane-hikari/web/public/vendor/live2dcubismcore.min.js' });
    const encoded = Object.fromEntries(Object.entries(files).map(([name, file]) => [name, fs.readFileSync(file).toString('base64')]));
    const result = await page.evaluate(encodedModels => {
      const axes = ['ParamAngleX', 'ParamEyeBallX', 'ParamBodyAngleX'];
      function load(encoded) {
        const binary = atob(encoded);
        const bytes = Uint8Array.from(binary, c => c.charCodeAt(0));
        const moc = Live2DCubismCore.Moc.fromArrayBuffer(bytes.buffer);
        if (!moc) throw Error('MOC rejected by Cubism Core');
        const model = Live2DCubismCore.Model.fromMoc(moc);
        if (!model) throw Error('Model rejected by Cubism Core');
        return model;
      }
      const normal = load(encodedModels.normal);
      const previous = load(encodedModels.previous);
      const fixed = load(encodedModels.fixed);
      const all = [normal, previous, fixed];
      const failures = [];
      if (all.some(model => JSON.stringify(model.drawables.ids) !== JSON.stringify(normal.drawables.ids))) failures.push('Drawable IDs differ');
      function set(model, values) {
        model.parameters.values.set(model.parameters.defaultValues);
        for (const [id, value] of Object.entries(values)) {
          const index = model.parameters.ids.indexOf(id);
          if (index < 0) throw Error('Missing parameter ' + id);
          model.parameters.values[index] = value;
        }
        model.update();
      }
      function invert(values) {
        return Object.fromEntries(Object.entries(values).map(([id, value]) => [id, axes.includes(id) ? -value : value]));
      }
      function differences(a, b) {
        let vertex = 0, opacity = 0, order = 0;
        for (let i = 0; i < a.drawables.count; i++) {
          const av = a.drawables.vertexPositions[i], bv = b.drawables.vertexPositions[i];
          if (av.length !== bv.length) throw Error('Vertex counts differ');
          for (let j = 0; j < av.length; j++) vertex = Math.max(vertex, Math.abs(av[j] - bv[j]));
          opacity = Math.max(opacity, Math.abs(a.drawables.opacities[i] - b.drawables.opacities[i]));
          order = Math.max(order, Math.abs(a.drawables.drawOrders[i] - b.drawables.drawOrders[i]));
        }
        return { vertex, opacity, order };
      }
      let poses = 0;
      const max = { vertex: 0, opacity: 0, order: 0 };
      let oldWrongDirection = 0;
      for (const x of [-8, 0, 8]) for (const eye of [-1, 0, 1]) for (const body of [-10, 0, 10]) {
        for (const y of [-8, 0, 8]) for (const bodyY of [-10, 0, 10]) {
          const values = { ParamAngleX: x, ParamEyeBallX: eye, ParamBodyAngleX: body, ParamAngleY: y, ParamBodyAngleY: bodyY, ParamEyeBallY: y / 8, ParamAngleZ: 3, ParamBodyAngleZ: -3 };
          set(previous, invert(values));
          set(fixed, values);
          const diff = differences(previous, fixed);
          for (const key of Object.keys(max)) max[key] = Math.max(max[key], diff[key]);
          set(previous, values);
          oldWrongDirection = Math.max(oldWrongDirection, differences(previous, fixed).vertex);
          poses++;
        }
      }
      if (max.vertex > 0.00001 || max.opacity > 0.00001 || max.order > 0) failures.push('Reversed-pose equivalence failed');
      if (oldWrongDirection < 0.001) failures.push('Old and fixed variants unexpectedly behave alike');

      const inputNames = ['Q', 'W', 'E', 'A', 'S', 'D', 'Space', 'MouseLeft', 'MouseRight', 'Shift', 'Ctrl', 'Alt'];
      const inputs = {};
      for (const active of [[], ...inputNames.map(name => [name]), inputNames, []]) {
        const values = Object.fromEntries(active.map(name => ['ParamKey' + name, 1]));
        set(previous, values);
        set(fixed, values);
        let pass = differences(previous, fixed).vertex < 0.00001;
        for (let i = 0; i < inputNames.length; i++) {
          const idle = fixed.drawables.ids.indexOf('ArtMeshImage_' + (43 + i * 2));
          const pressed = fixed.drawables.ids.indexOf('ArtMeshImage_' + (44 + i * 2));
          if (idle < 0 || pressed < 0) throw Error('Missing input meshes');
          pass &&= fixed.drawables.opacities[idle] > .999;
          pass &&= active.includes(inputNames[i]) ? fixed.drawables.opacities[pressed] > .999 : fixed.drawables.opacities[pressed] < .001;
        }
        inputs[active.length === 0 ? (Object.hasOwn(inputs, 'idle') ? 'released' : 'idle') : active.length === inputNames.length ? 'all' : active[0]] = pass;
      }
      if (Object.values(inputs).some(pass => !pass)) failures.push('Input indicators changed');

      function centroid(model, id) {
        const index = model.drawables.ids.indexOf(id);
        if (index < 0) throw Error('Missing mesh ' + id);
        const points = model.drawables.vertexPositions[index];
        let sum = 0;
        for (let i = 0; i < points.length; i += 2) sum += points[i];
        return sum / (points.length / 2);
      }
      const movement = {};
      for (const [axis, amount, mesh] of [
        ['ParamAngleX', 8, 'ArtMeshLayer15'],
        ['ParamEyeBallX', 1, 'ArtMeshLayer12'],
        ['ParamEyeBallX', 1, 'ArtMeshLayer6'],
        ['ParamBodyAngleX', 10, 'ArtMeshLayer14'],
      ]) {
        const observed = {};
        for (const [label, model] of [['normal', normal], ['previous', previous], ['fixed', fixed]]) {
          set(model, {}); const initial = centroid(model, mesh);
          set(model, { [axis]: amount }); observed[label] = centroid(model, mesh) - initial;
        }
        movement[axis + '/' + mesh] = observed;
        if (Math.abs(observed.normal) < 0.00001 || Math.abs(observed.fixed) < 0.00001 || observed.normal * observed.fixed <= 0) failures.push('Screen movement disagrees: ' + axis + '/' + mesh);
        if (observed.normal * observed.previous >= 0) failures.push('Previous direction was not opposite: ' + axis + '/' + mesh);
      }
      return { pass: failures.length === 0, failures, poses, maxEquivalenceError: max, oldWrongDirection, inputCases: inputs, screenMovement: movement };
    }, encoded);
    fs.writeFileSync(`${root}/qa.json`, JSON.stringify(result, null, 2) + '\n');
    console.log(JSON.stringify(result, null, 2));
    if (!result.pass) process.exitCode = 1;
  } finally {
    await browser.close();
  }
})().catch(error => { console.error(error); process.exitCode = 1; });
