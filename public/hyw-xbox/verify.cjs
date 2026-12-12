process.on("uncaughtException", error => {console.error(error.message); process.exit(1);});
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
  const dir = path.join(__dirname,'gamepad',name+'_xbox');
  const model = load(path.join(dir,name+'.moc3'));
  const original = load(path.join(__dirname,'..','hyw',name,name+'.moc3'));
  const p = model.parameters, d = model.drawables;
  const set = (axis,value) => {
    const index = p.ids.indexOf('CatParamStick'+axis);
    assert(index >= 0);
    p.values[index] = value;
  };
  const near = (a,b) => assert(Math.abs(a-b)<0.01, a+' != '+b);
  function update(lx,ly,rx,ry,left,right) {
    for(const [id,value] of Object.entries({LX:lx,LY:ly,RX:rx,RY:ry,LeftDown:left,RightDown:right}))
      set(id,value);
    model.update();
    const visible = d.ids.map((_,i)=>i).filter(i=>i>=58&&d.opacities[i]>.5);
    assert.deepEqual(visible,[58,...(left?[59]:[]),...(right?[61]:[]),65,69]);
    for(const [slot,x,y] of [[65,416+13*lx,950+13*ly],[69,661+13*rx,1046+13*ry]]) {
      const v = d.vertexPositions[slot];
      near(627+1254*v[0],x);
      near(627-1254*v[1],y);
      near(1254*(v[2]-v[0]),74);
      near(1254*(v[1]-v[5]),74);
    }
  }
  function dump(state) {
    if(!process.argv[3]) return;
    const meshes = d.ids.map((id,i)=>({
      id, order:d.renderOrders[i], opacity:d.opacities[i], texture:d.textureIndices[i],
      v:[...d.vertexPositions[i]], uv:[...d.vertexUvs[i]], indices:[...d.indices[i]], masks:[...d.masks[i]]
    }));
    fs.writeFileSync(path.join(process.argv[3],name+'-'+state+'.json'),JSON.stringify(meshes));
  }
  update(0,0,0,0,0,0); dump('idle');
  update(-.8,-.6,.75,.5,1,0); dump('active');
  update(1,-1,-1,1,0,1);
  update(-1,1,1,-1,1,1);
  update(0,0,0,0,0,0);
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
  console.log(name,'passed Cubism consistency, sticks, clicks, release and character rig');
}
setTimeout(()=>{for(const name of ['hyw','hyw_mirror']) verify(name);},300);
