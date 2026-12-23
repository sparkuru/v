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
  const padX = name === 'hyw' ? 625 : 7;
  const dir = path.join(__dirname,'gamepad',name+'_xbox-2.1.0');
  const model = load(path.join(dir,name+'.moc3'));
  const original = load(path.join(__dirname,name+'-2.1.0',name+'.moc3'));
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
    for(const [slot,x,y] of [[65,padX+100+13*lx,950+13*ly],[69,padX+345+13*rx,1046+13*ry]]) {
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
  for(const [x,y] of [[1,0],[-1,0],[0,1],[0,-1],[.5,-.75],[0,0]]) {
    for(const [id,value] of Object.entries({
      ParamAngleX:8*x, ParamAngleY:-8*y, ParamEyeBallX:x,
      ParamEyeBallY:-y, ParamBodyAngleX:10*x
    })) {
      original.parameters.values[original.parameters.ids.indexOf(id)] = value;
      // Simulate an unrelated mouse position, including at stick rest.
      p.values[p.ids.indexOf(id)] = value > 0 ? -1 : 1;
    }
    original.update();
    update(0,0,x,y,0,0);
    for(let i=0;i<58;i++) {
      const expected = original.drawables.vertexPositions[i];
      assert.ok(d.vertexPositions[i].every((v,j)=>Math.abs(v-expected[j])<1e-5),
        name+' mesh '+i+' at '+x+','+y);
      assert.ok(Math.abs(d.opacities[i]-original.drawables.opacities[i])<1e-5);
    }
  }
  const refs=JSON.parse(fs.readFileSync(path.join(dir,name+'_xbox.model3.json'))).FileReferences;
  assert.equal(refs.Expressions.length,13);
  for(const exp of [null,...refs.Expressions]){
    for(const rig of [original,model]){
      const params=rig.parameters;
      params.values.set(params.defaultValues);
      if(exp)for(const {Id,Value} of JSON.parse(fs.readFileSync(path.join(dir,exp.File))).Parameters){
        const index=params.ids.indexOf(Id);
        assert(index>=0,Id);
        params.values[index]=Value;
      }
    }
    original.update(); update(0,0,0,0,0,0);
    for(let i=0;i<30;i++){
      assert.deepEqual(d.vertexPositions[i],original.drawables.vertexPositions[i]);
      near(d.opacities[i],original.drawables.opacities[i]);
    }
  }
  console.log(name,'passed Cubism consistency, sticks, clicks, release and character rig');
}
setTimeout(()=>{for(const name of ['hyw','hyw_mirror']) verify(name);},300);
