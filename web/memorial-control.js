'use strict';
// Drive existing Spine clips. Track names and event payloads come from the opened file.
(function(){
 const clamp=(v,min,max)=>Math.min(max,Math.max(min,v));
 function eventKey(event){
  const name=String(event.name||'').replaceAll('\\','/'),key=String(event.stringValue||'').trim();
  if(!key||/^dev_/i.test(key)||!(/(?:^|\/)talk$/i.test(name)||/(^|\/)sound\//i.test(name)))return '';
  return key.split(/[\\/]/).pop().replace(/\.(mp3|wav|ogg|m4a)$/i,'').toLowerCase();
 }
 function clips(rig,cn){
  const names=new Map(rig.animations.map(n=>[n.toLowerCase(),n]));
  const find=n=>names.get(n.toLowerCase());
  const pick=n=>(cn&&find(n+'_CN'))||find(n);
  function pair(base){
   const alternate=cn&&find(base+'_M_CN')&&find(base+'_A_CN');
   const suffix=alternate?'_CN':'';
   return [find(base+'_M'+suffix),find(base+'_A'+suffix)];
  }
  const talks=[...new Set([...names.keys()].map(n=>n.match(/^(talk_\d+)_m(?:_cn)?$/)?.[1]).filter(Boolean))]
    .sort((a,b)=>Number(a.slice(5))-Number(b.slice(5))).map(pair).filter(v=>v[0]);
  return {pick,pair,talks};
 }
 function create(rig,options={}){
  const {pick,pair,talks}=clips(rig,!!options.cn);
  const info=rig.animationInfo||{},idle=pick('Idle_01')||options.idle||rig.animations.find(n=>/^idle/i.test(n))||rig.animations[0];
  const intro=pick('Start_Idle_01'),blink=pick('Eye_Close_01'),extra=pick('Idle_01_R');
  const rng=options.random||Math.random;
  const duration=name=>info[name]?.duration??0;
  let mode='idle',current='',index=-1,t=0,nextBlink=10+rng()*5,nextExtra=60+rng()*10,finish=false;
  let target=null,direction=null,held=null,dead=false,serial=0;
  const points=new Map(),offsets=new Map(),seen=new Set();
  const clear=(n,mix=.16)=>rig.clear(n,mix);
  function base(){
   if(idle)rig.play(0,idle,true,.16);
   mode='idle';current='';finish=false;
  }
  if(intro&&intro!==idle&&duration(intro)>0&&options.intro!==false){
   mode='intro';current=intro;rig.play(0,intro,false,0);
   if(idle)rig.queue(0,idle,true,0,.18);
  }else base();
  function reset(){
   // Some localized lines outlast their Spine clip. The audio session owns
   // the caption lifetime; only explicit user actions interrupt it.
   clear(1);clear(2);finish=false;seen.clear();current='';mode='idle';target=null;direction=null;
  }
  function run(next,tracks,loop=false,then=null){
   clear(3,.08);clear(4,.15);mode=next;current=tracks[0]||'';finish=false;serial++;seen.clear();
   for(const [i,name] of tracks.entries()){
    const n=i+1,tail=then?.[i];
    if(name){
     rig.play(n,name,loop&&duration(name)>0,.14);
     if(tail)rig.queue(n,tail,duration(tail)>0,0,.12);
    }else if(tail)rig.play(n,tail,duration(tail)>0,.1);
    else clear(n);
   }
  }
  const offEvent=rig.onEvent(e=>{
   if(dead||!(mode==='talk'&&e.track===1||mode==='intro'&&e.track===0)||e.animation!==current)return;
   const key=eventKey(e),stamp=key+'@'+e.time;
   if(!key||seen.has(stamp))return;
   seen.add(stamp);options.say?.(key,serial);
  });
  const offEnd=rig.onComplete(e=>{
   if(dead)return;
   if(e.track===3||e.track===4){clear(e.track);return}
   if(e.animation!==current)return;
   if(mode==='intro'&&e.track===0||e.track===1&&(mode==='talk'||mode==='ending'))finish=true;
  });
  function skipIntro(){
   if(dead||mode!=='intro')return;
   options.hide?.();base();
  }
  function tap(){
   if(dead||held)return;
   const wasIntro=mode==='intro';
   if(wasIntro)skipIntro();
   if(mode==='ending')reset();
   if(mode!=='idle'||!talks.length)return;
   index=(index+1)%talks.length;
   if(!wasIntro)options.hide?.();
   run('talk',talks[index]);
   // Preload only this utterance, never the entire library.
   const keys=(info[current]?.events||[]).map(eventKey).filter(Boolean);
   options.preload?.([...new Set(keys)].slice(0,3));
  }
  function boneAt(name,x,y,r){
   const p=points.get(name);return p&&Math.hypot(p.x-x,p.y-y)<r;
  }
  function head(x,y){
   const [cx,cy,rx,ry]=options.head||[];
   if(rx&&ry)return ((x-cx)/rx)**2+((y-cy)/ry)**2<=1;
   // The IK target follows the hairline, including when the head is tilted.
   // Keep the lower face and neck free for the separate pinch gesture.
   if(points.has('touch_point'))return boneAt('touch_point',x,y,245)||
     (boneAt('head_rot',x,y,205)&&y>=(points.get('touch_eye')?.y??0)-65);
   for(const [name,p] of points)if(/^(head_rot|head|face|neck|nose|eye_center)$/.test(name)&&Math.hypot(x-p.x,y-p.y)<210)return true;
   return false;
  }
  function press(x,y){
   if(dead||held)return;
   held={x,y,time:t,pat:!!head(x,y),moved:false,speaking:mode==='talk'};
  }
  function hold(){
   if(!held?.pat||!['idle','talk','intro','ending'].includes(mode))return false;
   const start=pair('Pat_01'),sustain=pair('Pat_02');
   if(!start[0]&&!sustain[0])return false;
   if(mode==='intro')skipIntro();else options.hide?.();
   target='touch_point';direction={x:0,y:0};run('pat',start,!sustain[0],sustain);
   return true;
  }
  function move(x,y,crossed){
   if(dead||!held)return;
   if(crossed&&!held.moved){
    held.moved=true;
    // Choose once per gesture. A swipe over the head must win over gaze
    // without waiting for the half-second stationary hold threshold.
    if(!hold()&&mode==='idle'&&!held.speaking){
     const hand=boneAt('handfollow',held.x,held.y,180)&&pair('HandFollow_01')[0];
     const face=pair('Pinch_01')[0]&&['face_ik','neck_ik'].find(n=>boneAt(n,held.x,held.y,170));
     if(hand){target='handfollow';run('hand',pair('HandFollow_01'),false,pair('HandFollow_02'))}
     else if(face){target=face;run('face',pair('Pinch_01'),false,pair('Pinch_02'))}
     else if(points.has('touch_eye')||pair('Look_01')[0]){target='touch_eye';run('look',pair('Look_01'),false,pair('Look_02'))}
    }
   }
   if(target)direction={x:x-held.x,y:y-held.y};
  }
  function release(cancel=false){
   if(!held||dead)return;
   const press=held;held=null;
   const ending={pat:'PatEnd_01',look:'LookEnd_01',hand:'HandFollowEnd_01',face:'PinchEnd_01'}[mode];
   if(ending){
    target=null;direction=null;
    const p=pair(ending);
    if(p[0]&&duration(p[0])>0)run('ending',p);
    else reset();
   }else if(!cancel&&!press.moved&&!press.speaking)tap();
  }
  function tick(dt){
   if(dead)return;
   t+=dt;
   if(finish){
    if(mode==='intro'){mode='idle';current='';finish=false}
    else reset();
   }
   if(held&&!held.moved&&t-held.time>=.5)hold();
   if(options.reduced||mode!=='idle'||held)return;
   if(t>nextBlink&&blink){nextBlink=t+10+rng()*5;rig.play(3,blink,false,.03)}
   if(t>nextExtra&&extra){nextExtra=t+60+rng()*10;rig.play(4,extra,false,.16)}
  }
  const limits={touch_eye:[-48.1,79,-57.2,98.3,.15],touch_point:[-9.6,13.5,-33.9,32.6,.1],handfollow:[-147.7,179.3,-148,148.4,.15],
   face_ik:[-30,30,-30,30,.1],neck_ik:[-30,30,-30,30,.1]};
  let watched;
  function pose(skeleton,dt){
   watched??=skeleton.bones.map(b=>[b.data.name.toLowerCase(),b]).filter(([n])=>Object.hasOwn(limits,n)||/^(head_rot|head|face|neck|nose|eye_center)$/.test(n));
   for(const [name,b] of watched){
    const spot=points.get(name)||{};spot.x=b.worldX;spot.y=b.worldY;points.set(name,spot);
    if(!Object.hasOwn(limits,name))continue;
    const active=target===name&&direction;
    if(!active&&!offsets.has(name))continue;
    const [l,r,lo,hi,tau]=limits[name],parent=b.parent;
    let x=0,y=0;
    if(active){
     x=direction.x;y=direction.y;
     if(parent){
      const det=parent.a*parent.d-parent.b*parent.c;
      if(Math.abs(det)>1e-6)[x,y]=[(parent.d*x-parent.b*y)/det,(parent.a*y-parent.c*x)/det];
     }
    }
    const v=offsets.get(name)||{x:0,y:0},k=1-Math.exp(-dt/(active?tau:.24));
    v.x+=(clamp(x,l,r)-v.x)*k;v.y+=(clamp(y,lo,hi)-v.y)*k;
    if(!active&&Math.abs(v.x)+Math.abs(v.y)<.03){offsets.delete(name);continue}
    offsets.set(name,v);b.x+=v.x;b.y+=v.y;
   }
  }
  return {tap,press,move,release,tick,pose,skipIntro,
   status(){return {mode,current,index,lines:talks.length}},
   dispose(){dead=true;held=null;offEvent();offEnd();offsets.clear();points.clear()}};
 }
 const api=Object.freeze({create,eventKey,clips});
 if(typeof module!=='undefined')module.exports=api;else window.MemorialControl=api;
})();
