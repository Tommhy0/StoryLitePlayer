'use strict';
// A scene holds only one skeleton and a bounded cache of its own speech.
window.MemoryViewer=(()=>{
 const box=$('memory'),canvas=$('memCanvas'),ctx=canvas.getContext('2d',{alpha:false}),
  line=$('memLine'),speech=$('memSpeech'),msg=$('memState'),pick=$('memList'),
  rows=$('memRows'),search=$('memSearch'),language=$('memLang'),title=$('memTitle');
 const clamp=(n,a,b)=>Math.max(a,Math.min(b,n));
 const reduced=matchMedia('(prefers-reduced-motion: reduce)').matches;
 const origin={fish:'Fish Archive',viewer:'Spine Viewer',local:'本地目录',pack:'本地场景包'};
 let scene=null,engine=null,all=[],generation=0,ready=false;
 try{
  const saved=localStorage.getItem('sl.memory.lang');
  if(['zh','ja','ko'].includes(saved))language.value=saved;
 }catch{}
 language.onchange=()=>{try{localStorage.setItem('sl.memory.lang',language.value)}catch{}};
 async function loadRuntime(){
  if(!engine)engine=new Promise((ok,fail)=>{
   const e=document.createElement('script');e.src='spine-local.js';
   e.onload=()=>{e.remove();ok(window.LocalSpine)};
   e.onerror=()=>{e.remove();engine=null;fail(Error('Spine 运行库不可用'))};
   document.head.append(e);
  });
  return engine;
 }
 function audioSession(s){
  const buffers=new Map(),waiting=[];
  let loading=false;
  function get(path){
   if(!path||!s.ac)return;
   if(buffers.has(path))return buffers.get(path);
   const task=s.read(path).then(bytes=>s.dead?null:s.ac.decodeAudioData(bytes)).catch(()=>null);
   buffers.set(path,task);
   if(buffers.size>(low?3:7))buffers.delete(buffers.keys().next().value);
   return task;
  }
  function stop(){
   ++s.cue;loading=false;waiting.length=0;
   if(s.voice){s.voice.stop();s.voice.disconnect();s.voice=null}
   s.audibleKey=s.voiceLang=s.lastKey=null;
  }
  function candidates(key){
   const row=s.d.voices?.[key]||{};
   return [...new Set([row[language.value],row.ja,row.zh,row.ko].filter(Boolean))];
  }
  // A localized recording can outlast its Spine action or the next event.
  // Advance both the sound and its exact subtitle together when the channel is free.
  async function pump(){
   if(s.dead||s.voice||loading||!waiting.length)return;
   loading=true;
   const cue=s.cue,{key,words,speaker,paths}=waiting.shift();
   for(const path of paths){
    const data=await get(path);
    if(s.dead||cue!==s.cue)return;
    if(!data)continue;
    const p=s.ac.createBufferSource(),gain=s.ac.createGain();
    p.buffer=data;gain.gain.value=theatre.cfg.se/100;p.connect(gain).connect(s.master);
    p.onended=()=>{
     p.disconnect();gain.disconnect();
     if(s.dead||s.voice!==p||s.cue!==cue)return;
     s.voice=s.audibleKey=s.voiceLang=null;pump();
    };
    try{p.start()}catch{p.disconnect();gain.disconnect();continue}
    s.voice=p;s.audibleKey=key;
    const lang=s.d.voices?.[key];
    s.voiceLang=[language.value,'ja','zh','ko'].find(code=>lang?.[code]===path)||null;
    loading=false;caption(s,words,speaker,key);
    s.hideAt=Math.max(s.hideAt,s.t+data.duration+.3);return;
   }
   loading=false;caption(s,words,speaker,key);
   if(paths.length&&!s.dead&&!s.silent)warn(s,'此句语音不可用');
   pump();
  }
  function enqueue(key,words,speaker,paths=candidates(key)){
   if(waiting.length>=3)waiting.shift();
   waiting.push({key,words,speaker,paths});pump();
  }
  function releaseStream(){
   const el=s.stream;if(!el)return;
   s.stream=null;el.pause();const url=el.getAttribute('src');
   el.removeAttribute('src');el.load();s.streamNode?.disconnect();s.streamNode=null;
   if(url)URL.revokeObjectURL(url);
  }
  async function music(m){
   if(!m||!s.ac||!theatre.cfg.lobby||!theatre.cfg.lobbyVolume)return;
   try{
    const bytes=await s.read(m.path);if(s.dead)return;
    const amount=clamp((m.volume??1)*theatre.cfg.lobbyVolume/100,0,1);
    // Full tracks can stream from a local blob. Preserve AudioBuffer's exact
    // loop points when the pack requests a subrange, or a codec needs fallback.
    if(!m.loopStart&&!m.loopEnd&&s.ac.createMediaElementSource){
     try{
      const song=new Audio();s.stream=song;song.loop=true;song.preload='auto';
      song.volume=amount;
      song.src=URL.createObjectURL(new Blob([bytes]));
      s.streamNode=s.ac.createMediaElementSource(song);s.streamNode.connect(s.master);
      await song.play();
      if(s.dead)return;
      if(document.hidden||!pick.hidden)song.pause();
      return;
     }catch{releaseStream();if(s.dead)return}
    }
    const data=await s.ac.decodeAudioData(bytes);if(s.dead)return;
    const p=s.ac.createBufferSource(),gain=s.ac.createGain();
    p.buffer=data;p.loop=true;
    p.loopStart=m.loopStart<data.duration?m.loopStart:0;p.loopEnd=Math.min(m.loopEnd||data.duration,data.duration);
    gain.gain.value=amount;
    p.connect(gain).connect(s.master);s.song=p;p.start();
   }catch{if(!s.dead)warn(s,'该场景音乐暂时无法播放')}
  }
  return {stop,enqueue,music,get queued(){return waiting.length},preload(list){if(!s.silent)for(const k of list)get(candidates(k)[0])},
   dispose(){stop();buffers.clear();releaseStream();s.song?.stop();s.song?.disconnect();s.master?.disconnect();s.ac?.close().catch(()=>{})}};
 }
 function warn(s,text){msg.textContent=text;s.messageUntil=s.t+2.6}
 function dispose(){
  const s=scene;scene=null;
  if(s){
   s.dead=true;cancelAnimationFrame(s.frame);s.controls?.dispose();s.sound?.dispose();
   s.rig?.dispose();s.bg?.close();
  }
  canvas.width=canvas.height=1;
  box.classList.remove('ready','clean');speech.hidden=true;
  line.textContent=msg.textContent='';$('memAudio').hidden=$('memHide').hidden=true;
 }
 function sound(s){
  $('memAudio').innerHTML=icon(s.silent?'mute':'sound');
  $('memAudio').title=s.silent?'开启声音':'静音';
  $('memAudio').setAttribute('aria-label',$('memAudio').title);
  if(s.master)s.master.gain.setTargetAtTime(s.silent?0:1,s.ac.currentTime,.018);
 }
 function caption(s,words,speaker,key){
  s.lastKey=key;
  $('memName').textContent=speaker||s.d.speaker||'';
  s.words=Array.from(String(words||''));s.letters=-1;line.textContent='';s.started=s.t;
  s.hideAt=s.t+Math.max(4,s.words.length*.14);speech.hidden=!s.words.length;
 }
 function manual(s){
  if(!s.lines.length)return;
  const cue=s.lines[++s.index%s.lines.length];
  let length=0;
  for(const [track,name] of [[1,cue.body],[2,cue.mouth]]){
   if(s.rig.animations.includes(name)){s.rig.play(track,name,false,.14);length=Math.max(length,s.rig.animationInfo[name].duration)}
   else s.rig.clear(track);
  }
  s.clearAt=s.t+length+.05;
  s.sound.stop();s.sound.enqueue(null,cue.text,cue.speaker,cue.voice?[cue.voice]:[]);
 }
 function layout(s){
  const w=box.clientWidth||innerWidth,h=box.clientHeight||innerHeight;
  const density=Math.min(devicePixelRatio||1,Math.sqrt((low?920000:2250000)/(w*h)));
  canvas.width=Math.round(w*density);canvas.height=Math.round(h*density);
  const a=s.stage,scale=canvas.height/a.height;
  s.scale=scale;s.left=canvas.width>=a.width*scale?(canvas.width-a.width*scale)/2:
   clamp(canvas.width/2-(a.focus?.[0]??a.width/2)*scale,canvas.width-a.width*scale,0);
  s.width=w;s.height=h;
 }
 function draw(s,dt){
  const a=s.stage,w=canvas.width,h=canvas.height;
  s.t+=dt;
  if(s.t>=s.messageUntil){msg.textContent='';s.messageUntil=Infinity}
  if(s.t>=s.clearAt){s.rig.clear(1);s.rig.clear(2);s.clearAt=Infinity}
  ctx.setTransform(1,0,0,1,0,0);
  if(s.bg){
   const scale=Math.max(w/s.bg.width,h/s.bg.height),bw=s.bg.width*scale,bh=s.bg.height*scale;
   ctx.drawImage(s.bg,(w-bw)/2,(h-bh)/2,bw,bh);
  }else{ctx.fillStyle='#16203a';ctx.fillRect(0,0,w,h)}
  ctx.setTransform(s.scale,0,0,s.scale,s.left,0);ctx.translate(...a.origin);
  s.controls?.tick(dt);s.rig.draw(ctx,dt,sk=>s.controls?.pose(sk,dt));
  if(!speech.hidden){
   const letters=Math.min(s.words.length,reduced||!theatre.cfg.speed?s.words.length:Math.floor((s.t-s.started)*1000/theatre.cfg.speed)+1);
   if(s.letters!==letters){s.letters=letters;line.textContent=s.words.slice(0,letters).join('')}
   if(s.t>=s.hideAt&&!s.voice)speech.hidden=true;
  }
 }
 function render(s,now){
  if(s!==scene||document.hidden||!s.live||!pick.hidden)return;
  try{
   const delta=now-s.last;
   if(dueFrame(s,now,low?30:60)){
    draw(s,s.last?Math.min(.25,delta/1000):0);s.last=now;
   }
   s.frame=requestAnimationFrame(t=>render(s,t));
  }catch(err){s.live=false;msg.textContent='播放中断 · '+err.message;s.ac?.suspend()}
 }
 function pause(){
  const s=scene;if(!s)return;
  s.controls?.release(true);s.pointer=null;cancelAnimationFrame(s.frame);s.last=0;
  if(document.hidden||!pick.hidden){s.stream?.pause();s.ac?.suspend().catch(()=>{})}
  else{s.ac?.resume().catch(()=>{});s.stream?.play().catch(()=>{});render(s,performance.now())}
 }
 async function start(item){
  ++generation;dispose();pick.hidden=true;box.classList.remove('picking');
  const s=scene={t:0,index:-1,last:0,cue:0,silent:mute,live:false,d:item.descriptor,read:item.read};
  const d=s.d;
  title.textContent=item.title;msg.textContent='正在读取本地文件…';$('memChoose').hidden=false;
  try{
   if(window.AudioContext){
    s.ac=new AudioContext();s.master=s.ac.createGain();s.master.connect(s.ac.destination);
    s.ac.resume().catch(()=>{});
   }
   s.sound=audioSession(s);sound(s);
   const runtime=await loadRuntime();if(s.dead)return;
   const rig=await runtime.load(d,s.read,{gpu:true,alive:()=>!s.dead});
   if(s.dead){rig.dispose();return}
   s.rig=rig;
   if(d.background){
    const bg=await createImageBitmap(new Blob([await s.read(d.background)]));
    if(s.dead){bg.close();return}
    s.bg=bg;
   }
   const b=rig.bounds;
   const width=Math.max(b.width,b.height*box.clientWidth/Math.max(1,box.clientHeight));
   const height=Math.max(b.height,b.width*box.clientHeight/Math.max(1,box.clientWidth));
   s.stage=d.stage||{width,height,origin:[-b.x+(width-b.width)/2,b.y+(b.height+height)/2]};
   if(!(s.stage.width>0&&s.stage.height>0))throw Error('场景没有有效的显示区域');
   s.lines=Array.isArray(d.dialogue)?d.dialogue:[];
   if(d.interactive||!s.lines.length){
    s.controls=MemorialControl.create(rig,{
     cn:d.cnPages,idle:d.animations?.idle,intro:!reduced,reduced,head:s.stage.head,
     hide:()=>{speech.hidden=true;s.sound.stop()},preload:keys=>s.sound.preload(keys),
     say:key=>s.sound.enqueue(key,d.subtitles?.[key],d.speaker)
    });
   }else{
    const idle=d.animations?.idle||rig.animations.find(n=>/^idle/i.test(n))||rig.animations[0];
    if(idle)rig.play(0,idle,true,0);
    manual(s);
   }
   layout(s);s.live=true;msg.textContent='';box.classList.add('ready');
   $('memAudio').hidden=$('memHide').hidden=false;
   draw(s,0);pause();s.sound.music(d.music);
  }catch(err){
   if(s.dead)return;
   dispose();msg.textContent='场景无法打开 · '+err.message;
   $('memChoose').hidden=false;
  }
 }
 function makeRows(){
  const normalize=s=>s.normalize('NFKC').replace(/[\s_()（）·-]/g,'').toLowerCase();
  const term=normalize(search.value),frag=document.createDocumentFragment();
  const items=term?all.filter(i=>{
   const key=i.stem.toLowerCase(),full=i.fullName||i.descriptor.fullName||MemorialCatalog[key]?.fullName;
   const outfit=i.title.match(/(?:（[^（）]*）|\([^()]*\))$/)?.[0]||'';
   return [i.title,i.stem,i.descriptor.speaker,i.id,full&&full+outfit].some(s=>typeof s==='string'&&normalize(s).includes(term));
  }):all;
  $('memCount').textContent=items.length+' 个场景';
  $('memHint').hidden=!items.length;
  for(const item of items){
   const d=item.descriptor;
   const el=button('',()=>start(item),'memEntry');
   el.dataset.stem=item.stem;
   const head=node('div','memLabel'),meta=node('div','memFlags');
   head.append(node('b','',item.title),node('small','',item.stem));
   el.title=item.title+' · '+(origin[item.source]||'本机目录')+' · '+item.stem;
   if(/^ch0060bg_home$/i.test(item.stem))meta.append(node('span','','纯背景'));
   if(d.music)meta.append(node('span','','音乐'));
   const voices=Object.values(d.voices||{});
   for(const [k,label] of [['zh','中'],['ja','日'],['ko','韩']])if(voices.some(row=>row[k]))meta.append(node('span','',label));
   el.append(head,meta);el.insertAdjacentHTML('beforeend',icon('play'));
   if(item.id===scene?.d.id)el.classList.add('selected');
   frag.append(el);
  }
  if(!items.length)frag.append(node('p','memEmpty',term?'没有匹配的场景':ready?'暂无记忆大厅':'正在读取目录…'));
  rows.replaceChildren(frag);rows.scrollTop=0;
  const issues=MemorySources.issues;
  $('memIssues').hidden=!issues.length;
  $('memIssues').querySelector('summary').textContent=issues.length+' 条目录提示';
  $('memIssues').querySelector('p').textContent=issues.slice(0,12).join('\n');
 }
 function select(show){
  if(!show&&!scene?.live)return;
  pick.hidden=!show;box.classList.toggle('picking',show);
  $('memChoose').hidden=show&&!scene?.live;
  title.textContent=show?'场景选择':scene.d.title;
  if(show){
   $('memNotice').hidden=true;
   if(!scene)search.value='';
   const offset=rows.scrollTop;makeRows();
   if(scene)rows.scrollTop=offset;
  }
  pause();
 }
 async function open(id){
  const run=++generation;
  if(!box.open)box.showModal();
  dispose();theatre.setLobby(false);
  ready=false;all=[];select(true);
  try{
   await readySources;
   const entries=await MemorySources.list();
   if(run!==generation||!box.open)return;
   all=entries;ready=true;
   const chosen=id&&all.find(item=>item.id===id);
   if(chosen)start(chosen);
   else makeRows();
  }catch(e){if(run===generation)rows.replaceChildren(node('p','memEmpty',e.message))}
 }
 async function refreshList(){
  const entries=await MemorySources.list();
  if(!box.open||pick.hidden)return;
  all=entries;ready=true;search.value='';makeRows();
 }
 function point(e,s){
  const rect=canvas.getBoundingClientRect();
  return [((e.clientX-rect.left)*canvas.width/rect.width-s.left)/s.scale-s.stage.origin[0],
           s.stage.origin[1]-(e.clientY-rect.top)*canvas.height/rect.height/s.scale];
 }
 canvas.oncontextmenu=e=>e.preventDefault();
 canvas.onpointerdown=e=>{
  const s=scene;if(!s?.live||!pick.hidden||s.pointer||e.button!==0||!e.isPrimary)return;
  if(box.classList.contains('clean')){box.classList.remove('clean');return}
  s.ac?.resume().catch(()=>{});
  s.pointer={id:e.pointerId,x:e.clientX,y:e.clientY,threshold:e.pointerType==='mouse'?6:10};
  canvas.setPointerCapture?.(e.pointerId);
  s.controls?.press(...point(e,s));
 };
 canvas.onpointermove=e=>{
  const s=scene,p=s?.pointer;if(!p||p.id!==e.pointerId)return;
  p.dragged||=Math.hypot(e.clientX-p.x,e.clientY-p.y)>=p.threshold;
  s.controls?.move(...point(e,s),p.dragged);
 };
 function up(e,cancel=false){
  const s=scene,p=s?.pointer;if(!p||p.id!==e.pointerId)return;
  s.pointer=null;
  if(s.controls)s.controls.release(cancel);
  else if(!cancel&&!p.dragged)manual(s);
 }
 canvas.onpointerup=e=>up(e);
 canvas.onlostpointercapture=canvas.onpointercancel=e=>up(e,true);
 addEventListener('blur',()=>{if(scene){scene.controls?.release(true);scene.pointer=null}});
 $('memExit').onclick=()=>box.close();
 $('memAudio').onclick=()=>{if(scene){scene.silent=!scene.silent;sound(scene);scene.ac?.resume().catch(()=>{})}};
 $('memHide').onclick=()=>{if(scene?.live&&pick.hidden)box.classList.toggle('clean')};
 $('memChoose').onclick=()=>select(pick.hidden);
 search.oninput=makeRows;
 box.addEventListener('cancel',e=>{
  if(!pick.hidden&&scene?.live){e.preventDefault();select(false)}
  else if(box.classList.contains('clean')){e.preventDefault();box.classList.remove('clean')}
 });
 box.addEventListener('close',()=>{
  if(!box.open){++generation;dispose();theatre.setLobby(view==='home')}
 });
 box.addEventListener('keydown',e=>{
  if(e.repeat||e.ctrlKey||e.altKey||e.metaKey||!pick.hidden||!scene?.live)return;
  if(e.key===' '||e.key==='ArrowRight'){e.preventDefault();if(scene.controls)scene.controls.tap();else manual(scene)}
  if(e.key.toLowerCase()==='m')$('memAudio').click();
  if(e.key.toLowerCase()==='h')$('memHide').click();
 });
 addEventListener('resize',()=>{if(scene?.live)layout(scene)});
 document.addEventListener('visibilitychange',pause);
 const readySources=StoryLiteMemorial.list();
 return Object.freeze({open,refreshList,loadRuntime,language:()=>language.value,status:()=>scene&&({
  id:scene.d?.id,renderer:scene.rig?.renderer,playing:scene.live,seconds:scene.t,muted:scene.silent,audio:scene.ac?.state,
  loop:scene.stream?.loop??scene.song?.loop,duration:scene.stream?.duration??scene.song?.buffer.duration,
  musicTime:scene.stream?.currentTime,lastKey:scene.lastKey,control:scene.controls?.status(),
  audibleKey:scene.audibleKey,voiceLang:scene.voiceLang,queued:scene.sound?.queued,
  animations:scene.rig?.animations.slice()
 })});
})();
