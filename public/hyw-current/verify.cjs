const fs=require('fs'), assert=require('assert/strict'), path=require('path');
const core=new Function('require','__dirname',fs.readFileSync(process.argv[2],'utf8')+';return Live2DCubismCore;')(require,__dirname);
function check(name) {
  const dir=path.join(__dirname,name+'-2.1.0');
  const pkg=require(dir+'/.bongo-cat-package.json');
  const refs=require(dir+'/'+pkg.setting).FileReferences;
  for(const f of [...refs.Textures,refs.Physics,refs.DisplayInfo,...refs.Expressions.map(e=>e.File),
    ...Object.values(refs.Motions).flat().map(m=>m.File)]) assert(fs.existsSync(dir+'/'+f),f);
  const data=Uint8Array.from(fs.readFileSync(dir+'/'+refs.Moc)).buffer;
  assert(core.Moc.prototype.hasMocConsistency(data));
  const model=core.Model.fromMoc(core.Moc.fromArrayBuffer(data)), p=model.parameters,d=model.drawables;
  const reference=name==='hyw_mirror'&&core.Model.fromMoc(core.Moc.fromArrayBuffer(
    Uint8Array.from(fs.readFileSync('hyw-2.1.0/hyw.moc3')).buffer));
  function frame(state,params={}) {
    p.values.set(p.defaultValues);
    for(const [key,value] of Object.entries(params)) {
      const i=p.ids.indexOf(key); assert(i>=0,key); p.values[i]=value;
    }
    model.update();
    if(reference){
      const values=reference.parameters.values;
      values.set(p.values);
      for(const id of ['ParamAngleX','ParamEyeBallX','ParamBodyAngleX'])values[p.ids.indexOf(id)]*=-1;
      reference.update();
      for(const i of [1,3,4,5,6,7,8,9,10,11,12,13,14,15,16,19,20,21,22,27,28,29]){
        const v=reference.drawables.vertexPositions[i],w=d.vertexPositions[i];
        let error=0;
        for(let k=0;k<v.length;k++)error=Math.max(error,Math.abs(k%2?v[k]-w[k]:v[k]+w[k]-.04)*1254);
        assert(error<.02,JSON.stringify({state,params,i,error}));
      }
    }
    assert(Math.abs(d.opacities[1]-1)<1e-5);
    const meshes=d.ids.map((id,i)=>({
      id,order:d.renderOrders[i],opacity:d.opacities[i],texture:d.textureIndices[i],
      v:[...d.vertexPositions[i]],uv:[...d.vertexUvs[i]],indices:[...d.indices[i]],masks:[...d.masks[i]]
    }));
    for(const m of meshes) assert(m.v.every(Number.isFinite));
    if(state && process.argv[3]) fs.writeFileSync(path.join(process.argv[3],name+'-'+state+'.json'),JSON.stringify(meshes));
    return meshes;
  }
  const idle=frame('idle');
  // Include the filter footprint of the top mip levels in the guard band.
  for(const i of idle[1].indices)assert((1-idle[1].uv[2*i+1])*1254>=15.99);
  const poses=new Set();
  for(const {Name,File} of refs.Expressions.filter(e=>!e.Name.startsWith('Input'))){
    const params=require(dir+'/'+File).Parameters;
    const pose=frame(Name,Object.fromEntries(params.map(p=>[p.Id,p.Value])));
    assert(pose[17].opacity===0 && pose[18].opacity===0);
    assert(Math.abs(pose[16].opacity+pose[22].opacity/.96-1)<.001);
    poses.add(JSON.stringify(pose.slice(3,19).map(m=>[m.v,m.opacity])));
  }
  assert.equal(poses.size,13);
  const old=core.Model.fromMoc(core.Moc.fromArrayBuffer(Uint8Array.from(fs.readFileSync('../hyw-2.5/'+name+'-2.5.0/'+refs.Moc)).buffer));
  old.update();
  if(!reference)for(const i of [1]){
    const original=old.drawables.vertexPositions[i];
    const length=i===1?29*57*2:original.length;
    assert(idle[i].v.slice(0,length).every((x,k)=>{
      const expected=k<114 ? original[k]+(original[k+114]-original[k])*16*56/1254 : original[k];
      return Math.abs(x-expected)*1254<.01;
    }));
  }
  for(const [id,slot] of [['ParamLockNear',19],['ParamLockFar',20],['ParamBun',21],['ParamFringeLeft',1],['ParamFringeRight',1]]){
    const moved=frame(id,{[id]:1});
    assert(require(dir+'/'+refs.Physics).PhysicsSettings.some(s=>s.Output.at(-1).Destination.Id===id));
    assert.notDeepEqual(moved[slot].v,idle[slot].v);
    for(const other of [3,4,9,10,15,19,20,21])if(other!==slot)assert.deepEqual(moved[other].v,idle[other].v);
    if(slot!==1)assert.deepEqual(moved[slot].v.slice(0,4),idle[slot].v.slice(0,4));
  }
  if(!reference)assert(idle[15].v.every((v,k)=>Math.abs(v-old.drawables.vertexPositions[15][k])*1254<.01));
  const breath=frame('breath',{ParamBreath:1});
  const dy=1254*(breath[15].v[2*(6*57+28)+1]-idle[15].v[2*(6*57+28)+1]);
  console.log('chest rise',dy);
  assert(dy>0&&dy<6);
  for(const s of [-1,1])frame('turn'+s,{ParamAngleX:s*8,ParamAngleY:-s*8,ParamAngleZ:3*s,ParamLockNear:s,ParamLockFar:s,ParamBun:s,ParamFringeLeft:s,ParamFringeRight:s});
  const keys=require(dir+'/vlaina.json').models[pkg.setting].bindings.map(b=>require(dir+'/'+b.resource).Parameters[0].Id);
  assert.equal(new Set(keys).size,15);
  const lit=new Set();
  for(const key of keys) {
    const pressed=frame(null,{[key]:1});
    const changes=pressed.filter((m,i)=>m.opacity>idle[i].opacity);
    assert.equal(changes.length,1,key); lit.add(changes[0].id);
    assert.deepEqual(frame(null).map(m=>m.opacity),idle.map(m=>m.opacity));
  }
  assert.equal(lit.size,15);
  const active=frame('active',{ParamKeyW:1,ParamKeyMouseLeft:1,ParamAngleX:30,ParamAngleY:-20});
  assert.notDeepEqual(idle[1].v,active[1].v);
  frame('smile',{ParamMouthForm:1});
  frame('pout',{ParamMouthForm:-1});
  const blink=frame('blink',{ParamEyeLOpen:0,ParamEyeROpen:0,ParamMouthOpenY:1,ParamAngleX:-30});
  assert(blink[8].opacity===1 && blink[14].opacity===1);
  const area=mesh=>{
    const {v,indices:t}=mesh;
    let sum=0;
    for(let j=0;j<t.length;j+=3) {
      const a=2*t[j],b=2*t[j+1],c=2*t[j+2];
      sum+=Math.abs((v[b]-v[a])*(v[c+1]-v[a+1])-(v[c]-v[a])*(v[b+1]-v[a+1]));
    }
    return sum;
  };
  for(let i=0;i<=10;i++){
    const m=frame('eye'+i,{ParamEyeLOpen:i/10,ParamEyeROpen:i/10});
    for(const k of [3,9]) assert(Math.abs(area(m[k])/area(idle[k])-i/10)<.045);
    assert(m[7].opacity===1 && m[13].opacity===1);
    assert(m[8].opacity+m[6].opacity>.95 && m[14].opacity+m[12].opacity>.95);
  }
  for(const x of [-1,1]) for(const y of [-1,1]) {
    const m=frame(null,{ParamEyeBallX:x,ParamEyeBallY:y,ParamAngleX:x*30,ParamAngleY:y*30,ParamEyeLOpen:0,ParamEyeROpen:0});
    for(const k of [3,9]) assert(area(m[k])<area(idle[k])*.01);
  }
  // Blink is multiplicative. Preserve mask ownership and iris shape through
  // all 126 poses, including both intermediate and fully closed lids.
  const states=[{},...refs.Expressions.filter(e=>!e.Name.startsWith('Input')).map(e=>
    Object.fromEntries(require(dir+'/'+e.File).Parameters.map(p=>[p.Id,p.Value])))];
  let views=0;
  for(const state of states)for(const x of [-1,0,1])for(const y of [-1,0,1]){
    let open;
    for(const t of [1,.45,0]){
      const m=frame(null,{...state,ParamEyeLOpen:t*(state.ParamEyeLOpen??1),
        ParamEyeROpen:t*(state.ParamEyeROpen??1),ParamAngleX:8*x,ParamAngleY:8*y,
        ParamEyeBallX:x,ParamEyeBallY:y});
      if(t===1)open=m;
      for(const k of [3,9]){
        assert.deepEqual(m[k+1].masks,[k]);
        assert.deepEqual(m[k+1].v,open[k+1].v);
        if(!t)assert(area(m[k])<area(idle[k])*.01);
      }
    }
    views++;
  }
  assert.equal(views,126);
  assert.notDeepEqual(frame(null,states[9])[8].v,frame(null,states[10])[8].v);
  console.log(name,views,'views x 3 blink phases OK');
}
setTimeout(()=>['hyw','hyw_mirror'].forEach(check),300);
