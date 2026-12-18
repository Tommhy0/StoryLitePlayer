'use strict';
const EmotionLayout=(()=>{
 // The library centred each foreground clip at frame 38. Restore that centre
 // relative to AA's Emoticon node, including the lower positions of Chat and Sigh.
 const centres={
  Angry:[74,-13],Bulb:[0,-5],Chat:[-16,209],Dot:[-106,32],Exclaim:[26,-36],
  Heart:[-106,34],Music:[44,-59],Question:[26,-33],Respond:[-2,-25],Sad:[42,62],
  Shy:[-106,29],Sigh:[-40,302],Steam:[-141,-14],Surprise:[-9,2],Sweat:[115,-14],
  Tear:[-25,21],Think:[-104,25],Twinkle:[-4,-20],Upset:[-104,32],Zzz:[59,-16]
 };
 const clamp=(n,lo,hi)=>Math.max(lo,Math.min(n,hi));
 // Work in the cropped skeleton's coordinates. Use a stable face patch, even
 // on the base expression, so changing expressions cannot move the anchor.
 function head(info={}){
  const crop=info.box;
  const box=Array.isArray(crop)&&crop[2]>0&&crop[3]>0&&crop.every(Number.isFinite)?crop:[-400,-1400,800,1400];
  const [x,y,w,h]=box,face=info.parts?.['99']||info.parts?.['02'];
  const valid=Array.isArray(face)&&face.every(Number.isFinite)&&face[2]>0&&face[2]<.75*w&&face[3]>0&&face[3]<.35*h;
  const cx=clamp((valid?face[0]+face[2]/2:-x)/w,.12,.88);
  const cy=valid?clamp((face[1]+face[3]/2)/h,.14,.55):.28;
  // Emoticon (-257,388) and Char_Pos (-33,-880) share a parent. One
  // skeleton unit spans 1.11 UI units. Limit outliers in custom crops.
  return {box,cx,cy,anchor:clamp((-y-1268/1.11)/h,cy-.2,cy-.08),unit:1/(1.11*clamp(h,1165,1545))};
 }
 function project(head,{left,top,width,height},turn){
  const cx=left+width/2,cy=top+height/2;
  if(turn){
   // getBoundingClientRect includes the expanded bounds of a falling portrait.
   const ratio=head.box[2]/head.box[3];
   height/=Math.abs(turn.a)+Math.abs(turn.b)*ratio;
   width=height*ratio;left=cx-width/2;top=cy-height/2;
  }
  return {x:left+head.cx*width,y:top+head.cy*height,anchor:top+head.anchor*height,unit:height*head.unit,cx,cy,turn};
 }
 function place(key,p,heads,width){
  const [dx,dy]=Object.hasOwn(centres,key)?centres[key]:[0,0];
  const unit=Math.min(p.unit,width*.00072),size=200*unit;
  let room=p.x-size*.75,right=width-p.x-size*.75;
  for(const q of heads){
   const gap=p.x-q.x;
   if(gap>0)room=Math.min(room,gap*.43,gap-size*.87);
   else if(gap<0)right=Math.min(right,-gap*.43);
  }
  // In a tight group keep the mark on its owner's side of the midpoint
  // and lift it above the eyes as the gap closes.
  const reach=(224-dx)*unit,shift=clamp(Math.max(room,-right),-reach,reach);
  const lift=size?clamp((reach-shift)/(.55*size),0,1):0;
  const base=p.anchor+dy*unit;
  const y=Math.max(size,base-lift*Math.max(0,base-p.y+1.55*size));
  const x=Math.min(p.x-shift,Math.max(width-.75*size,p.x-size));
  if(p.turn){
   const {a,b}=p.turn,u=x-p.cx,v=y-p.cy;
   return {x:p.cx+a*u-b*v,y:p.cy+b*u+a*v,size};
  }
  return {x,y,size};
 }
 return {head,project,place};
})();
if(typeof module!=='undefined')module.exports=EmotionLayout;
