// Append keyforms instead of changing the source portrait or the iris masks.
module.exports=function emotion({b,get,put,fl,read,idx,local,dir,config,display,fs,setting,resize}){
 const assert=require('node:assert/strict');
 const more={49:64,50:320,68:1280,69:1280,70:1280,71:640000,72:128,73:64,74:64,75:64,76:64,77:128,102:64,141:1280,142:1280};
 for(const [s,size] of Object.entries(more)){
   const off=64+4*(+s+1),cut=b.readUInt32LE(off);
   b=Buffer.concat([b.subarray(0,cut),Buffer.alloc(size),b.subarray(cut)]);
   for(let i=off;b.readUInt32LE(i);i+=4)b.writeUInt32LE(b.readUInt32LE(i)+size,i);
 }
 resize(b);
 const alloc=(field,n)=>{const pos=get(0,field);put(0,field,pos+n);return pos};
 const keys={};
 function axis(id,values){
   const slot=alloc(13,1),start=alloc(14,values.length);
   put(56,id,slot);put(57,id,1);put(75,slot,start);put(76,slot,values.length);
   values.forEach((v,j)=>fl(77,start+j,v));
   return slot;
 }
 for(const name of ['Cheek','EyeSmile','LidTilt','Tear','BrowForm']){
   const id=alloc(5,1),Id='Param'+name,signed=['LidTilt','BrowForm'].includes(name);
   for(const s of [49,51,52,53,54,55,56,57,102,103,104,114,115,116]){
     const w=s===49||s===102?8:4,base=b.readUInt32LE(64+s*4);
     b.copy(b,base+id*w,base+51*w,base+52*w);
   }
   b.write(Id,b.readUInt32LE(264)+id*64);
   fl(52,id,signed?-1:0);
   keys[name]=axis(id,signed?[-1,0,1]:name==="Cheek"?[0,.68,1]:[0,1]);
   display.Parameters.push({Id,GroupId:'',Name:name});
 }
 const brow=[axis(22,[-1,0,1]),axis(21,[-1,0,1])];
 function forms(id,axes,fn){
   const slots=alloc(11,axes.length),binding=alloc(12,1);
   put(73,binding,slots);put(74,binding,axes.length);put(34,id,binding);
   let table=[[]];
   axes.forEach((a,j)=>{
     put(72,slots+j,a);
     table=Array.from({length:get(76,a)},(_,k)=>table.map(row=>[...row,k])).flat();
   });
   const n=get(43,id),first=alloc(9,table.length);
   put(35,id,first);put(36,id,table.length);
   table.forEach((row,j)=>{
     const p=alloc(10,Math.ceil(n/8)*16);
     put(70,first+j,p);fl(68,first+j,1);fl(69,first+j,35);
     for(const s of [141,142])put(s,first+j,get(107,id));
     fn(first+j,p,...row);
   });
 }
 
 const seq=(n,fn)=>Array.from({length:n},(_,i)=>fn(i));
 for(let side=0;side<2;side++){
   const eye=3+6*side,open=side?20:22;
   fl(51,17-side,1.15);
   // Preserve six blink samples, extending the last interval for surprise.
   fl(77,get(75,open)+5,1.15);
   for(const id of [eye,eye+2,eye+3,eye+5]){
     const src=get(35,id),closed=id===eye+5;
     forms(id,[closed?open+1:open,keys.LidTilt,keys.EyeSmile],(key,p,j,t,s)=>{
       fl(68,key,read(68,src+j));fl(69,key,read(69,src+j));
       const a=get(70,src+j),h=closed?0:read(77,get(75,open)+j);
       for(let i=0;i<get(43,id)*2;i+=2){
         const x=read(71,a+i),y=read(71,a+i+1);
         const u=Math.max(-1,Math.min(1,(x-.5)/.26)),arc=1-u*u;
         const inner=side?-u:u;
         const tilt=(t-1)*inner*.083*Math.min(h*2,1);
         const lift=closed?.045*arc-s*(.16*arc-.005):
           -s*arc*(.042+.17*Math.max(0,y-.35))+.038*(1-h)*arc;
         fl(71,p+i,x);fl(71,p+i+1,y+tilt+lift+(h>1?(y-.59)*.15:0));
       }
     });
   }
   // Uniform iris scaling. Keep the upper rim under the lashes at low gaze.
   for(let j=0;j<3;j++){
     const p=get(70,get(35,eye+1)+j);
     for(let k=0;k<get(43,eye+1)*2;k++){
       // Round the lower ink boundary inside the original sclera mask.
       const x=read(71,p+k-1),y=read(71,p+k);
       const arc=k%2?Math.max(0,1-((x-.5)/.24)**2):0;
       const rim=arc*Math.max(0,(y-.52)/.18)**2;
       const c=.49;
       fl(71,p+k,c+(read(71,p+k)-c)*1.04-(k%2?.044:0)+.061*rim);
     }
   }
   // Dampen the gaze parent around its central key on both axes.
   const start=get(20,side?10:13),n=get(22,side?10:13)*2;
   for(let j=0;j<9;j++)for(let k=0;k<n;k++){
     const center=read(71,get(60,start+4)+k),p=get(60,start+j)+k;
     fl(71,p,center+(read(71,p)-center)*(k%2?.47:.76));
   }
 }
 // Pout expands the cheek contours locally. Keep the ears, neck and
 // eye covers fixed, and leave the original key untouched at zero.
 fl(51,15,6);fl(52,15,-6);
 const head=get(70,1);
 forms(1,[12],(k,p,puff)=>{
   fl(69,k,read(69,1));
   for(let i=0;i<get(43,1);i++){
     const x=(i%57)*1254/56,y=Math.floor(i/57)*1254/56;
     const weight=(cx,cy,w,h)=>Math.max(0,1-((x-cx)/w)**2-((y-cy)/h)**2)**2;
     const dx=i<29*57?puff*(15*weight(883,584,94,79)-4*weight(590,533,76,74)):0;
     const v=dx?local(x+dx,y):[read(71,head+i*2),read(71,head+i*2+1)];
     fl(71,p+2*i,v[0]);fl(71,p+2*i+1,v[1]);
   }
 });
 // Crossfade the whole lip, including all interior bands, into the
 // pursed contour. Never superimpose a straight line across the pout.
 const lipStart=get(35,16);
 forms(16,[27,28,12],(key,p,m,o,pout)=>{
   const source=lipStart+m+3*o;
   put(70,key,get(70,source));
   fl(68,key,1-pout);fl(69,key,29);
   for(const s of [141,142])put(s,key,get(s,source));
 });
 // Drop detached lash islands, including a second fragment near the mole.
 // The original mole is part of the portrait and stays on the head.
 for(const id of [6,12]){
   let count=0;
   for(let j=0;j<get(46,id);j+=3){
     const tri=seq(3,k=>b.readUInt16LE(idx(id,j+k)));
     const [x,y]=seq(2,k=>tri.reduce((sum,i)=>sum+read(78,get(44,id)+2*i+k)*4096/3,0));
     if(id===6?(x<213&&y>3001||x<257&&y>3037):y>2338)continue;
     for(const v of tri)b.writeUInt16LE(v,idx(id,count++));
   }
   put(46,id,count);
 }
 // Reuse retired art meshes, retaining the original UV and index capacities.
 function surface(id,texture,strips){
   put(40,id,15);put(41,id,texture);
   let n=0,count=0;const vertices=[];
   for(const [steps,fn] of strips)for(let j=0;j<=steps;j++)for(let t=0;t<2;t++){
     const i=n++,v=fn(j/steps,t),q=get(44,id)+2*i;
     fl(78,q,v[0]);fl(78,q+1,v[1]);vertices.push(v[2]);
     if(j&&t)for(const k of [i-3,i,i-2,i-3,i-1,i])b.writeUInt16LE(k,idx(id,count++));
   }
   assert(n<=get(43,id)&&count<=get(46,id));
   put(43,id,n);put(46,id,count);
   return (p,...args)=>vertices.forEach((fn,i)=>{
     const [x,y]=local(...fn(...args));fl(71,p+2*i,x);fl(71,p+2*i+1,y);
   });
 }
 // Follow each painted brow with a narrow strip of adjacent fringe/skin.
 const base=(side,a)=>side?[871+50*a,377+.012*(50*a-9)**2]:[582+182*a,301+.00152*(182*a-51)**2];
 const clean=surface(29,2,[0,1].map(side=>[38,(a,t)=>{
   const [x,y]=base(side,a);
   // Follow the strand tangent across the ink, without resampling
   // a whole band from a single horizontal row.
   const slope=side?(x<901?-.07:-.18):x<650?.19:x<687?.40:x<716?.29:.44;
   const offset=5-10*t;
   if(side)return [(x+slope*t*10)/1254,(y-5+t)/1254,()=>[x,y-offset]];
   return [(x-slope*(offset+5))/1254,(y+5)/1254,()=>[x,y-offset]];
 }]));
 clean(get(70,127));fl(68,127,1);fl(69,127,21);
 for(const side of [0,1]){
   const id=side?13:7;
   const draw=surface(id,0,[[40,(a,t)=>[4050.5/4096,1086.5/4096,(h,f)=>{
     const inner=side?1-a:a;
     const x=(side?853:589)+a*(side?67:170)-(side?-1:1)*f*inner*7;
     const y=(side?394:327)+(side?21:31)*a-4*a*(1-a)*(side?12:15)
       -h*23+f*(inner-.48)*38;
     return [x,y+(t-.5)*(side?4.6:5.7)*Math.sin(Math.PI*a)**.55*(.63+.7*inner)];
   }]]]);
   forms(id,[brow[side],keys.BrowForm],(k,p,h,f)=>{draw(p,h-1,f-1);fl(69,k,22)});
 }
 // A transparent radial falloff and a small specular glint share a material.
 const raw=Buffer.alloc(128*128*4);
 for(let y=0;y<128;y++)for(let x=0;x<128;x++){
   const r=((x-63.5)/63)**2+((y-63.5)/63)**2;
   raw.set(x<5&&y<5?[255,250,253,230]:[247,104,132,Math.round(81*Math.max(0,1-r)**2)],4*(128*y+x));
 }
 fs.writeFileSync(dir+'/flush.raw',raw);require('child_process').execFileSync('ffmpeg',['-v','error','-y','-f','rawvideo','-pixel_format','rgba','-video_size','128x128','-i',dir+'/flush.raw','-frames:v','1',dir+'/flush.png'],{});fs.unlinkSync(dir+'/flush.raw');
 config.FileReferences.Textures.push('flush.png');
 fs.writeFileSync(setting,JSON.stringify(config,null,2)+'\n');
 const cheeks=surface(27,4,[[625,476,86,43],[846,528,46,30]].map(([x,y,w,h])=>[8,(a,t)=>[.04+.92*a,.04+.92*t,c=>[x+w*(2*a-1)*(c===2?1.24:1),y+h*(2*t-1)*(c===2?1.22:1)+14*(a-.5)]]]));
 forms(27,[keys.Cheek],(k,p,c)=>{cheeks(p,c);fl(68,k,c===2?.74:c*.68);fl(69,k,21)});
 // Fine hatch marks only above Joy's blush threshold.
 const strokes=surface(2,0,[...seq(6,i=>[595+i*11,478+i*1.45]),...seq(4,i=>[832+i*8,527+i*2])].map(([x,y])=>[5,(a,t)=>[2464.5/4096,3086.5/4096,()=>[x+8*a,y+10*a+(t-.5)*2.1*Math.sin(a*Math.PI)]]]));
 forms(2,[keys.Cheek],(k,p,c)=>{strokes(p);fl(68,k,c===2?.43:0);fl(69,k,22)});
 const wet=surface(28,4,[[612,443,36],[841,507,19]].map(([x,y,w])=>[16,(a,t)=>[.018,.018,()=>[x+w*a,y+(x<700?-3:8)*a+2*Math.sin(Math.PI*a)+(t-.5)*3.7*Math.sin(Math.PI*a)]]]));
 forms(28,[keys.Tear],(k,p,c)=>{wet(p);fl(68,k,c);fl(69,k,36)});
 assert(get(0,9)<=540&&get(0,10)<=379488&&get(0,11)<=96&&get(0,12)<=64);
 require('./presets.cjs')(dir,config,fs);
 return b;
};
