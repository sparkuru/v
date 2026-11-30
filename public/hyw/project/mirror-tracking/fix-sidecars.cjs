const fs = require('node:fs');
const path = require('node:path');

const directory = process.argv[2];
if (!directory) throw new Error('Usage: node fix-sidecars.cjs MIRROR_DIRECTORY');

const horizontal = new Set(['ParamAngleX', 'ParamEyeBallX', 'ParamBodyAngleX']);
const originalHashes = new Map();
let changedCurves = 0;
let changedPhysicsInputs = 0;

function invertCurve(segments) {
  if (!Array.isArray(segments) || segments.length < 2) throw new Error('Invalid motion curve');
  segments[1] = -segments[1];
  let offset = 2;
  while (offset < segments.length) {
    const type = segments[offset++];
    const points = type === 1 ? 3 : [0, 2, 3].includes(type) ? 1 : 0;
    if (!points || offset + points * 2 > segments.length) throw new Error(`Invalid segment type: ${type}`);
    for (let point = 0; point < points; point++) {
      segments[offset + point * 2 + 1] = -segments[offset + point * 2 + 1];
    }
    offset += points * 2;
  }
}

function updateJson(file, edit) {
  const filename = path.join(directory, file);
  const original = fs.readFileSync(filename, 'utf8');
  const json = JSON.parse(original);
  const changed = edit(json);
  if (changed) fs.writeFileSync(filename, `${JSON.stringify(json, null, 2)}\n`);
  originalHashes.set(file, changed);
}

const motions = fs.readdirSync(directory).filter(file => file.endsWith('.motion3.json'));
for (const file of motions) {
  updateJson(file, motion => {
    let changed = false;
    for (const curve of motion.Curves) {
      if (curve.Target === 'Parameter' && horizontal.has(curve.Id)) {
        invertCurve(curve.Segments);
        changedCurves++;
        changed = true;
      }
    }
    return changed;
  });
}
if (changedCurves !== 6) throw new Error(`Expected six motion curves; got ${changedCurves}`);

updateJson('hyw_mirror.physics3.json', physics => {
  for (const setting of physics.PhysicsSettings) {
    for (const output of setting.Output) {
      if (horizontal.has(output.Destination.Id)) throw new Error('Physics output drives a reversed axis');
    }
    for (const input of setting.Input) {
      if (!horizontal.has(input.Source.Id)) continue;
      if (typeof input.Reflect !== 'boolean') throw new Error('Invalid physics input reflection');
      input.Reflect = !input.Reflect;
      changedPhysicsInputs++;
    }
  }
  if (changedPhysicsInputs !== 12) throw new Error(`Expected twelve physics inputs; got ${changedPhysicsInputs}`);
  return true;
});

console.log(JSON.stringify({ changedCurves, changedPhysicsInputs, changedFiles: [...originalHashes].filter(([, changed]) => changed).map(([file]) => file) }, null, 2));
