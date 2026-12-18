'use strict';
const $=id=>document.getElementById(id);
const icon=id=>'<svg aria-hidden="true"><use href="#'+id+'"/></svg>';
const node=(tag,cls='',text='')=>{
 const n=document.createElement(tag);n.className=cls;n.textContent=text;return n;
};
function button(label,fn,cls=''){
 const b=node('button',cls,label);b.onclick=fn;return b;
}
function image(path,cls=''){
 const n=node('img',cls);n.alt='';n.loading='lazy';n.decoding='async';const src=media(path);if(src)n.src=src;return n;
}
const low=!!window.storyLowMemory||!!window.StoryDevice?.lowMemory()||(navigator.hardwareConcurrency||4)<=4||(navigator.deviceMemory||4)<=2;
document.body.classList.toggle('low',low);
let view='home',cat=0,vol=null,episode=null,filter='',returnFocus,token=0,scroll=0;
const list=$('list'),sub=$('sub'),notice=$('notice');
function change(to){
 view=to;
 theatre.setLobby(to==='home');
 $('shelf').hidden=to!=='shelf';
 const inTalk=cat===1&&!!library[1]?.length;
 $('home').hidden=to!=='home'||inTalk;
 $('mt').hidden=!inTalk||to==='stage'||to==='shelf';
 $('chat').hidden=to!=='chat';
 $('stage').hidden=to!=='stage';
 $('mtProfile').hidden=to==='chat';
 if(inTalk)window.talk?.sync(to);
}
function error(msg){
 notice.replaceChildren(node('p','',msg),button('返回选集',leave,'choice'));
 notice.hidden=false;
}
$('homeBack').onclick=()=>mainMap.active()?mainMap.back():browse(cat,true);
$('homeFull').onclick=()=>$('screen').click();
const tabs=['主线剧情','好感剧情','活动剧情','二创剧情'].map((label,i)=>{
 const b=button('',()=>browse(i));b.innerHTML=icon(['book','bond-icon','event-icon','pen'][i])+'<span>'+label+'</span>';
 $('tabs').append(b);return b;
});
// This opens a separate viewer. Preserve the current book, chapter and scroll position.
const memoryTab=button('',()=>MemoryViewer.open());
memoryTab.id='openMemory';memoryTab.setAttribute('aria-haspopup','dialog');memoryTab.setAttribute('aria-controls','memory');
memoryTab.innerHTML=icon('memory-icon')+'<span>记忆大厅</span>';$('tabs').append(memoryTab);
const library=window.library;
// Event covers use the same local resource as their tile. Main story
// illustrations and chapter navigation are shared with main-map.js.
function showCover(v=null){
 const host=$('home'),hero=$('hero'),paths=[];
 if(v?.art&&cat===2)paths.push('ui/'+v.art+'.webp');
 const fallback=currentPack?.meta?.hero||'bg/bg_cs_arona2_01.jpg';
 const choices=[...new Set(paths.filter(p=>p!==fallback)),fallback];
 function next(){
  let key='',url='';
  while(choices.length&&!url){key=choices.shift();url=media(key)}
  const detail=!!url&&key!==fallback;
  host.classList.toggle('has-cover',detail);
  host.classList.toggle('noArt',!url||(!detail&&!$('brand').hasAttribute('src')));
  hero.onerror=url?next:null;
  if(url){if(hero.getAttribute('src')!==url)hero.src=url;hero.dataset.asset=key}
  else{hero.removeAttribute('src');delete hero.dataset.asset}
 }
 next();
}
async function browse(id,restore=false){
 const turn=++token,previous=cat;cat=id;vol=null;selection=null;
 change('home');
 tabs.forEach((b,i)=>{
  b.hidden=false;
  b.setAttribute('aria-pressed',String(id===i));
  if(id===i)b.setAttribute('aria-current','page');else b.removeAttribute('aria-current');
 });
 $('category').textContent=tabs[id].textContent;
 $('homeBack').hidden=true;$('home').dataset.category=id;
 $('home').classList.remove('detail');showCover();
 mainMap.sync(id);
 sub.hidden=true;list.replaceChildren();sub.replaceChildren();
 if(!restore){filter='';scroll=0}
 notice.hidden=true;
 if(turn!==token)return;
 const independent=[...packs.values()].filter(p=>p.meta.episodes&&p.meta.kind===(id===3?'fan':'official')&&(id===0||id===3));
 const empty=!library[id]?.length&&!independent.length;
 $('home').classList.toggle('empty',empty);
 if(empty){
  $('mainSwitch').hidden=true;$('mainMap').hidden=true;$('home').classList.remove('mapped');
  list.append(node('p','emptyLabel','空'));return;
 }
 if(id===1){window.talk.open(previous);return}
 if(mainMap.active()){mainMap.open();return}
 if(library[id]?.length)renderVolumes();
 for(const p of independent){
  const b=button('',()=>openBook(p),'tile episode independent');
  const info=node('div','info');
  info.append(node('small','',(p.file.name.split('.').pop()||'').toUpperCase()+'  ·  '+p.meta.episodes.length+' 话'),node('b','',p.meta.title));
  b.append(info);b.insertAdjacentHTML('beforeend','<span class="go">'+icon('play')+'</span>');list.append(castPreview.story(b,p));
 }
 list.scrollTop=scroll;
}
function renderVolumes(){
 const f=document.createDocumentFragment();
 for(const v of library[cat]){
  const single=v.items.length===1;
  const b=button('',()=>{
   scroll=list.scrollTop;
   if(single){vol=v;play(v.items[0],b)}else detail(v);
  },'tile '+(cat===2?'event ba-card':'volume ba-card')+(single?' single':''));
  b.dataset.key=v.key;
  const p=node('div','pic');p.append(image('ui/'+v.art+(cat===2?'.webp':'.jpg')));
  if(v.logo)p.append(image('ui/'+v.logo+'.webp','event-logo'));
  b.append(p);
  const info=node('div','info');
  info.append(node('small','',cat===2?'EVENT  '+v.key:v.key==='0'?'PROLOGUE':v.key.startsWith('II')?'第2部  ·  '+v.key.slice(5):'Vol. '+v.key));
  info.append(node('b','',v.name));b.append(info);
  if(!single)b.append(node('span','total',v.items.length+' 话'));
  b.insertAdjacentHTML('beforeend','<span class="go">'+icon(single?'play':'arrow')+'</span>');f.append(castPreview.row(b,v.name,v.items));
 }
 list.replaceChildren(f);if(!list.childElementCount)list.append(node('p','','没有找到这位学生'));
 list.scrollTop=0;
}
function detail(v,index=0){
 vol=v;$('home').classList.add('detail');if(cat===2)showCover(v);sub.hidden=false;
 $('homeBack').hidden=false;
 sub.replaceChildren(node('span','',v.name),castPreview.trigger(v.name,v.items));
 const f=document.createDocumentFragment();let chapter='';
 for(const ep of v.items){
  const [id,tag,title,section]=ep;
  if(section&&section!==chapter){
   chapter=section;
   const head=node('div','chapter',section);
   head.append(castPreview.trigger(section,v.items.filter(item=>item[3]===section)));f.append(head);
  }
  const b=button('',()=>play(ep,b),'tile episode');b.dataset.id=id;
  const info=node('div','info');info.append(node('small','',tag),node('b','',title===tag?(section||v.name):title));b.append(info);
  b.insertAdjacentHTML('beforeend','<span class="go">'+icon('play')+'</span>');f.append(castPreview.row(b,tag+' · '+title,[ep]));
 }
 list.replaceChildren(f);list.scrollTop=0;
 if(cat===0&&v.items.length)mainMap.listChapter(v,index);
}
const options=$('options');
let lines=[],pos=0,auto=false,timer,chatTimer,advanceChat=null,chatData=null,chatNext=0,inEvent=false;
let steps=[],lastSpeaker='',mute=false,choiceTimer=null;
function stop(){
 BondStage.stop();
 clearTimeout(timer);clearTimeout(chatTimer);clearTimeout(choiceTimer);choiceTimer=null;
 advanceChat=null;setAuto(false);theatre.reset();options.replaceChildren();
}
function leave(){
 token++;stop();notice.hidden=true;
 if(customStory){const p=selection;customStory=false;lines=[];steps=[];home(cat);if(p?.meta.episodes.length>1)chapters(p);return}
 change('home');chatData=null;lines=[];steps=[];
 $('messages').replaceChildren();$('reply').replaceChildren();
 if(mainMap.active())mainMap.restore(episode);
 else returnFocus?.focus({preventScroll:true});
}
let storyResult,chatResult;
async function play(ep,b){
 const turn=++token;returnFocus=b;episode=ep;stop();storyResult=chatResult=chatData=null;
 $('messages').replaceChildren();$('reply').replaceChildren();notice.hidden=true;
 const chat=cat===1&&ep[4];
 const delay=setTimeout(()=>{if(turn===token){notice.textContent='正在读取…';notice.hidden=false}},240);
 try{
  const data=await Promise.all([currentPack.json('story/'+ep[0]+'.json'),chat?currentPack.json('momo/'+vol.key+'.json'):null]);
  if(turn!==token)return;
  [storyResult,chatResult]=data;
  if(!storyResult?.length)throw Error();
  const source=storyResult;
  storyResult=StoryRows.prepare(source,ep[0]);
  FallFixes.prepare(source,storyResult,ep[0],theatre.fallMs);
  if(cat===1&&!customStory)BondStage.prepare(vol,ep,storyResult,source);
  notice.hidden=true;
  if(chat&&chatResult?.groups[chat[0]])startChat(chat[0]);else begin();
 }catch{if(turn===token)error('未能读取「'+ep[2]+'」，请检查播放器文件。')}
 finally{clearTimeout(delay)}
}
function standing(slots){
 return slots?.filter(s=>!theatre.fallDirection(s[6]));
}
function paginate(rows){
 const limit=innerWidth<=540||innerHeight<490?54:94;
 return rows.flatMap(row=>{
  if(row[0]==='merged')return [];
  if(row[0]==='q'){
   const split=[[row[0],row[1].map(([q,ans,def])=>[q,typeof ans==='function'?ans:paginate(ans),def]),...row.slice(2)]];
   BondStage.copy(row,split);return split;
  }
  if(row[1].length<=limit||/\[(?:ruby=|size=|[0-9a-f]{6})/i.test(row[1]))return [row];
  const parts=[];let rest=row[1];
  while(rest.length>limit){
   let n=limit;
   while(n>limit/2&&!/[。，、！？；…]/.test(rest[n-1]))n--;
   if(n<=limit/2)n=limit;
   parts.push([row[0],rest.slice(0,n),...row.slice(2)]);rest=rest.slice(n);
  }
  parts.push([row[0],rest,...row.slice(2)]);
  for(const part of parts.slice(1))part[7]={...Direction.inherit(row[7]||{}),slots:standing(row[7]?.slots)?.map(s=>[...s.slice(0,5),'','','',s[8]]),near:row[7]?.near};
  BondStage.copy(row,parts);return parts;
 });
}
function begin(){
 inEvent=!!chatData;change('stage');lines=paginate(FallFixes.expand(BondStage.sequence(storyResult)));steps=[];pos=0;show();
}
function setAuto(on){
 auto=on;clearTimeout(timer);$('auto').setAttribute('aria-pressed',on);
 $('auto').textContent=on?'暂停':'自动';if(on)schedule();
}
function automaticFx(r){
 const fx=r[7]||{};
 return r[0]==='fx'&&!fx.touch&&(fx.wait!=null||!fx.screens?.length&&!fx.popup);
}
function schedule(){
 clearTimeout(timer);
 if(view!=='stage'||document.hidden||theatre.settings.open||pos>=lines.length||BondStage.timed())return;
 const r=lines[pos],fx=r[7]||{};
 if(automaticFx(r)){
  const falls=Object.values(fx.exit||{}).some(theatre.fallDirection)||fx.slots?.some(s=>theatre.fallDirection(s[6]));
  timer=setTimeout(next,fx.wait??Math.max(falls?theatre.fallMs:0,fx.zoom?.[3]||0,fx.shake?380:0,fx.t?.[1]||0,80));return;
 }
 if(!auto)return;
 if(r[0]==='q'){
  const i=r[1].findIndex(o=>o[2]);
  if(i>=0)timer=setTimeout(()=>answer(i),1700);
  return;
 }
 const advance=()=>{
  const voice=theatre.status().voice;
  if(fx.voice&&!voice.paused&&!voice.ended||BondStage.busy()){timer=setTimeout(advance,140);return}
  next();
 };
 timer=setTimeout(advance,Math.max(fx.wait||0,r[0]==='p'?1500:Math.min(18000,Math.max(2100,1050+r[1].length*145))));
}
function next(){
 if(view!=='stage'||pos>=lines.length||lines[pos][0]==='q')return;
 if(theatre.finishText()){schedule();return}
 steps.push([pos,0]);pos++;show();
}
function undo(){
 if(choiceTimer!==null){clearTimeout(choiceTimer);choiceTimer=null;show(true);return}
 if(!steps.length)return;setAuto(false);
 do{
  const [idx,inserted]=steps.pop();
  if(inserted)lines.splice(idx+1,inserted);
  pos=idx;
 }while(steps.length&&automaticFx(lines[pos]));
 show(true);
}
function answer(i){
 const r=lines[pos];if(!r||r[0]!=='q'||choiceTimer!==null)return;
 clearTimeout(timer);
 const [text,branch]=r[1][i];
 const after=typeof branch==='function'?paginate(branch()):branch;
 choiceTimer=theatre.choose(options,i,()=>{
  choiceTimer=null;
  // In official volumes the selection itself is the teacher's line.
  let inserted=0;
  if(customStory){
   const keep=standing(r[7]?.slots)?.map(s=>[...s.slice(0,5),'','','',0]);
   const reply=['d',text,currentPack.meta.reader||'我',r[3],'',r[5],'',{...Direction.inherit(r[7]||{}),slots:keep}];
   lines.splice(pos+1,0,reply);inserted++;
  }
  for(let j=0;j<after.length;j+=2048)lines.splice(pos+1+inserted+j,0,...after.slice(j,j+2048));
  steps.push([pos,after.length+inserted]);pos++;show();
 })??null;
}
function show(skip=false){
 clearTimeout(timer);theatre.finishText();options.hidden=true;options.replaceChildren();
 while(pos<lines.length&&BondStage.omit(lines[pos]))pos++;
 $('undo').disabled=!steps.length;$('auto').disabled=pos>=lines.length;
 $('progress').style.transform='scaleX('+Math.min(1,(pos+1)/lines.length)+')';
 for(const id of ['dialogue','place','caption'])$(id).hidden=true;
 if(pos>=lines.length){
  BondStage.stop();
  setAuto(false);
  if(inEvent){theatre.reset();inEvent=false;change('chat');chatGroup(chatNext);return}
  theatre.end();
  if(!customStory&&cat===0)mainMap.complete(episode);
  options.hidden=false;options.append(node('strong','','「'+episode[2]+'」 完'));
  endActions(options);return;
 }
 const r=lines[pos],[kind,text,who,art,person,song,em,fx]=r;
 const upcoming=lines.slice(pos+1,pos+6);
 const live=BondStage.show(r,skip,cat===1?lines.slice(pos+1,pos+14):upcoming,()=>show(skip),()=>{theatre.finishText();next()});
 if(live?.pending)return;
 if(BondStage.omit(r)){show(skip);return}
 theatre.show(live?.row||r,skip,upcoming);
 if(kind==='q'){
  options.hidden=false;
  text.forEach(([label,,def],i)=>{
   const b=button('',()=>answer(i),def?'choice recommended':'choice');if(!Direction.rich(b,label))b.textContent=label;b.style.setProperty('--delay',Math.min(5,i)*42+'ms');options.append(b);
  });
  options.scrollTop=0;
 }else if(kind==='fx'){
  // Command-only frame, no empty speech panel.
 }else if(kind==='p'){
  $('place').textContent=text;$('place').hidden=false;
 }else if(kind==='s'){
  theatre.type($('caption'),text,fx?.text,skip);
 }else{
  $('dialogue').hidden=false;$('speaker').textContent=who;
  theatre.type($('words'),text||('（'+em+'）'),fx?.text,skip);
 }
 if(live?.join&&typeof lines[pos-1]?.[1]==='string'&&kind!=='q'&&kind!=='fx'){
  const prior=node('span','bond-prior',lines[pos-1][1]);
  (kind==='s'?$('caption'):$('words')).prepend(prior);
 }
 schedule();
}
theatre.onSettings(()=>{clearTimeout(timer);queueMicrotask(BondStage.sync)},()=>{BondStage.sync();schedule()});
function endActions(box){
 if(customStory){customEnd(box);return}
 const next=vol.items[vol.items.indexOf(episode)+1];
 if(next)box.append(button('下一话　'+next[2],()=>play(next,document.querySelector('[data-id="'+next[0]+'"]')),'choice primary'));
 box.append(button('返回选集',leave,'choice'));
}
const feed=$('feed'),messages=$('messages'),reply=$('reply');
function startChat(start){
 change('chat');chatData=chatResult;chatNext=0;lastSpeaker='';
 $('contact').replaceChildren(node('span','',vol.short),node('small','',episode[1]+'　'+episode[2]));
 chatGroup(start,true);
}
function bubble(you,text){
 const grouped=!you&&lastSpeaker==='student',row=node('div',you?'you':grouped?'grouped':'');
 const box=node('div','bubble');
 if(!you&&!grouped){row.append(image('momo/'+vol.key+'.webp','avatar'));box.append(node('b','',vol.short))}
 if(/^@mo_/.test(text)){
  const im=image('momo/'+text.slice(1)+'.webp');im.onload=()=>feed.scrollTop=feed.scrollHeight;box.append(im);
 }
 else box.append(node('p','',text));
 row.append(box);messages.append(row);lastSpeaker=you?'teacher':'student';feed.scrollTop=feed.scrollHeight;
}
function panel(title,cls=''){
 const box=node('div',cls);box.append(node('b','',title));reply.replaceChildren(box);
 requestAnimationFrame(()=>feed.scrollTop=feed.scrollHeight);return box;
}
function bond(next){
 chatNext=next;
 const box=panel('羁绊剧情','bond');
 box.append(button('前往  「'+episode[2]+'」',()=>{reply.replaceChildren();messages.append(node('div','chapter','♡　'+episode[2]));lastSpeaker='';begin()}));
}
function waitMessage(cb,ms){
 clearTimeout(chatTimer);advanceChat=()=>{clearTimeout(chatTimer);advanceChat=null;cb()};
 chatTimer=setTimeout(advanceChat,ms);
}
function chatGroup(id,initial=false){
 clearTimeout(chatTimer);advanceChat=null;reply.replaceChildren();
 const g=chatData.groups[id];
 if(!g||(!initial&&chatData.starts.includes(id))){
  const box=panel('对话结束');endActions(box);return
 }
 function route(n,sc){
  if(sc===episode[4][1])bond(n);
  else waitMessage(()=>chatGroup(n),480);
 }
 if(g[0][0]){
  const box=panel('回复');
  g.forEach(([,text,n,sc])=>box.append(button(text,()=>{
   reply.replaceChildren();bubble(true,text);route(n,sc||g.find(a=>a[3])?.[3]);
  })));return;
 }
 function emit(i){
  const [,text,n,sc]=g[i];
  if(text)bubble(false,text);
  if(sc===episode[4][1]){bond(n);return}
  if(i+1<g.length)waitMessage(()=>emit(i+1),Math.min(1450,520+text.length*34));
  else route(n,sc);
 }
 emit(0);
}
$('feed').onclick=e=>{if(!e.composedPath().includes(reply))advanceChat?.()};
$('scene').onclick=next;
$('undo').onclick=undo;$('undo').innerHTML=icon('prev');
$('leave').onclick=$('chatBack').onclick=leave;
$('leave').innerHTML=$('chatBack').innerHTML=icon('back');
$('auto').onclick=()=>setAuto(!auto);
$('volume').innerHTML=icon('sound');
$('volume').onclick=()=>{
 mute=!mute;theatre.muted(mute);$('volume').innerHTML=icon(mute?'mute':'sound');
 $('volume').title=mute?'开启声音 (M)':'静音 (M)';$('volume').setAttribute('aria-label',$('volume').title);

};
$('screen').innerHTML=icon('full');
$('screen').onclick=()=>{(document.fullscreenElement?document.exitFullscreen():document.documentElement.requestFullscreen()).catch(()=>{})};
document.addEventListener('visibilitychange',()=>{
 if(document.hidden){clearTimeout(timer);clearTimeout(chatTimer)}
 else if(view==='stage'){schedule()}
 else if(view==='chat'&&advanceChat)chatTimer=setTimeout(advanceChat,500);
});
document.addEventListener('keydown',e=>{
 if(theatre.settings.open||castPreview.dialog.open||$('memory').open||view==='shelf')return;
 if(cat===1&&library[1]?.length&&view!=='stage'&&window.talk.handleKey(e))return;
 if(e.key==='Escape'){
  if(view!=='home'||!notice.hidden)leave();else if(selection)browse(cat,true);else if(mainMap.active())mainMap.back();else if(vol)browse(cat,true);else if(cat)browse(0);
  return
 }
 if(e.ctrlKey||e.altKey||e.metaKey||e.repeat)return;
 if(view==='home'){
  if(e.key.toLowerCase()==='m'&&!e.target.closest('input,textarea,[contenteditable]'))$('volume').click();
  return;
 }
 const k=e.key.toLowerCase();
 if((k===' '||k==='enter')&&e.target.tagName==='BUTTON'&&e.target.matches(':focus-visible')&&e.target.offsetParent)return;
 if(view==='chat'){
  if(k===' '||k==='enter'||k==='arrowright'){e.preventDefault();advanceChat?.()}
  else if(/^[1-9]$/.test(k))reply.querySelectorAll('button')[+k-1]?.click();
  return
 }
 if([' ','enter','arrowright'].includes(k)){e.preventDefault();next()}
 if(k==='arrowleft')undo();
 if(k==='a'||k==='m'||k==='f')$(({a:'auto',m:'volume',f:'screen'})[k]).click();
 if(/^[1-9]$/.test(k))options.querySelectorAll('button')[+k-1]?.click();
});
let mainMap=createMainMap();
