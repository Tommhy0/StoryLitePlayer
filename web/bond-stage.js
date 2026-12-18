'use strict';
// Resolve against the original story row indices, before pagination and branch expansion.
(function(){
 function entry(volume,episode,table){
  if(!episode||!volume)return;
  const info=table?.[episode[0]];
  if(!info||String(info.character)!==String(volume.key))return;
  if(episode[4]?.[1]&&info.schedule&&Number(episode[4][1])!==Number(info.schedule))return;
  return info;
 }
 function annotate(rows,cues,onRow){
  const marks=new WeakMap(),changes=new Map(cues.map(([i,clip,voice])=>[String(i),clip?{clip,voice}:null]));
  function walk(list,prefix,active){
   for(let i=0;i<list.length;i++){
    const row=list[i],path=prefix+i;
    if(changes.has(path))active=changes.get(path);
    if(active)marks.set(row,active);
    if(active)onRow?.(row,path,list[i-1]);
    if(row[0]==='q'){
     const ends=row[1].map((option,n)=>Array.isArray(option[1])?walk(option[1],path+'/'+n+'/',active):active);
     if(ends[0]&&ends.every(e=>e?.clip===ends[0].clip)&&ends[0].clip!==active?.clip){
      active={...ends[0],carry:true};
     }
    }
   }
   return active;
  }
  walk(rows,'',null);return marks;
 }
 // Keep waits separate from text pages. Never mutate, recompile or cache the source story.
 function prepareTimeline(rows,data){
  const beats=new WeakMap(),joined=new Set((data.join||[]).map(String));
  const marks=annotate(rows,data.cues,(row,path)=>{
   const ms=data.timing?.[path];
   if(ms!=null||joined.has(path))beats.set(row,{ms,join:joined.has(path)});
  });
  const virtual=[];
  function wait(clip,ms){
   if(!clip||!(ms>0))return;
   const row=['fx','','','','',0,'',{wait:0}];
   marks.set(row,{clip});beats.set(row,{ms,virtual:true});virtual.push(row);
  }
  const at=data.silent?.at??data.cues[0]?.[0];
  if(data.silent){
   const events=data.silent.events;
   events.slice(0,-1).forEach(([time,name],i)=>wait(name,events[i+1][0]-time));
  }else if(data.lead&&Number.isInteger(at)){
   wait('Idle_01',data.lead);
   if(data.musicDelay)beats.get(virtual[0]).musicDelay=data.musicDelay;
  }
  const repairs=[],omitted=new WeakSet();
  let projected=rows;
  if(virtual.length||data.repairs?.length){
   projected=rows.slice();
   // Insert backwards to keep indices relative to the original story block.
   for(const [start,end,clip,ms] of [...(data.repairs||[])].reverse()){
    const replacement=['fx','','','','',0,'',{wait:0}];
    const mark=marks.get(rows[start]);
    marks.set(replacement,mark?.clip===clip?mark:{clip});
    beats.set(replacement,{virtual:true,ms,events:true});
    projected.splice(start,0,replacement);
    repairs.push({replacement,clip,original:rows.slice(start,end)});
   }
   projected.splice(at,0,...virtual);
  }
  return {marks,beats,projected,opening:marks.get(projected[at]),repairs,omitted};
 }
 function resolveRepairs(s,eventsFor,captions){
  for(const {replacement,original,clip} of s.repairs){
   // If the local language pack is missing any of these lines, retain all
   // available story text. Fully lost clips can still play their own audio.
   if(!original.length)continue;
   const events=eventsFor(clip).filter(e=>!/_sfx$/i.test(e.key));
   if(events.length&&events.every(e=>captions?.[e.key])){
    for(const row of original)s.omitted.add(row);
   }else s.omitted.add(replacement);
  }
 }
 // Only timestamps within one animation are comparable. An identical event on
 // a second timeline is a duplicate; different keys even 1 frame apart are not.
 function speechEvents(events,readKey){
  const seen=new Set(),result=[];
  for(const event of events){
   const key=readKey(event),id=key+'@'+event.time;
   if(!key||seen.has(id))continue;
   seen.add(id);result.push({key,ms:event.time*1000});
  }
  return result;
 }
 // The compiled #wait values omit pauses embedded in the original subtitle
 // strings. Anchor each utterance to its model event, keeping split captions
 // together. Don't replace story text with the standalone lobby translation.
 function speechAnchors(rows,beats,events){
  const result=new WeakMap();
  const words=events.filter(e=>!/_sfx$/i.test(e.key));
  if(words.length<2||rows.length<words.length)return result;
  const cuts=[],groups=[];
  for(let i=1;i<rows.length;i++){
   if(beats.get(rows[i-1])?.ms===0)continue;
   cuts.push(i);
   if(!beats.get(rows[i])?.join)groups.push(i);
  }
  const count=words.length-1;
  if(cuts.length<count)return result;
  const boundaries=groups.length===count?groups:cuts;
  // When one speech event spans several lines, keep the original line breaks
  // and choose the closest script boundary in order, without skipping a line.
  const lengths=rows.map(r=>Math.max(1,r[1]?.length||0));
  const total=lengths.reduce((sum,n)=>sum+n,0);
  let last=-1;
  for(let i=0;i<count;i++){
   let best=last+1,min=Infinity;
   for(let j=last+1;j<=boundaries.length-count+i;j++){
    const at=boundaries[j];
    const split=lengths.slice(0,at).reduce((sum,n)=>sum+n,0)/total;
    const score=Math.abs(split-(i+1)/words.length)+(beats.get(rows[at])?.join ? .12 : 0);
    if(score<min){min=score;best=j}
   }
   last=best;result.set(rows[boundaries[best]-1],words[i+1].ms);
  }
  return result;
 }
 if(typeof module!=='undefined'){module.exports={entry,annotate,prepareTimeline,resolveRepairs,speechEvents,speechAnchors};return}
 const canvas=document.getElementById('bondScene'),stage=document.getElementById('stage');
 const ctx=canvas.getContext('2d',{alpha:false});
 let session=null;
 const info=(v,e)=>entry(v,e,window.BondCues);
 function halt(s){
  cancelAnimationFrame(s.frame);s.frame=0;s.last=0;
  for(const voice of s.voices)releaseVoice(s,voice);
  s.voiceKey=null;s.waiting.length=0;
  s.voiceTicket++;
 }
 function hide(s){
  halt(s);s.mark=null;s.current=null;s.pending=false;s.block=false;s.clock=null;
  stage.classList.remove('bond-live');canvas.hidden=true;
 }
 function stop(){
  const s=session;if(!s)return;
  session=null;hide(s);s.rig?.dispose();canvas.width=canvas.height=1;
  if(s.bgm)URL.revokeObjectURL(s.bgm);
 }
 function prepare(volume,ep,rows,source=rows){
  stop();
  const data=info(volume,ep);
  if(!data||!data.cues.length&&!data.silent||data.length&&rows.length!==data.length)return;
  // Different translations may have different page breaks even under the same episode ID.
  if(data.shape!=null&&window.BondCueShape?.(source)!==data.shape)return;
  const s=session={data,...prepareTimeline(rows,data),original:rows,voices:new Set(),waiting:[],voiceTicket:0,
   starts:new WeakMap(),failed:false,frame:0,last:0};
  s.source=MemorySources.find(data.key).catch(()=>null);
 }
 function copy(row,parts){
  const s=session,mark=s?.marks.get(row);if(!mark)return;
  for(const part of parts)s.marks.set(part,mark);
  const beat=s.beats.get(row);
  if(beat&&parts.length===1&&parts[0][0]===row[0])s.beats.set(parts[0],beat);
 }
 function resize(s){
  const w=stage.clientWidth||innerWidth,h=stage.clientHeight||innerHeight;
  const density=Math.min(devicePixelRatio||1,Math.sqrt((low?850000:2100000)/(w*h)));
  canvas.width=Math.max(1,Math.round(w*density));canvas.height=Math.max(1,Math.round(h*density));
  const a=s.item.descriptor.stage||{width:3012,height:1694.25,origin:[1506,1694.25]};
  const scale=canvas.height/a.height,extra=canvas.width-a.width*scale;
  const left=extra>=0?extra/2:Math.min(0,Math.max(extra,canvas.width/2-(a.focus?.[0]??a.width/2)*scale));
  s.transform=[scale,0,0,scale,left+a.origin[0]*scale,a.origin[1]*scale];
 }
 function paint(s,dt){
  ctx.setTransform(1,0,0,1,0,0);ctx.fillStyle='#0b1221';ctx.fillRect(0,0,canvas.width,canvas.height);
  ctx.setTransform(...s.transform);s.rig.draw(ctx,dt);
 }
 function frame(s,now){
  if(session!==s||!s.mark||document.hidden||theatre.settings.open)return;
  try{
   const ms=now-s.last,ticket=s.frame;
   if(dueFrame(s,now,low?30:60)){
    const tick=s.last?Math.min(250,ms):0;
    s.elapsed+=tick;paint(s,tick/1000);s.last=now;
    if(s.waiting.length&&!voicesBusy(s))dispatch(s);
    const clock=s.clock;
    if(clock?.musicDelay&&(clock.musicDelay-=tick)<=0){
     clock.musicDelay=0;theatre.cueMusic(s.data.music);
    }
    if(clock&&(clock.left-=tick)<=0&&s.elapsed>=clock.at&&
      (!clock.at||!s.waiting.length)&&(!clock.boundary||!voicesBusy(s))){
     s.clock=null;
     clock.advance();
     if(session!==s||!s.mark||s.frame!==ticket)return;
    }
   }
   s.frame=requestAnimationFrame(t=>frame(s,t));
  }catch(e){
   const retry=s.redraw;fail(s,e);
   if(session===s)retry?.();
  }
 }
 function fail(s,error){
  if(s!==session)return;
  s.failed=true;hide(s);s.rig?.dispose();s.rig=null;
  if(error)console.warn('记忆大厅未启用，保留普通剧情。',error.message);
 }
 function volume(){
  if(session)for(const {audio} of session.voices)if(audio){audio.muted=mute;audio.volume=theatre.cfg.se/100}
 }
 function releaseVoice(s,voice){
  if(!s.voices.delete(voice))return;
  if(voice.audio){
   const a=voice.audio;
   a.onended=a.onerror=null;a.pause();a.removeAttribute('src');a.load();
  }
  if(voice.url)URL.revokeObjectURL(voice.url);
 }
 function voicesBusy(s){
  for(const voice of s.voices){
   // A broken local file or a denied playback request must not stall auto mode.
   if(s.elapsed-voice.started>Math.max(10000,(voice.audio?.duration||0)*1000+2500)){
    releaseVoice(s,voice);continue;
   }
   if(!mute&&theatre.cfg.se)return true;
  }
  return false;
 }
 function dispatch(s){
  const key=s.voiceKey=s.waiting.shift();
  if(s.eventCaptions){
   const caption=s.item.descriptor.subtitles?.[key];
   if(caption){
    $('speaker').textContent='';$('dialogue').hidden=false;
    theatre.type($('words'),caption);
    // Keep a readable minimum when an overlapping localized recording ends late.
    if(s.clock)s.clock.left=Math.max(s.clock.left,Math.min(5000,950+caption.length*95));
   }
  }
  speak(s,key);
 }
 async function speak(s,key){
  if(!key||s.skip||s.existingVoice||!s.mark||s!==session||mute||!theatre.cfg.se)return;
  const row=s.item.descriptor.voices?.[key];if(!row)return;
  const ticket=s.voiceTicket,voice={started:s.elapsed};
  s.voices.add(voice);
  for(const path of new Set([row[MemoryViewer.language()],row.ja,row.zh,row.ko].filter(Boolean))){
   try{
    const buf=await s.item.read(path);
    if(ticket!==s.voiceTicket||session!==s||!s.voices.has(voice))return;
    voice.url=URL.createObjectURL(new Blob([buf],{type:/\.ogg$/i.test(path)?'audio/ogg':'audio/mpeg'}));
    const a=voice.audio=new Audio(voice.url);volume();
    a.onended=()=>releaseVoice(s,voice);
    if(!document.hidden&&!theatre.settings.open)await a.play();
    a.onerror=()=>releaseVoice(s,voice);
    return;
   }catch{
    if(ticket!==s.voiceTicket||session!==s||!s.voices.has(voice))return;
    if(voice.audio?.paused&&(document.hidden||theatre.settings.open))return;
    if(voice.url){URL.revokeObjectURL(voice.url);voice.url=null}
   }
  }
  releaseVoice(s,voice);
 }
 async function load(s){
  const item=await s.source;
  if(session!==s)return;
  if(!item){fail(s);return}
  s.item=item;
  const song=s.data.music,theme=item.descriptor.music?.path;
  if(song&&theme&&!sources.has('music/'+song+'.ogg')&&
     Number(theme.match(/(?:^|\/)(?:Theme_)?(\d+)\.(?:mp3|ogg)$/i)?.[1])===song){
   try{
    const bytes=await item.read(theme);
    if(session!==s)return;
    s.bgm=URL.createObjectURL(new Blob([bytes],{type:/\.mp3$/i.test(theme)?'audio/mpeg':'audio/ogg'}));
   }catch{/* Music is optional. */}
  }
  const runtime=await MemoryViewer.loadRuntime();
  if(session!==s)return;
  const rig=await runtime.load(item.descriptor,item.read,{gpu:true,alive:()=>session===s});
  if(session!==s){rig.dispose();return}
  s.rig=rig;
  const clips=s.clips=MemorialControl.clips(rig,item.cnPages||item.descriptor.cnPages);
  s.idle=clips.pick('Idle_01')||item.descriptor.animations?.idle||rig.animations.find(n=>/^idle/i.test(n));
  resolveRepairs(s,clip=>{
   const [name]=clips.pair(clip.replace(/_M$/i,''));
   return speechEvents(rig.animationInfo[name||clip]?.events||[],MemorialControl.eventKey);
  },item.descriptor.subtitles);
  if(s.idle)rig.play(0,s.idle,true,0);
  rig.onEvent(e=>{
   if(!s.mark||s.skip||e.track!==s.track||e.animation!==s.current)return;
   const key=MemorialControl.eventKey(e),stamp=key+'@'+e.time;
   if(!key||s.seen.has(stamp))return;
   s.seen.add(stamp);
   // Sound effects may layer with a recording. Dialogue itself uses one
   // channel and moves its event captions with the recording.
   if(/_sfx$/i.test(key)){speak(s,key);return}
   s.waiting.push(key);
   if(!voicesBusy(s))dispatch(s);
  });
  rig.onComplete(e=>{if(e.track===s.track&&e.animation===s.current)s.block=false});
 }
 function follows(mark,next){
  return mark===next||mark?.clip===next?.clip&&(next?.carry||mark?.clip==='Idle_01');
 }
 function activate(s,row,upcoming){
  const mark=s.mark;
  if(!mark||session!==s||!s.rig)return;
  const {rig,clips}=s;
  s.pending=false;
  const requested=mark.clip.replace(/_CN$/i,'');
  const base=requested.replace(/_[MA]$/i,'');
  const [m,a]=clips.pair(base);
  const main=m||clips.pick(requested)||clips.pick(base);
  if(!s.idle&&!main){fail(s,Error('未找到匹配动作'));return}
  halt(s);s.active=mark;s.block=false;s.current=main;s.track=1;s.seen=new Set();
  s.elapsed=s.skip?s.starts.get(row)||0:0;
  const intro=mark===s.opening&&main===s.idle&&clips.pick('Start_Idle_01');
  if(s.intro&&!intro&&s.idle)rig.play(0,s.idle,true,s.skip?0:.15);
  s.intro=!!intro;
  if(intro){
   s.current=intro;s.track=0;
   rig.play(0,intro,false,0);rig.queue(0,s.idle,true,0,.12);
   rig.clear(1,0);rig.clear(2,0);
  }else if(main&&main!==s.idle){
   const duration=rig.animationInfo[main]?.duration||0;
   s.block=duration>0&&!s.skip;
   rig.play(1,main,false,s.skip?0:.15);
   if(a)rig.play(2,a,false,s.skip?0:.15);else rig.clear(2);
   if(mark.voice&&!rig.animationInfo[main]?.events?.some(e=>MemorialControl.eventKey(e)))speak(s,String(mark.voice).toLowerCase());
  }else{rig.clear(1);rig.clear(2)}
  const events=speechEvents(rig.animationInfo[s.current]?.events||[],MemorialControl.eventKey);
  s.finalEvent=events.at(-1)?.ms||0;
  const shot=[row];
  for(const following of upcoming){
   if(following[0]==='q'||!follows(mark,s.marks.get(following)))break;
   shot.push(following);
  }
  s.anchors=speechAnchors(shot,s.beats,events);
  if(canvas.hidden)resize(s);
  paint(s,s.elapsed/1000);
  canvas.hidden=false;stage.classList.add('bond-live');
  s.frame=requestAnimationFrame(t=>frame(s,t));
 }
 function show(row,skip,next,retry,advance){
  const s=session;if(!s||s.failed)return;
  s.clock=null;s.retry=null;s.redraw=retry;
  const mark=s.marks.get(row);
  if(!s.loading&&(mark||next.some(r=>s.marks.has(r)))){
   s.loading=load(s).catch(e=>fail(s,e)).then(()=>{
    if(session===s&&s.retry){const redraw=s.retry;s.retry=null;redraw()}
   });
  }
  if(!mark){if(s.mark)hide(s);return}
  if(!s.rig){s.mark=mark;s.pending=true;s.retry=retry;return {pending:true}}
  if(s.repairs.length)next=next.filter(r=>!s.omitted.has(r));
  const changed=skip||!follows(s.mark,mark)||canvas.hidden;
  s.mark=mark;s.skip=skip;
  const beat=s.beats.get(row);
  s.eventCaptions=!!(s.data.silent||beat?.events||beat?.virtual&&mark===s.opening&&
    !follows(mark,s.marks.get(next[0])));
  const voice=row[7]?.voice;
  s.existingVoice=!!voice&&!!(media('voices/'+voice)||media('se/'+voice));
  if(changed)try{activate(s,row,next)}catch(e){fail(s,e);return}
  if(s.failed)return;
  if(!skip)s.starts.set(row,s.elapsed);
  // A zero wait makes sense only when the next caption keeps this line on screen.
  if(!skip&&row[0]!=='q'&&(beat?.ms>0||beat?.ms===0&&s.beats.get(next[0])?.join)){
   const boundary=next[0]?.[0]==='q'||!follows(mark,s.marks.get(next[0]));
   const at=boundary&&s.finalEvent?s.finalEvent+(s.eventCaptions?1400:260):s.anchors.get(row)||0;
   s.clock={left:beat.ms,at,boundary,advance,musicDelay:beat.musicDelay};
  }
  const live=row.slice();
  if(s.data.music!=null)live[5]=s.clock?.musicDelay?0:s.data.music;
  const fx=row[7]||{};
  live[7]={...fx,slots:[],se:fx.se?.filter(([name])=>!name.startsWith('SFX_Emoticon_'))};
  return {row:live,join:beat?.join};
 }
 function sync(){
  const s=session;
  if(!s?.mark||!s.rig||canvas.hidden)return;
  cancelAnimationFrame(s.frame);s.last=0;volume();
  if(document.hidden||theatre.settings.open){for(const v of s.voices)v.audio?.pause();return}
  for(const v of s.voices)if(v.audio&&!v.audio.ended)v.audio.play().catch(()=>releaseVoice(s,v));
  s.frame=requestAnimationFrame(t=>frame(s,t));
 }
 addEventListener('resize',()=>{if(session?.rig&&!canvas.hidden){resize(session);paint(session,0)}});
 document.addEventListener('visibilitychange',sync);
 window.BondStage=Object.freeze({info,prepare,copy,show,stop,sync,volume,
  sequence(rows){return session?.original===rows?session.projected:rows},
  music(id){return session?.mark&&id===session.data.music?session.bgm:null},
  omit(row){return !!(session&&(session.failed?session.beats.get(row)?.virtual:session.omitted.has(row)))},
  timed(){return !!session?.clock||!!session?.pending},
  busy(){const s=session;return !!(s?.mark&&(s.pending||s.block||s.waiting.length||voicesBusy(s)))},
  status(){const s=session;return s&&{model:s.data.key,renderer:s.rig?.renderer,clip:s.mark?.clip,active:!canvas.hidden,pending:!!s.pending,failed:s.failed,
   action:s.current,elapsed:s.elapsed,voiceKey:s.voiceKey,queued:s.waiting.length,
   voicePlaying:[...s.voices].some(v=>v.audio&&!v.audio.paused&&!v.audio.ended)}}
 });
})();
