// node verify.cjs /path/to/live2dcubismcore.min.js [temporary mesh dump directory]
const fs = require('node:fs');
const assert = require('node:assert/strict');
const path = require('node:path');
const core = new Function('require','__dirname',fs.readFileSync(process.argv[2],'utf8')+';return Live2DCubismCore;')(require,__dirname);

function load(file) {
  const data = Uint8Array.from(fs.readFileSync(file)).buffer;
  assert(core.Moc.prototype.hasMocConsistency(data));
  return core.Model.fromMoc(core.Moc.fromArrayBuffer(data));
}

function verify(name) {
  const dir = path.join(__dirname,name);
  const model = load(path.join(dir,name+'.moc3'));
  const original = load(path.join(__dirname,'..','hyw',name,name+'.moc3'));
  const p = model.parameters, d = model.drawables;
  const refs = require(path.join(dir,name+'.model3.json')).FileReferences;
  const layers = require('./art/layers.json');
  const keys = layers.filter(x=>x.param).map(x=>x.param);
  const bindings = require(path.join(dir,'vlaina.json')).models[name+'.model3.json'].bindings;
  assert.equal(bindings.length,15);
  for (const b of bindings) {
    assert(refs.Expressions.some(e=>e.File===b.resource));
    assert(keys.includes(require(path.join(dir,b.resource)).Parameters[0].Id));
  }
  for(const file of refs.Textures) assert(fs.existsSync(path.join(dir,file)));
  function update(active) {
    for(const key of keys) {
      const idx = p.ids.indexOf(key);
      assert(idx>=0,key);
      p.values[idx] = Number(active.includes(key));
    }
    model.update();
    const visible = [];
    for(let i=58;i<d.count;i++) if(d.opacities[i]>.5) {
      assert.equal(d.textureIndices[i],1);
      const v = d.vertexPositions[i];
      const x = Math.round(627+1254*v[0]), y = Math.round(627-1254*v[1]);
      const layer = layers.find(l=>l.x===x && l.y===y);
      assert(layer, [i,x,y].join());
      visible.push(layer.param);
    }
    assert.deepEqual(visible.sort(),[null,null,...active].sort());
  }
  function dump(state) {
    if(!process.argv[3]) return;
    const meshes = d.ids.map((id,i)=>({
      id, order:d.renderOrders[i], opacity:d.opacities[i], texture:d.textureIndices[i],
      v:[...d.vertexPositions[i]], uv:[...d.vertexUvs[i]], indices:[...d.indices[i]], masks:[...d.masks[i]]
    }));
    fs.writeFileSync(path.join(process.argv[3],name+'-'+state+'.json'),JSON.stringify(meshes));
  }
  update([]); dump('idle');
  for(const key of keys) { update([key]); update([]); }
  update(keys); dump('all');
  update(['ParamKeyW','ParamKeyMouseLeft']); dump('active');
  update([]);
  for(const x of [-30,0,30]) {
    for(const m of [original,model]) {
      m.parameters.values[m.parameters.ids.indexOf('ParamAngleX')] = x;
      m.update();
    }
    for(let i=0;i<58;i++) {
      assert.deepEqual(d.vertexPositions[i],original.drawables.vertexPositions[i]);
      assert.equal(d.opacities[i],original.drawables.opacities[i]);
    }
  }
  console.log(name,'passed: consistency, 15 inputs, release, combinations, original rig at 3 angles');
}
setTimeout(()=>{for(const name of ['hyw','hyw_mirror']) verify(name);},300);
