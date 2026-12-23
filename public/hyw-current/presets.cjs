// L/R aperture, L/R brow height, brow shape, lid tilt, smile arc,
// blush, tear, iris form, mouth form, aperture, pursing.
const poses={
 Smile:[.86,.86,.10,.08,0,-.05,.34,.20,0,0,.84,0,0],
 Sad:[.78,.78,-.23,-.18,-1,-.67,0,.17,1,0,-1,0,0],
 Angry:[.8,.8,-.45,-.51,1,1,0,.22,0,-.3,-.28,0,0],
 Surprised:[1.15,1.15,.95,.97,0,0,0,0,0,-1,0,1,0],
 Pout:[.76,.76,-.48,-.51,.83,.56,0,.44,0,0,0,0,1],
 Speak:[.95,.95,0,0,0,0,0,0,0,0,.5,.78,0],
 Focus:[.80,.80,-.84,-.84,.37,.22,0,0,0,-.26,0,0,0],
 Daydream:[.72,.72,.03,.08,0,-.05,0,0,0,.25,.05,.18,0],
 Sleep:[0,0,-.14,-.14,-.13,0,0,.08,0,0,.05,.04,0],
 Joy:[0,0,.35,.35,-.08,0,1,.68,0,0,1,.97,0],
 Wink:[0,.95,.42,.12,.04,0,.88,.33,0,0,.98,0,0],
 Curious:[1.06,1,-.52,.87,-.2,.04,0,.07,0,-.22,0,.29,0],
 Shy:[.78,.78,.03,.06,-.73,-.24,.13,1,0,0,.31,0,0],
};
module.exports=(dir,config,fs)=>{
 const ids='EyeLOpen EyeROpen BrowLY BrowRY BrowForm LidTilt EyeSmile Cheek Tear EyeBallForm MouthForm MouthOpenY MouthPout'.split(' ');
 for(const {Name,File} of config.FileReferences.Expressions){
   if(!poses[Name])continue;
   const Parameters=ids.map((key,i)=>({Id:'Param'+key,Value:poses[Name][i],Blend:i<2?'Multiply':'Overwrite'}));
   const FadeInTime=({Sleep:.85,Shy:.55,Angry:.17,Surprised:.13})[Name]??.27;
   fs.writeFileSync(dir+'/'+File,JSON.stringify({Type:'Live2D Expression',FadeInTime,FadeOutTime:.34,Parameters},null,2)+'\n');
 }
};
