const fs=require('fs'), assert=require('assert/strict'), path=require('path');
const core=new Function('require','__dirname',fs.readFileSync(process.argv[2],'utf8')+';return Live2DCubismCore;')(require,__dirname);
process.chdir(__dirname);
function build(name){
 const dir=name+'-2.1.0';
 fs.cpSync('../hyw-2.5/'+name+'-2.5.0',dir,{recursive:true});
 const file=dir+'/'+name+'.moc3',src=fs.readFileSync(file);
 const cut=src.readUInt32LE(64+51*4);
 let b=Buffer.concat([src.subarray(0,cut),Buffer.alloc(320),src.subarray(cut)]);
 for(let i=51;b.readUInt32LE(64+i*4);i++)b.writeUInt32LE(b.readUInt32LE(64+i*4)+320,64+i*4);
 const at=(s,i)=>b.readUInt32LE(64+s*4)+4*i,get=(s,i)=>b.readInt32LE(at(s,i));
 const put=(s,i,v)=>b.writeInt32LE(v,at(s,i)),fl=(s,i,v)=>b.writeFloatLE(v,at(s,i));
 const read=(s,i)=>b.readFloatLE(at(s,i));
 const physicsPath=dir+'/'+name+'.physics3.json',displayPath=dir+'/'+name+'.cdi3.json';
 const physics=JSON.parse(fs.readFileSync(physicsPath)),display=JSON.parse(fs.readFileSync(displayPath));
 assert.equal(get(0,5),51);
 const setting=dir+'/'+name+'.model3.json',config=JSON.parse(fs.readFileSync(setting));
 fs.copyFileSync('../hyw-2.1/parts.png',dir+'/parts.png');
 config.FileReferences.Textures.push('parts.png');
 fs.writeFileSync(setting,JSON.stringify(config,null,2)+'\n');
 const labels=['LockNear','LockFar','Bun','FringeLeft','FringeRight'];
 labels.forEach((label,i)=>{
   const id=51+i,Id='Param'+label;
   for(const s of [49,51,52,53,54,55,56,57,102,103,104,114,115,116]){
     const len=s===49||s===102?8:4;
     b.copy(b,at(s,0)+id*len,at(s,0)+21*len,at(s,0)+22*len);
   }
   b.write(Id,at(50,16*id));put(56,id,38+i);put(57,id,1);
   put(75,38+i,298);put(76,38+i,2);put(72,51+i,38+i);
   display.Parameters.push({Id,GroupId:'',Name:label});
   const chain=physics.PhysicsSettings[[4,5,6,0,2][i]];
   chain.Output.at(-1).Destination.Id=Id;
   chain.Output.at(-1).Scale=[1.05,.92,.7,1.1,1.2][i];
   for(const v of chain.Vertices.slice(1))v.Delay=[.73,.84,.62,.58,.65][i];
 });
 put(0,5,56);put(0,11,56);put(0,12,39);put(0,13,43);put(0,14,300);
 fl(77,298,-1);fl(77,299,1);
 for(let i=0;i<4;i++){put(73,35+i,51+i);put(74,35+i,i===3?2:1);}
 // Convert original portrait pixels to the original local head coordinates.
 const base=get(70,1),step=1254/56;
 function local(u,v){
   const x=u/step,y=v/step,i=Math.floor(x),j=Math.floor(y);
   return [0,1].map(k=>{
     const f=(a,b)=>src.readFloatLE(src.readUInt32LE(64+71*4)+4*(base+2*((j+b)*57+i+a)+k));
     return (1-y+j)*((1-x+i)*f(0,0)+(x-i)*f(1,0))+(y-j)*((1-x+i)*f(0,1)+(x-i)*f(1,1));
   });
 }
 const idx=(id,i)=>at(79,0)+2*(get(45,id)+i);
 // Complete the original chin below the horizontal cut. Keep the
 // painted cheek covers at the end of the triangle list.
 const start=29*56*6,tail=Array.from({length:get(46,1)-start},(_,i)=>b.readUInt16LE(idx(1,start+i)));
 let count=start;
 for(let col=22;col<46;col++){
   const x=col*step;
   const end=x<580?x<545?711:720:x<630?660+(x-583)*.92:x<650?735:x<750?759:x<814?739:x<904?710-(x-814)*.43:720;
   for(let row=1;row<=4;row++){
     const i=(29+row)*57+col,y=29*step+(end-29*step)*row/4;
     // Trace the painted edge down to the collar, keeping the moving bun
     // behind the skin rather than copying a rectangular slice of hair.
     const edge=[493,497,499,500,501][row];
     const px=col===22?edge:x;
     const pos=local(px,y);
     fl(78,get(44,1)+2*i,px/1254);
     for(let k=0;k<2;k++)fl(71,base+2*i+k,pos[k]);
     fl(78,get(44,1)+2*i+1,y/1254);
     if(col>22)for(const v of [i-58,i,i-57,i-58,i-1,i])b.writeUInt16LE(v,idx(1,count++));
   }
 }
 for(const v of tail)b.writeUInt16LE(v,idx(1,count++));
 put(46,1,count);
 // Clean neck and shirt plate. Keep the 2.5 collar motion and breathe
 // through the existing body parent; no hair pixels live on this mesh.
 put(41,15,3);
 for(let f=0;f<45;f++)fl(69,get(35,15)+f,10);
 const rows=[29,31,33,35,38,42,48,56];
 for(let i=0;i<456;i++){
   const v=rows[Math.floor(i/57)]*step,u=i%57*step;
   const neck=Math.max(0,Math.min(1,(900-v)/145));
   // Continue the portrait outline to y=759. Sample below the hard
   // shadow edge on the front of the neck, leaving the collar fixed.
   const blend=Math.max(0,Math.min(1,(u-552)/90));
   const align=Math.max(0,Math.min(1,(805-v)/62));
   const rear=Math.max(0,1-Math.abs(u-503)/64)*Math.max(0,Math.min(1,(790-v)/85));
   const sx=362-2.3*rear-3.6*blend*align+blend*Math.max(0,Math.min(1,(759-v)/20))*2.8+(u-585)*(neck*.67+(1-neck)*.78);
   const sy=1070+(v-793)*.85+blend*Math.max(0,793-v)*.61;
   const k=get(44,15)+2*i;
   fl(78,k,Math.max(3,Math.min(Math.min(762,650+Math.max(0,sy-1100)*.53),sx))/1024);fl(78,k+1,sy/1536);
 }
 // Body breathing
 // Breastbone rises gently, with the neck joint and hem fixed.
 assert.equal(get(18,16),15);assert.equal(get(22,15),20);
 put(0,11,57);put(0,12,40);put(72,56,34);put(73,39,56);put(74,39,1);
 put(16,16,2);put(19,15,39);put(21,15,3);put(40,15,16);
 for(let f=0;f<3;f++){
   const key=get(20,15)+f,p=get(60,key);
   fl(58,key,1);
   for(let j=0;j<5;j++)for(let i=0;i<4;i++){
     const q=p+2*(j*4+i);
     fl(71,q,-.26+i*1.6/3);
     fl(71,q+1,-.36+j*.39-f*[0,0,.003,.005,0][j]);
   }
 }
 for(let f=0;f<45;f++){
   const p=get(70,get(35,15)+f);
   for(let i=0;i<456;i++){
     const q=p+2*i;
     fl(71,q,(read(71,q)+.26)/1.6);
     fl(71,q+1,(read(71,q+1)+.36)/1.56);
   }
 }
 function strip(id,order,texture,fn,cols=2,rows=17){
   put(34,id,35+id-19);put(40,id,15);put(41,id,texture);
   const first=get(35,id);
   for(let j=0;j<2;j++){fl(68,first+j,1);fl(69,first+j,order);}
   let n=0;
   for(let r=0;r<rows;r++)for(let s=0;s<cols;s++){
     const i=cols*r+s,[u,v,x,y,swing]=fn(r,s);
     fl(78,get(44,id)+2*i,u/(texture===2?1254:1024));
     fl(78,get(44,id)+2*i+1,v/(texture===2?1254:1536));
     for(let j=0;j<2;j++){
       const p=get(70,first+j)+2*i;
       const pos=local(x+(j*2-1)*swing,y);
       fl(71,p,pos[0]);fl(71,p+1,pos[1]);
     }
     if(s&&r)for(const k of [i-cols-1,i,i-cols,i-cols-1,i-1,i])b.writeUInt16LE(k,idx(id,n++));
   }
   assert(cols*rows<=get(43,id)&&n<=get(46,id));
   put(43,id,cols*rows);put(46,id,n);
 }
 for(const side of [0,1])strip(19+side,side?17:32,3,(r,s)=>{
   const t=r/16;
   const center=(side?[900,898,892,890,890,894,901,911,923,938,952,965,974,978,978,969,961]:[726,723,721,725,732,743,757,773,789,802,814,823,829,830,826,817,807])[r];
   const u=Math.min(1022,center+(s-.5)*92);
   const cx=side?856+42*t+.77*(center-900):542+91*t+.89*(center-726);
   return [u,856+t*625,cx+(u-center)*(1.25+(side?.16:.10)*(1-t)**5),(side?589:557)+t*(side?568:600),(side?51:62)*t*t];
 });
 // The source bun shares an edge with the painted collar at y=791.
 // Sample only hair. Extend its hidden edge behind the moving neck.
 const bunEdge=[[630,495],[670,498],[710,502],[750,497],[780,489],
   [790,484],[792,455],[804,448],[816,442],[824,436]];
 strip(21,9,2,(r,s)=>{
   const [y,right]=bunEdge[r];
   const edge=right+12*Math.max(0,1-Math.abs(y-690)/85)+Math.min(1,Math.max(0,(y-680)/100))*(504-39*Math.max(0,(y-775)/49)-right);
   return [[260,428,right][s],y,[260,428,edge][s],y,10*((y-630)/194)**2];
 },3,bunEdge.length);
 // Localized fringe warp, anchored on both sides of the forehead.
 put(16,18,15);put(19,17,38);put(21,17,4);put(40,1,18);
 const x0=.25,y0=.11,dx=.085,dy=.053;
 for(let f=0;f<4;f++){
   const key=get(20,17)+f,p=get(60,key);
   fl(58,key,1);
   for(let j=0;j<9;j++)for(let i=0;i<9;i++){
     const q=p+2*(9*j+i);
     const bend=(i===2||i===3?2*(f%2)-1:i===4||i===5?2*Math.floor(f/2)-1:0)*[0,0,.1,.52,1,.45,0,0,0][j];
     fl(71,q,x0+i*dx+.008*bend);fl(71,q+1,y0+j*dy-.002*bend);
   }
 }
 put(40,21,18);
 require('./mouth.cjs')({get,put,fl,b,idx,local,dir,config,fs});
 b=require("./emotion.cjs")({b,get,put,fl,read,idx,local,dir,config,display,fs,setting,resize:v=>b=v});
 put(40,29,18);
 for(const id of [1,21,29])for(let f=0;f<get(36,id);f++)for(let i=0;i<get(43,id);i++){
   const q=get(70,get(35,id)+f)+2*i;
   fl(71,q,(read(71,q)-x0)/(8*dx));fl(71,q+1,(read(71,q+1)-y0)/(8*dy));
 }
 assert(core.Moc.prototype.hasMocConsistency(Uint8Array.from(b).buffer));
 // Fit the rear neck to the actual animated hairline. The head has a
 // different parent from the torso, so a fixed UV offset only fits at rest.
 const probe=core.Moc.fromArrayBuffer(Uint8Array.from(b).buffer);
 const rig=core.Model.fromMoc(probe);
 function gap(yaw,pitch,roll){
   rig.parameters.values.set(rig.parameters.defaultValues);
   rig.parameters.values.set([yaw,pitch,roll],13);
   rig.update();
   const head=rig.drawables.vertexPositions[1],body=rig.drawables.vertexPositions[15];
   const h=2*(33*57+22);
   const line=(r,k)=>{
     const j=2*(57*r+22)+k;
     return body[j]*.61+body[j+2]*.39;
   };
   const t=(head[h+1]-line(1,1))/(line(2,1)-line(1,1));
   const x=line(1,0)*(1-t)+line(2,0)*t;
   return (head[h]-x)/(body[2*80]-body[2*79]);
 }
 const restGap=gap(0,0,0);
 for(let f=0;f<45;f++){
   const yaw=(f%3-1)*8,pitch=(Math.floor(f/3)%5-2)*15,roll=(Math.floor(f/15)-1)*30;
   let delta=0;
   for(const y of [0,1])for(const z of [0,1]){
     const w=(y?Math.abs(pitch)/8:1-Math.abs(pitch)/8)*(z?Math.abs(roll)/3:1-Math.abs(roll)/3);
     delta+=w*(gap(yaw,y*Math.sign(pitch)*8,z*Math.sign(roll)*3)-restGap);
   }
   const p=get(70,get(35,15)+f);
   for(const row of [0,1,2])for(const col of [22,23]){
     const j=p+2*(57*row+col);
     fl(71,j,read(71,j)+delta*(read(71,j+2)-read(71,j)));
   }
 }
 rig.release();probe._release();
 // Keep repeat-filtered samples away from the shirt at the opposite edge.
 // Rows 0..18 are transparent. Trim geometry and UVs together so the
 // first painted hair pixels retain their original scale and position.
 const inset=16/step;
 for(let col=0;col<57;col++){
   const uv=get(44,1)+2*col+1;
   assert.equal(read(78,uv),0);
   fl(78,uv,16/1254);
 }
 const forms=new Set(Array.from({length:get(36,1)},(_,f)=>get(70,get(35,1)+f)));
 for(const pos of forms)for(let i=0;i<114;i++){
   const q=pos+i;
   fl(71,q,read(71,q)*(1-inset)+read(71,q+114)*inset);
 }
 // The legacy portrait was projected around pixel 651, while the eye
 // rig reflects around world X=.02. Share local geometry and retain
 // the mirror rig's reversed input bindings and root transform.
 if(name==='hyw_mirror'){
   const normal=fs.readFileSync('hyw-2.1.0/hyw.moc3');
   assert.equal(normal.readUInt32LE(64+71*4),at(71,0));
   // The torso now uses 3 yaw keys per pitch, down from 9.
   for(let f=0;f<45;f++){
     const key=get(35,15)+f;
     put(70,key,normal.readInt32LE(at(70,key+2-2*(f%3))));
   }
   for(const id of [1,2,7,13,15,16,19,20,21,22,27,28,29]){
     for(let f=0;f<get(36,id);f++){
       const pos=at(71,get(70,get(35,id)+f));
       normal.copy(b,pos,pos,pos+8*get(43,id));
     }
   }
 }
 fs.writeFileSync(file,b);
 for(const [path,data] of [[physicsPath,physics],[displayPath,display]])fs.writeFileSync(path,JSON.stringify(data,null,2)+'\n');
}
setTimeout(()=>['hyw','hyw_mirror'].forEach(build),300);
