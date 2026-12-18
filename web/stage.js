'use strict';
window.theatre=(()=>{
 const el=id=>document.getElementById(id),stage=el('stage'),root=el('actor'),bg=el('backdrop'),veil=el('veil');
 const reduced=matchMedia('(prefers-reduced-motion: reduce)').matches;
 const light=!!window.storyLowMemory||!!window.StoryDevice?.lowMemory()||navigator.hardwareConcurrency<=4||navigator.deviceMemory<=2;
 const cfg={speed:reduced?0:32,choice:!reduced,cast:!reduced,live:!reduced&&!light,trans:!reduced,camera:!reduced&&!light,weather:!reduced&&!light,lobby:true,lobbyVolume:30,bgm:30,se:54};
 try{Object.assign(cfg,JSON.parse(localStorage.getItem('storylite-playback-2')||'{}'))}catch{}
 const settings=el('settings'),controls=el('controls');
 const groups=el('groups');
 function selectGroup(index){
  Array.from(groups.children).forEach((btn,i)=>btn.setAttribute('aria-pressed',String(i===index)));
  for(const row of controls.children)row.hidden=Number(row.dataset.group)!==index;
  controls.scrollTop=0;
 }
 ['演出','声音'].forEach((label,i)=>{
  const b=document.createElement('button');b.textContent=label;b.onclick=()=>selectGroup(i);groups.append(b);
 });
 const lobbyInfo=document.createElement('small');
 const audioControls=[['lobby','大厅音乐'],['lobbyVolume','大厅音量',100],['bgm','剧情音乐',100],['se','剧情音效',100],['mute','全部静音']];
 for(const [id,label,max] of [['speed','文字速度',65],['choice','选项动效'],['cast','人物动作与表情符号'],['live','动态立绘与眨眼'],['trans','背景转场'],['camera','镜头平移与震动'],['weather','环境特效'],...audioControls]){
  const l=document.createElement('label'),input=document.createElement('input'),value=document.createElement('output');
  l.dataset.group=audioControls.some(([key])=>key===id)?1:0;
  l.append(Object.assign(document.createElement('span'),{textContent:label}));input.id='opt-'+id;input.type=max?'range':'checkbox';
  input.setAttribute('aria-label',label);
  if(id==='lobby'){lobbyInfo.id='lobbyInfo';l.firstChild.append(lobbyInfo);input.setAttribute('aria-describedby','lobbyInfo')}
  if(max){input.min=id==='speed'?11:0;input.max=max;input.value=id==='speed'?cfg.speed?76-cfg.speed:65:cfg[id]}
  else input.checked=cfg[id];
  const update=()=>{value.textContent=id==='speed'?(cfg.speed?Math.round(1000/cfg.speed)+' 字/秒':'即时'):cfg[id]+'%'};
  if(max){l.append(input,value);update()}else l.append(input);
  input.oninput=()=>{
   if(id==='mute'){el('volume').click();return}
   cfg[id]=max?id==='speed'?(+input.value===65?0:76-input.value):+input.value:input.checked;
   if(max)update();
   try{localStorage.setItem('storylite-playback-2',JSON.stringify(cfg))}catch{}
   syncVolume();stage.classList.toggle('plain',!cfg.choice);
   if(id==='lobby'||id==='lobbyVolume')syncLobby();
   if(id==='speed'&&!cfg.speed)finishText();
   if(id==='live'||id==='cast'||id==='weather')redraw();
   if(id==='camera'&&!cfg.camera){
    cancel(bg);
    for(const image of bg.querySelectorAll('img')){cancel(image);image.style.transform=''}
   }
   if(id==='trans'&&!cfg.trans){cancel(veil);for(const p of bg.children)for(const a of p.getAnimations())a.finish()}
  };
  controls.append(l);
 }
 stage.classList.toggle('plain',!cfg.choice);
 el('homeSettings').onclick=el('adjust').onclick=()=>{pauseAuto();selectGroup(0);settings.showModal()};
 el('dismiss').onclick=()=>settings.close();
 settings.onclick=e=>{
  if(e.target!==settings)return;
  const r=settings.getBoundingClientRect();
  if(e.clientX<r.left||e.clientX>r.right||e.clientY<r.top||e.clientY>r.bottom)settings.close();
 };
 settings.onclose=()=>resumeAuto();
 let pauseAuto=()=>{},resumeAuto=()=>{},redraw=()=>{};
 // Detached media elements work on file: without a server or CORS.
 const players=[new Audio(),new Audio()],sounds=Array.from({length:5},()=>new Audio());
 let current=-1,track=0,muted=false,fadeTimer,delayed=[],sfxCursor=0;
 for(const p of players){
  p.gain=0;
  p.ontimeupdate=()=>{
   const [a,b]=p.cue||[];
   if(!p.paused&&b&&b>a&&p.currentTime>=b-.045)p.currentTime=a;
  };
  p.onended=()=>{
   if(p===players[current]&&track&&!document.hidden){p.currentTime=p.cue[0]||0;playAudio(p)}
  };
 }
 async function sourceAudio(p,url,play=true){
  const ticket=p.ticket=(p.ticket||0)+1;
  if(p.local){URL.revokeObjectURL(p.local);p.local=null}
  if(url.startsWith('local/')){
   try{
    const response=await fetch(url);
    if(!response.ok)return false;
    const blob=await response.blob();
    if(ticket!==p.ticket)return;
    url=p.local=URL.createObjectURL(blob);
   }catch{return false}
  }
  p.src=url;
  if(play&&!document.hidden)playAudio(p);
  return true;
 }
 function release(p){
  p.ticket=(p.ticket||0)+1;
  if(p.local){URL.revokeObjectURL(p.local);p.local=null}
  p.pause();p.removeAttribute('src');p.load();
 }
 function playAudio(p){
  const ticket=p.ticket;
  p.blocked=false;
  p.play().catch(e=>{
   if(ticket!==p.ticket)return;
   if(e.name==='NotAllowedError')p.blocked=true;
   else if(e.name!=='AbortError')console.warn('媒体加载失败',p.src,e.message);
  });
 }
 // Lobby audio never uses a story crossfade slot or project-scoped music overrides.
 const lobby=new Audio();
 lobby.loop=true;
 let atHome=false,lobbyKey='',lobbySource='',lobbyPosition=0;
 function describeLobby(){
  lobbyInfo.textContent=!lobbyKey?'缺少 music/12.ogg':lobby.error?'音轨无法播放':muted?'已全部静音':'Shooting Stars';
 }
 lobby.onerror=describeLobby;
 function syncLobby(){
  lobby.volume=cfg.lobbyVolume/100;
  if(!atHome||!lobbyKey||!cfg.lobby||!cfg.lobbyVolume||muted||document.hidden){
   lobby.pause();return;
  }
  const url=media(lobbyKey);
  if(!url)return;
  if(url!==lobbySource){
   if(lobbySource)release(lobby);
   lobbySource=url;
   // Android may finish a document read after the reader has already left home.
   const loading=sourceAudio(lobby,url,false),ticket=lobby.ticket;
   loading.then(ok=>{
    if(ticket!==lobby.ticket)return;
    if(ok){
     if(lobbyPosition>0)lobby.currentTime=lobbyPosition;
     syncLobby();
    }
    else if(ok===false){lobbySource='';lobbyInfo.textContent='读取失败，请重新导入'}
   });
  }else if(lobby.paused&&lobby.hasAttribute('src')&&!lobby.error)playAudio(lobby);
 }
 function setLobby(home){
  atHome=home;
  if(home){
   lobbyKey=['music/12.ogg','music/shooting stars.ogg','music/shooting_stars.ogg'].find(k=>sources.has(k))||'';
   describeLobby();
  }
  if(!home&&lobbySource){
   if(lobby.readyState)lobbyPosition=lobby.currentTime;
   release(lobby);lobbySource='';
  }
  syncLobby();
 }
 function unlock(){
  const p=players[current];if(track&&p?.blocked)playAudio(p);
  if(atHome&&lobby.blocked)syncLobby();
 }
 for(const event of ['pointerdown','pointerup','keydown'])document.addEventListener(event,unlock,true);
 function syncVolume(){
  window.BondStage?.volume();
  for(const p of players){p.muted=muted;p.volume=Math.min(1,p.gain*cfg.bgm*(p.cue?.[2]??1)/100)}
  voice.muted=muted;voice.volume=cfg.se/100;
  for(const s of sounds){s.muted=muted;s.volume=cfg.se/100*(s.level??1)}
 }
 function song(id){
  const url=id&&(media('music/'+id+'.ogg')||window.BondStage?.music(id));
  if(id&&!url)id=0;
  if(id===track)return;
  clearInterval(fadeTimer);
  const old=players[current],gain=old?.gain||0;
  track=id;
  const p=id?players[current=current===0?1:0]:null;
  if(p){
   p.pause();p.gain=old?0:1;p.blocked=false;p.cue=stageAssets.tracks[id]||[0,0,1];
   p.loop=!p.cue[1];syncVolume();sourceAudio(p,url);
  }
  for(const other of players)if(other!==p&&other!==old){other.pause();other.gain=0}
  if(!old)return;
  const start=performance.now();
  fadeTimer=setInterval(()=>{
   const t=Math.min(1,(performance.now()-start)/310);
   old.gain=gain*(1-t);if(p)p.gain=t;
   syncVolume();if(t>=1){release(old);clearInterval(fadeTimer)}
  },30);
 }
 function effect(file,level=1){
  if(!file||!cfg.se||muted||document.hidden)return;
  const url=media('se/'+file);if(!url)return;
  const s=sounds[sfxCursor++%sounds.length];s.pause();s.level=level;
  s.volume=level*cfg.se/100;sourceAudio(s,url);
 }
 function cancelEffects(){for(const t of delayed)clearTimeout(t);delayed=[]}
 const voice=new Audio();
 function cueAudio(r,silent){
  if(voice.hasAttribute('src')||voice.ticket)release(voice);
  cancelEffects();song(r[5]);
  if(silent)return;
  const id=r[7]?.voice;
  const clip=id&&(media('voices/'+id)||media('se/'+id));
  if(clip&&!document.hidden){voice.volume=cfg.se/100;voice.muted=muted;sourceAudio(voice,clip)}
  let next=0;
  for(const [file,delay] of r[7]?.se||[]){
   const ms=Math.max(next,delay);next=ms+95;
   const go=()=>effect(file,file.startsWith('SFX_Emoticon')?.52:.82);
   if(ms)delayed.push(setTimeout(go,ms));else go();
  }
 }
 document.addEventListener('visibilitychange',()=>{
  syncLobby();
  if(document.hidden){
   cancelEffects();for(const s of [voice,...sounds,...players])s.pause();
  }else{if(track)playAudio(players[current]);if(voice.currentTime>0&&!voice.ended)playAudio(voice)}
 });
 // Reserve the final line wrapping before the first glyph appears.
 let typeTimer=0,complete=null;
 function finishText(){
  if(!complete)return false;
  clearTimeout(typeTimer);const done=complete;complete=null;done();return true;
 }
 function type(box,text,mode,skip=false){
  finishText();box.replaceChildren();box.hidden=false;
  const body=document.createElement('span');body.className='copy';box.append(body);
  const speed=skip||mode==='instant'?0:cfg.speed;
  const styled=Direction.rich(body,text);
  if(styled){
   if(!speed)return;
   if(mode==='smooth'){body.animate([{opacity:0},{opacity:1}],500);return}
   const start=performance.now();
   stage.classList.add('typing');
   complete=()=>{stage.classList.remove('typing');styled.draw(styled.length)};
   function draw(){
    const n=Math.floor((performance.now()-start)/speed);
    if(n>=styled.length){finishText();return}
    styled.draw(n);typeTimer=setTimeout(draw,speed);
   }
   draw();return;
  }
  if(!speed||!text){body.textContent=text;return}
  if(mode==='smooth'){
   body.textContent=text;body.animate([{opacity:0},{opacity:1}],500);return
  }
  const visible=document.createTextNode(''),rest=document.createElement('span');
  rest.style.visibility='hidden';rest.setAttribute('aria-hidden','true');rest.textContent=text;
  body.setAttribute('aria-label',text);body.append(visible,rest);
  const chars=Array.from(text),start=performance.now();let i=0,at=0;
  stage.classList.add('typing');
  complete=()=>{stage.classList.remove('typing');body.textContent=text;box.scrollTop=0};
  function write(){
   const time=performance.now()-start;
   while(i<chars.length&&time>=at){
    const c=chars[i++];at+=speed*(/[。！？]/.test(c)?3.3:/[，、…]/.test(c)?1.85:1);
   }
   if(i===chars.length){finishText();return}
   visible.data=chars.slice(0,i).join('');rest.textContent=chars.slice(i).join('');
   typeTimer=setTimeout(write,Math.max(10,at-time));
  }
  write();
 }
 const images=new Map();
 function img(src){
  if(images.has(src))return images.get(src);
  const i=new Image();i.alt='';i.decoding='async';const url=media(src);if(url)i.src=url;
  images.set(src,i);
  if(images.size>(light?6:14))images.delete(images.keys().next().value);
  return i;
 }
 let bgTicket=0,lastBG='',preload;
 function play(node,frames,ms,easing='ease-out'){
  return node.animate(frames,{duration:ms,easing,fill:'none'});
 }
 function cancel(node){for(const a of node.getAnimations())a.cancel()}
 function transition(plate,fx,skip){
  const old=bg.lastElementChild;
  for(const i of [...bg.children])if(i!==old)i.remove();
  if(old){cancel(old);old.classList.remove('tiles')}
  cancel(veil);veil.classList.remove('tiles');bg.append(plate);
  if(!old||skip||!cfg.trans){old?.remove();return}
  const [kind,len]=fx.t||['blend',500],ms=Math.min(1100,Math.max(250,len));
  let frames=[{opacity:0},{opacity:1}];
  const swipes={1:'inset(0 100% 0 0)',2:'inset(0 0 0 100%)',3:'inset(0 0 100% 0)',4:'inset(100% 0 0 0)',6:'circle(0% at 50% 50%)'};
  if(['left','right','up','down'].includes(kind)){
   const [x,y]=({left:[100,0],right:[-100,0],up:[0,100],down:[0,-100]})[kind];
   frames=[{transform:'translate('+x+'%,'+y+'%)'},{transform:'none'}];
   play(old,[{transform:'none'},{transform:'translate('+(-x)+'%,'+(-y)+'%)'}],ms,'ease-in-out');
  }else if(kind==='circle'||kind==='tiles'){
   veil.style.background='black';
   const tiled=kind==='tiles'&&!!CSS.registerProperty;
   veil.classList.toggle('tiles',tiled);
   const mask=tiled?[{'--radius':'0%'},{'--radius':'100%',offset:.5},{'--radius':'0%'}]:
    [{clipPath:'circle(0%)'},{clipPath:'circle(76%)',offset:.5},{clipPath:'circle(0%)'}];
   const close=play(veil,mask.map(v=>({...v,opacity:1})),ms,'ease-in-out');
   close.onfinish=()=>veil.classList.remove('tiles');
   frames=[{opacity:0},{opacity:0,offset:.49},{opacity:1,offset:.5},{opacity:1}];
  }else if(swipes[kind]&&!light)frames=[{clipPath:swipes[kind]},{clipPath:kind==='6'?'circle(75% at 50% 50%)':'inset(0 0 0 0)'}];
  else if(kind==='5'&&!light&&CSS.registerProperty){
   plate.classList.add('tiles');frames=[{'--radius':'0%'},{'--radius':'100%'}];
  }else if(kind==='fade_white'||(kind==='fade')){
   veil.style.background=kind==='fade_white'?'white':'black';
   play(veil,[{opacity:0},{opacity:1,offset:.45},{opacity:1,offset:.51},{opacity:0}],ms,'ease-in-out');
   frames=[{opacity:0},{opacity:0,offset:.44},{opacity:1,offset:.5},{opacity:1}];
  }
  const a=play(plate,frames,ms,'ease-in-out');
  a.onfinish=()=>{old.remove();plate.classList.remove('tiles')};
 }
 function moveCamera(plate,fx,skip){
  if(!plate||!cfg.camera)return;
  const [x,y,size,ms]=fx.zoom||[];
  if(!size&&skip)plate.firstElementChild.style.transform='';
  if(size&&Number.isFinite(ms)){
   const scale=Math.max(1,Math.min(6,2960/Math.max(200,size)));
   const dx=Math.max(-100,Math.min(100,-x/29.6*scale)),dy=Math.max(-100,Math.min(100,y/29.6*scale*innerWidth/innerHeight));
   const t='translate('+dx+'%,'+dy+'%) scale('+Math.max(scale,1+Math.max(Math.abs(dx),Math.abs(dy))*.02)+')';
   const image=plate.firstElementChild;
   if(!skip&&ms>0)play(image,[{transform:image.style.transform||'none'},{transform:t}],Math.min(ms,60000),'ease-in-out');
   image.style.transform=t;
  }
  if(!skip&&fx.shake)play(bg,[{transform:'none'},{transform:'scale(1.04) translate(-1%,.7%)'},{transform:'scale(1.04) translate(1%,-.55%)'},{transform:'scale(1.03) translate(-.5%,.4%)'},{transform:'none'}],370);
 }
 function background(id,fx,skip){
  const ticket=++bgTicket;
  if(lastBG===id&&!(fx.t&&['left','right','up','down','tiles','circle'].includes(fx.t[0]))){
   const [kind,len]=fx.t||[];
   if(!skip&&cfg.trans&&(kind==='fade_white'||kind==='fade')){
    cancel(veil);veil.style.background=kind==='fade_white'?'white':'black';
    play(veil,[{opacity:0},{opacity:1},{opacity:0}],Math.min(len,950),'ease-in-out');
   }
   moveCamera(bg.lastElementChild,fx,skip);return
  }
  if(!media('bg/'+id+'.jpg')){bg.replaceChildren();lastBG='';return}
  const i=img('bg/'+id+'.jpg');
  function show(){
   if(ticket!==bgTicket)return;
   const plate=document.createElement('div');plate.className='plate';
   plate.append(i.isConnected?i.cloneNode():i);transition(plate,fx,skip);lastBG=id;moveCamera(plate,fx,skip);
  }
  if(i.complete&&i.naturalWidth)show();else i.decode().then(show).catch(()=>{});
 }
 // The atlas coordinates and motion tracks use 200 design units per em.
 const emoteTracks=new Map(),em=n=>n/200+'em';
 function tracks(key){
  if(emoteTracks.has(key))return emoteTracks.get(key);
  const [ticks,parts]=window.stageEmotions[key];
  const data=parts.map(([[x,y,w,h,width,height],keys])=>({
   css:'width:'+em(width)+';height:'+em(height)+';background-size:'+102400/w+'% '+102400/h+'%;background-position:'+100*x/(1024-w)+'% '+100*y/(1024-h)+'%',
   frames:keys.map(([tick,dx,dy,r,sx,sy,opacity])=>({
    offset:tick/ticks,opacity,
    transform:'translate('+em(dx)+','+em(dy)+') rotate('+r+'deg) scale('+sx+','+sy+')'
   })),duration:ticks*1000/60
  }));
  emoteTracks.set(key,data);return data;
 }
 let markFrame=0,markCount=0;
 function clearMark(o){
  if(!o.bubble)return;
  for(const a of o.bubble.getAnimations({subtree:true}))a.cancel();
  o.bubble.remove();o.bubble=null;
  if(--markCount===0){cancelAnimationFrame(markFrame);markFrame=0}
 }
 // Marks share the actor layer but sit above every portrait. Read the actual
 // transformed skin, including near, gesture, slot moves and mobile offsets.
 function positionMarks(){
  markFrame=0;
  const cast=[...actors.values(),...[...leaving].filter(o=>o.bubble)];
  if(!cast.some(o=>o.bubble))return;
  const bounds=root.getBoundingClientRect();
  const heads=cast.map(o=>{
   const matrix=leaving.has(o)&&getComputedStyle(o.body).transform;
   const turn=matrix&&matrix!=='none'?new DOMMatrixReadOnly(matrix):null;
   return EmotionLayout.project(o.head,o.skin.getBoundingClientRect(),turn);
  });
  const opacity=cast.map(o=>o.bubble&&getComputedStyle(o.wrap).opacity);
  cast.forEach((o,i)=>{
   if(!o.bubble)return;
   const {x,y,size}=EmotionLayout.place(o.markKey,heads[i],heads,bounds.width);
   const style=o.bubble.style;
   style.transform='translate('+(x-bounds.left)+'px,'+(y-bounds.top)+'px)';
   style.fontSize=size+'px';style.opacity=opacity[i];
  });
  markFrame=requestAnimationFrame(positionMarks);
 }
 function bubble(o,key,delayMs=0){
  clearMark(o);
  if(!key||!cfg.cast)return;
  const b=document.createElement('div');b.className='mark '+key;
  b.setAttribute('aria-hidden','true');
  root.append(b);o.bubble=b;o.markKey=key;markCount++;
  if(!markFrame)markFrame=requestAnimationFrame(positionMarks);
  let animation;
  if(!Object.hasOwn(window.stageEmotions,key)||!media('ui/emotions.png')){
   const mark=document.createElement('b');mark.className='symbol-mark';
   mark.textContent=['#','…','…','!','♥','♪','?','!!','///','?!','💧','✧','…','?','☀','|||','~','♨','💧','Zzz'][StoryFormat.names.indexOf(key)]||'';
   b.append(mark);
   animation=play(mark,[{transform:'scale(0)',opacity:1},{transform:'scale(1.2)',offset:.18},{transform:'scale(1)',offset:.32},{opacity:1,offset:.84},{opacity:0}],1100);
   if(delayMs)animation.effect.updateTiming({delay:delayMs});
  }else for(const part of tracks(key)){
   const sprite=document.createElement('span');
   sprite.style.cssText=part.css;b.append(sprite);
   animation=play(sprite,part.frames,part.duration,'linear');
   if(delayMs)animation.effect.updateTiming({delay:delayMs});
  }
  if(animation)animation.onfinish=()=>{if(o.bubble===b)clearMark(o)};
  else clearMark(o);
 }
 const actors=new Map(),leaving=new Set();
 const fallMs=1783,{fallDirection}=StoryFormat;
 // ba-story-player, characterLayer: center offsets are not equally spaced.
 const slotOffsets=[0,-7/24,-1/6,0,1/6,7/24];
 const stageScale=.34/550;
 function create(k){
  const wrap=document.createElement('div'),body=document.createElement('div'),skin=document.createElement('div');
  wrap.className='portrait';body.className='gesture';skin.className='skin';
  const head=EmotionLayout.head(stageAssets.faces[k]),[x,y,w,h]=head.box;
  // Use the same stage units for each skeleton. Keep unusually cropped files in range.
  wrap.style.setProperty('--height',Math.min(.955,Math.max(.72,h*stageScale)));
  wrap.style.setProperty('--lift',Math.min(.035,Math.max(-.02,(-y-h)*stageScale)));
  wrap.style.setProperty('--origin',Math.max(-9,Math.min(9,100*(x/w+.5)))+'%');
  wrap.style.aspectRatio=w+'/'+h;
  const portrait=img('cast/'+k+'.webp');
  skin.append(portrait.isConnected?portrait.cloneNode():portrait);
  body.append(skin);wrap.append(body);root.append(wrap);
  return {wrap,body,skin,k,head};
 }
 function face(o,f,bright){
  const {skin,k}=o,info=stageAssets.faces[k],box=o.head.box;
  skin.dataset.face=f;skin.dataset.bright=+bright;skin.dataset.live=cfg.live?'1':'0';
  if(o.face!==f){
   o.face=f;const patch=Object.hasOwn(info.parts||{},f)?info.parts[f]:null;o.patch?.remove();o.patch=null;skin.firstChild.style.opacity='';
   if(patch){
    const [x,y,w,h]=patch,i=img('face/'+k+'-'+f+'.webp');
    const p=i.isConnected?i.cloneNode():i;p.className='face';
    Object.assign(p.style,{left:x/box[2]*100+'%',top:y/box[3]*100+'%',width:w/box[2]*100+'%',height:h/box[3]*100+'%'});
    skin.append(p);o.patch=p;
    if(!x&&!y&&w===box[2]&&h===box[3]){
     const hideBase=()=>{if(o.patch===p)skin.firstChild.style.opacity=0};
     if(p.complete&&p.naturalWidth)hideBase();else p.addEventListener('load',hideBase,{once:true});
    }
   }
  }
  const frozen=!cfg.live;
  if(frozen){
   if(typeof RigRotation==='undefined'||!RigRotation.candidate(k)){skin.rig?.dispose();return}
   skin.dataset.live='hold';
  }
  if(skin.rig&&skin.rig.frozen!==frozen)skin.rig.dispose();
  if(skin.rig)skin.rig.update(f,bright);
  else portraits.attach(skin,k,f,bright,frozen).catch(()=>{});
 }
 // Sway, recover, then drop. Ticks at 60 Hz, sizes in vh and angles in
 // degrees. Mirror the right-hand motion, keeping the same vertical speed.
 const fallTrack=[
  [0,0,0,0],[1,.5,0,.2],[4,4.5,0,2.1],[5,5.3,0,3.1],[9,6.9,0,6.1],
  [12,8,0,6.6],[17,9.3,0,6.9],[22,9.7,0,7],[25,8.8,0,6.4],
  [29,5.8,0,4.4],[33,2.7,0,2],[36,1.6,0,.6],[40,1.3,0,-.2],[46,1,0,-.6],
  [52,.9,0,-1],[56,.9,.6,-1.7],[60,.9,2.7,-2.6],[63,.9,5.7,-3.1],
  [65,.9,8.4,-3.4],[67,.9,12.5,-3.5],[69,.9,19.4,-1.7],[71,.9,29.7,3.1],
  [73,.9,44.4,9.6],[74,.9,53.5,13.3],[75,1.8,67,17],[76,4.1,86,20.6],
  [78,10.8,129,27],[81,17.2,166,33],[107,17.2,166,42]
 ];
 function removeActor(o){
  clearMark(o);cancel(o.body);cancel(o.wrap);o.skin.dataset.live='0';o.skin.rig?.dispose();
  o.wrap.remove();leaving.delete(o);
 }
 function fall(o,d){
  const frames=fallTrack.map(([tick,x,y,r])=>({
   offset:tick/107,transform:'translate('+d*x+'vh,'+y+'vh) rotate('+d*r+'deg)'
  }));
  leaving.add(o);
  const a=play(o.body,frames,fallMs,'linear');
  a.effect.updateTiming({fill:'forwards'});
  a.onfinish=()=>removeActor(o);
 }
 function act(body,cmd){
  const jump=[[0,0],[.15,-4.08],[.4,-4.45],[.75,-.7],[1,0]];
  let points,ms;
  if(cmd==='jump'||cmd==='hophop'){
   ms=cmd==='jump'?333:650;points=cmd==='jump'?jump:jump.map(([t,v])=>[t*.51,v]).concat(jump.slice(1).map(([t,v])=>[.51+t*.49,v]));
  }else if(cmd==='greeting'){
   ms=717;points=[[0,0],[.21,5.86],[.46,6.94],[.53,6.94],[.84,.42],[1,0]];
  }
  if(points)return play(body,points.map(([offset,y])=>({offset,transform:'translateY('+y+'vh)'})),ms,'linear');
  if(cmd==='shake'||cmd==='stiff'){
   const values=cmd==='shake'?[0,-2.78,2.78,-.69,.69,-.35,.35,0]:[0,...Array.from({length:15},(_,i)=>i%2?.49:-.49),0];
   return play(body,values.map(v=>({transform:'translateX('+v+'vh)'})),cmd==='shake'?483:783,'linear');
  }
 }
 function cast(fx,skip){
  const slots=fx.slots||[],active=new Set(),lit=slots.some(s=>s[8]),motion=cfg.cast&&!skip;
  // Each row is a complete snapshot. A seek or rapid turn must not leave
  // an older animation running over a restored or newly arrived portrait.
  for(const o of leaving)removeActor(o);
  for(const [key,o] of actors)if(o.arrival){
   if(o.arrival.currentTime<1300){actors.delete(key);removeActor(o)}
   o.arrival=null;
  }
  root.classList.toggle('still',!motion);
  const falling=[];
  if(motion&&fx.exit)for(const [key,o] of actors){
   const d=fallDirection(fx.exit[o.k]);
   if(!d||slots.some(s=>s[1]===o.k&&fallDirection(s[6])))continue;
   actors.delete(key);cancel(o.body);cancel(o.wrap);clearMark(o);
   // Retain the outgoing crop when the new cast changes the group scale.
   const style=getComputedStyle(o.wrap),height=style.height,bottom=style.bottom;
   Object.assign(o.wrap.style,{height,bottom});
   falling.push(o);fall(o,d);
  }
  const targetKeys=new Set(slots.map(s=>s[1]));
  for(const o of actors.values())if(!targetKeys.has(o.k)){o.skin.dataset.live='0';o.skin.rig?.dispose()}
  const used=new Set();
  for(const s of slots){
   const [i,k,f,p,shape,entry,action,em,hot,order,from]=s;
   const dir=fallDirection(action);
   if(!stageAssets.faces[k]||dir&&!motion)continue;
   const key=used.has(k)?k+'#'+i:k;used.add(k);active.add(key);
   let o=actors.get(key);const fresh=!o;
   if(!o){o=create(k);actors.set(key,o)}
   const {wrap,body,skin}=o,bright=!lit||!!hot;
   const pos=50+slotOffsets[p]*100;
   const delayMs=fresh&&!dir&&falling.some(old=>old.k===k||old.pos===pos)?1300:0;
   cancel(body);cancel(wrap);
   if(motion&&fresh&&from&&from!==p&&!entry&&slotOffsets[from]!=null){
    play(wrap,[{opacity:delayMs?0:1,left:(50+slotOffsets[from]*100)+'%'},{opacity:1,left:pos+'%'}],375,'ease-in-out');
   }else if(motion&&(fresh||entry)){
    const d=entry==='ar'?-1:entry==='al'?1:0;
    play(wrap,[{opacity:0,transform:'translateX(calc(-50% + '+d*45+'vw))'},{opacity:1,transform:'translateX(-50%)'}],d?420:235);
   }else if(motion&&!dir&&o.pos!==pos)play(wrap,[{left:o.pos+'%'},{left:pos+'%'}],375,'ease-in-out');
   o.pos=pos;wrap.style.left=pos+'%';wrap.style.zIndex=(bright?6:3)-Math.abs(p-3)+Math.max(0,Math.min(20,(order||1)-1))*10;
   if(motion&&fx.hit?.[i])Direction.hit(skin,fx.hit[i]);
   wrap.classList.toggle('center',p===3);
   wrap.style.setProperty('--side',p-3);
   wrap.classList.toggle('dim',!bright);wrap.classList.toggle('near',i===fx.near);
   wrap.classList.toggle('signal',shape==='sig');wrap.classList.toggle('shadow',shape==='black');
   face(o,f,bright);bubble(o,skip?'':em,delayMs);
   if(dir){actors.delete(key);fall(o,dir)}
   else if(motion)act(body,action);
   if(delayMs)for(const a of wrap.getAnimations({subtree:true})){
    a.effect.updateTiming({delay:delayMs,fill:'backwards'});
    if(a.effect.target===wrap)o.arrival=a;
   }
  }
  root.classList.toggle('crowd',slots.length>1);
  root.classList.toggle('group',slots.length>2);
  for(const [key,o] of actors){
   if(active.has(key))continue;
   actors.delete(key);o.skin.dataset.live='0';o.skin.rig?.dispose();clearMark(o);
   const cmd=fx.exit?.[o.k],d=cmd==='dl'?-1:cmd==='dr'?1:0;
   cancel(o.wrap);
   if(!motion||cmd==='hide'||leaving.size>=5)o.wrap.remove();
   else{
    leaving.add(o);o.wrap.style.zIndex=0;
    const a=play(o.wrap,[{opacity:1,transform:'translateX(-50%)'},{opacity:0,transform:'translateX(calc(-50% + '+d*43+'vw))'}],d?370:185);
    a.onfinish=()=>removeActor(o);
   }
  }
 }
 function show(row,skip,nextRows){
  const fx=row[7]||{};
  Direction.show(fx,skip,cfg);
  redraw=()=>{cast(fx,true);Direction.show(fx,true,cfg)};
  background(row[3],fx,skip);cast(fx,skip);cueAudio(row,skip);
  clearTimeout(preload);
  preload=setTimeout(()=>{
   const paths=new Set();
   for(const r of nextRows){
    paths.add('bg/'+r[3]+'.jpg');
    for(const [,k,f] of r[7]?.slots||[]){
     paths.add('cast/'+k+'.webp');
     if(stageAssets.faces[k]?.parts?.[f])paths.add('face/'+k+'-'+f+'.webp');
    }
    if(paths.size>=(light?2:6))break;
   }
   let budget=light?2:6;
   for(const src of paths){
    if(images.has(src))continue;
    if(budget--===0)break;
    img(src).decode().catch(()=>{});
   }
  },light?185:85);
 }
 function reset(){
  Direction.reset();emoteTracks.clear();finishText();bgTicket++;lastBG='';clearTimeout(preload);cancelEffects();clearInterval(fadeTimer);
  for(const s of [voice,...sounds,...players]){release(s);s.gain=0}
  for(const o of actors.values())clearMark(o);
  for(const o of leaving)removeActor(o);
  track=0;current=-1;portraits.clear();actors.clear();images.clear();leaving.clear();
  root.replaceChildren();bg.replaceChildren();cancel(veil);cancel(bg);redraw=()=>{};
 }
 function choose(box,index,commit){
  effect(stageAssets.click,.7);
  if(!cfg.choice){commit();return}
  const selected=box.children[index];
  for(const child of box.children){
   child.disabled=true;child.style.opacity='1';
   if(child!==selected)play(child,[{opacity:1},{opacity:0,transform:'translateY(8px)'}],180).effect.updateTiming({fill:'forwards'});
  }
  selected.classList.add('chosen');
  play(selected,[{transform:'scale(.96)'},{transform:'scale(1.045)',offset:.32},{transform:'scale(1)',opacity:1,offset:.75},{transform:'scale(.99)',opacity:0}],375);
  return setTimeout(commit,375);
 }
 function end(){
  Direction.reset();voice.pause();
  for(const o of actors.values())clearMark(o);
  for(const o of leaving)clearMark(o);
  cancelEffects();song(0);clearTimeout(preload);
  for(const s of sounds)s.pause();
 }
 return {show,reset,end,choose,cueMusic:song,finishText,type,settings,cfg,fallMs,fallDirection,setLobby,muted(v){muted=v;el('opt-mute').checked=v;syncVolume();describeLobby();syncLobby()},onSettings(open,close){pauseAuto=open;resumeAuto=close},status(){return {track,cache:images.size,music:players[current],sounds,voice,lobby}}};
})();
