const assert=require('node:assert/strict');
// A continuous lip contour with six poses (three expressions × open/closed).
// All colors come from opaque ink samples. No skin-colored expression tiles.
module.exports=function mouth({get,put,fl,b,idx,local}){
 const start=get(70,102);
 // The three legacy rectangles own seven forms. Use six for the lips
 // and the remaining invisible form for both retired rectangles.
 put(0,11,59);put(0,12,41);put(72,57,27);put(72,58,28);
 put(73,40,57);put(74,40,2);
 put(34,16,40);put(36,16,6);put(41,16,0);
 for(const id of [17,18]){
   put(34,id,0);put(35,id,108);put(36,id,1);fl(68,108,0);
 }
 const forms=Array.from({length:6},(_,i)=>i);
 // The old skin patch's screen color washed out the entire mouth. These
 // six art-mesh keys now carry opaque ink from the original eye palette.
 const ink=[4050,1086],shade=[4052,1102],wine=[4072,1130],rose=[2464,3086];
 for(const f of forms)for(const channel of [111,112,113]){
   fl(channel,1132+f,0);
 }
 let n=0,count=0;
 function band(steps,color,shape){
   for(let j=0;j<=steps;j++)for(let t=0;t<=1;t++){
     const i=n++,a=2*j/steps-1;
     const k=get(44,16)+2*i;
     fl(78,k,(color[0]+.5)/4096);fl(78,k+1,(color[1]+.5)/4096);
     for(const f of forms){
       const p=start+320*f+2*i;
       const [x,y]=shape(a,t,f%3-1,f>=3?1:0);
       const [u,v]=local(x,y);fl(71,p,u);fl(71,p+1,v);
     }
     if(j&&t)for(const v of [i-3,i,i-2,i-3,i-1,i])b.writeUInt16LE(v,idx(16,count++));
   }
 }
 // Form runs from a tense, trembling lip through rounded vowels to a
 // broad smile. The closed outline tapers towards the far cheek. When
 // open, the lower lip travels farther and rounds off below the tongue.
 function contour(a,t,m,o){
   const h=1-a*a, arc=Math.sqrt(h);
   const width=m>0?41:m<0?25:16;
   // Follow the projected cheek line for a closed smile. Keep vowel keys unchanged.
   const tilt=a*(m>0?(o?.3:6.6):3);
   const line=m>0?13*(h-.64):m<0?8*(.68-h)+1.5*Math.cos(3*Math.PI*a)*h:-.9*h;
   if(!o)return [800+width*a-(m>0?5:0),584+tilt+line+(2*t-1)*1.46*arc*(1-.21*a)];
   const span=m>0?39:m<0?17:10.8;
   const top=m>0?573-7*h:m<0?581-9*arc:585-14*arc;
   const bottom=m>0?573+42*h**.74:m<0?581+16*arc:585+18*arc;
   return [800+span*a+1.8*m,tilt+3*a+(1-t)*top+t*bottom];
 }
 // Inset each region from its own local upper and lower lip. At zero
 // aperture the three fills collapse onto the same line inside the lip.
 function fill(a,t,m,o,scale,upper,lower){
   if(!o)return contour(a,.5,m,0);
   const r=Math.sqrt(1-a*a);
   return contour(a*scale,.5+r*((t?lower:upper)-.5),m,1);
 }
 band(24,ink,contour);
 band(19,shade,(a,t,m,o)=>fill(a,t,m,o,.94,.045,.96));
 band(17,wine,(a,t,m,o)=>fill(a,t,m,o,.91,.22,.95));
 band(15,rose,(a,t,m,o)=>{
   if(!o)return contour(a,.5,m,0);
   const r=Math.sqrt(1-a*a);
   const upper=(m>0?.42:.49)+.18*a*a+.05*a;
   return contour(.74*a-.035,.73+r*((t?.924:upper)-.73),m,1);
 });
 assert(n<=187&&count<=750&&start+320*6<=get(70,108));
 put(43,16,n);put(46,16,count);
 for(const f of forms){put(70,102+f,start+320*f);fl(68,102+f,1);fl(69,102+f,29);}
 // Replace the baked lip pixels inside the head mesh with adjacent cheek
 // samples. These vertices share the same head warp as the portrait.
 const first=get(43,1),p=get(70,1),uv=get(44,1);
 let j=get(46,1);
 for(let i=0;i<4;i++){
   const x=i%2?824:777,y=i<2?576:594;
   const [u,v]=local(x,y);
   fl(71,p+2*(first+i),u);fl(71,p+2*(first+i)+1,v);
   fl(78,uv+2*(first+i),x/1254);fl(78,uv+2*(first+i)+1,(y-21)/1254);
 }
 for(const k of [0,3,1,0,2,3])b.writeUInt16LE(first+k,idx(1,j++));
 put(43,1,first+4);put(46,1,j);
 // Use a separate lower lip for the pout, leaving the skin uncovered.
 put(34,22,16);put(40,22,15);put(41,22,0);
 const lip=get(35,22);
 for(let f=0;f<2;f++){
   fl(68,lip+f,f*.96);fl(69,lip+f,30);
   for(let i=0;i<34;i++){
     const a=Math.floor(i/2)/8-1,t=i%2;
     const [u,v]=local(804+a*13,581+2.6*a+5.6*a*a+1.25*Math.exp(-16*a*a)+(t-.5)*3.6*Math.sqrt(1-a*a));
     const q=get(70,lip+f)+2*i;
     fl(71,q,u);fl(71,q+1,v);
     fl(78,get(44,22)+2*i,4050.5/4096);fl(78,get(44,22)+2*i+1,1086.5/4096);
   }
 }
 for(let j=0;j<16;j++){
   const i=2*j;
   [i,i+3,i+1,i,i+2,i+3].forEach((k,l)=>b.writeUInt16LE(k,idx(22,6*j+l)));
 }
 put(46,22,96);
};
