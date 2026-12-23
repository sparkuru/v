// Rasterize the Cubism mesh dumps for the package cover and preview.
const fs = require('node:fs');
const path = require('node:path');
const folder = process.argv[2];
const N = 1254;
const tex = [0,1,2,3,4].map(i=>fs.readFileSync(path.join(folder,'tex'+i)));
for(const stem of process.argv.slice(3)){
 const meshes=require(folder+'/'+stem+'.json'), out=Buffer.alloc(N*N*4), masks={}
 for(const m of [...meshes].sort((a,b)=>a.order-b.order)){
 if(!m.opacity)continue
 const v=m.v.map((t,i)=>627+(i%2?-1:1)*1254*t),uv=m.uv,sz=m.texture===4?128:m.texture===3?1024:m.texture===2?1254:m.texture?2048:4096,T=tex[m.texture],ma=masks[meshes.indexOf(m)]=new Uint8Array(N*N)
 for(let k=0;k<m.indices.length;k+=3){
 let a=m.indices[k]*2,b=m.indices[k+1]*2,c=m.indices[k+2]*2
 let x=v[a],y=v[a+1],dx=v[b]-x,dy=v[b+1]-y,ex=v[c]-x,ey=v[c+1]-y,det=dx*ey-dy*ex
 if(!det)continue
 for(let j=Math.max(0,Math.floor(Math.min(y,v[b+1],v[c+1])));j<Math.min(N,Math.max(y,v[b+1],v[c+1]));j++)
 for(let i=Math.max(0,Math.floor(Math.min(x,v[b],v[c])));i<Math.min(N,Math.max(x,v[b],v[c]));i++){
 let s=((i+.5-x)*ey-(j+.5-y)*ex)/det,t=((j+.5-y)*dx-(i+.5-x)*dy)/det,r=1-s-t
 if(s<0||t<0||r<0)continue
 let u=Math.floor(sz*(uv[a]*r+uv[b]*s+uv[c]*t)),w=Math.floor((m.texture===3?1536:sz)*(1-uv[a+1]*r-uv[b+1]*s-uv[c+1]*t)),p=4*(w*sz+u),l=j*N+i
 let alpha=T[p+3]*m.opacity/255
 if(m.masks.length)alpha*=masks[m.masks[0]][l]/255
 if(!alpha)continue
 ma[l]=alpha*255
 const prev=out[l*4+3]/255*(1-alpha), sum=prev+alpha
 for(let z=0;z<3;z++)out[l*4+z]=Math.round((out[l*4+z]*prev+T[p+z]*alpha)/sum)
 out[l*4+3]=Math.round(sum*255)
 }
 }
 }
 fs.writeFileSync(folder+'/'+stem+'.rgba',out)
}
