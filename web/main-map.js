'use strict';
// The catalogue remains the only source of episode IDs, ordering and titles.
// The first picture in each line is the volume cover, followed by chapter art and introductions.
function createMainMap(){
 const art=window.chapterArt||{};
 const host=$('home'),mode=$('mainSwitch'),track=$('volumes'),rows=$('mainEpisodes');
 const prev=$('chapterPrev'),next=$('chapterNext'),left=$('mapLeft'),right=$('mapRight');
 const still=()=>low||matchMedia('(prefers-reduced-motion:reduce)').matches;
 const vertical=matchMedia('(max-aspect-ratio:11/10), (max-width:720px) and (min-height:531px)');
 const read=(k,def)=>{try{return JSON.parse(localStorage.getItem('sl.main.'+k))??def}catch{return def}};
 const save=(k,v)=>{try{localStorage.setItem('sl.main.'+k,JSON.stringify(v))}catch{}};
 let listLayout=false,heads=[],renderFrame=0;
 let enabled=read('map',false)===true,part=0,current=null,page=0,sections=[],last=null;
 const seen=read('read',[]),done=new Set(Array.isArray(seen)?seen:[]);
 const positions=[0,0],pages=new Map();
 const active=()=>cat===0&&enabled&&!!library[0]?.length&&!hasExtraMain();
 const half=v=>Number(v.key.startsWith('II'));
 const label=v=>v.key.endsWith('序章')||v.key==='0'?'序章':v.key==='Final'?'最终篇':v.key.toUpperCase().endsWith('EX')?'EX':'Vol.'+v.key.split(' · ').pop();
 function sync(id){
  cancelAnimationFrame(renderFrame);renderFrame=0;heads=[];listLayout=false;
  host.classList.remove('list-chapter');
  list.style.removeProperty('--chapter-tail');
  mode.hidden=id!==0||!library[0]?.length||hasExtraMain();
  mode.lastElementChild.textContent=enabled?'简约列表':'主线地图';
  mode.title='切换到'+mode.lastElementChild.textContent;
  const on=id===0&&enabled&&!mode.hidden;
  host.classList.toggle('mapped',on);
  host.classList.remove('in-chapter');
  $('mainMap').hidden=!on;
  $('homeBack').setAttribute('aria-label',on?'返回主线地图':'返回分类');
  current=null;
  if(!on){last=null;track.replaceChildren();rows.replaceChildren();$('chapterArt').replaceChildren()}
 }
 mode.onclick=()=>{
  const v=vol,selected=page;
  enabled=!enabled;save('map',enabled);
  if(v)part=half(v);
  browse(0);
  if(!v||v.key==='0')return;
  if(enabled){
   last=v.key.endsWith('序章')?$('prelude'):[...track.children].find(b=>b.dataset.key===v.key);
   last?.scrollIntoView({block:'nearest',inline:'nearest'});
   update();select(v);
  }
  else detail(v,selected);
 };
 const picture=(name,fallback,other='')=>{
  const im=node('img');im.draggable=false;im.alt='';im.decoding='async';
  const paths=[...new Set([name&&'bg/bg_'+name+'.jpg',other&&'bg/bg_'+other+'.jpg',
    fallback&&'bg/'+fallback+'.jpg',fallback&&'ui/'+fallback+'.jpg'].filter(Boolean))];
  function next(){
   let key='',src='';
   while(paths.length&&!src){key=paths.shift();src=media(key)}
   if(!src){im.onerror=null;im.removeAttribute('src');im.hidden=true;return}
   im.onerror=next;im.dataset.asset=key;im.src=src;
  }
  next();return im;
 };
 function update(){
  if(!track.clientWidth)return;
  left.disabled=track.scrollLeft<2;
  right.disabled=track.scrollLeft+track.clientWidth>=track.scrollWidth-2;
  positions[part]=vertical.matches?track.scrollTop:track.scrollLeft;
 }
 function position(){
  if(vertical.matches)track.scrollTop=positions[part];
  else track.scrollLeft=positions[part];
  update();
 }
 vertical.onchange=()=>{positions.fill(0);position()};
 function shift(dir){
  const step=track.children[1]?.offsetLeft-track.children[0]?.offsetLeft;
  track.scrollBy({left:dir*(step||track.clientWidth*.6)*2,behavior:still()?'instant':'smooth'});
 }
 for(const b of [prev,next,left,right])b.innerHTML=icon('arrow');
 left.onclick=()=>shift(-1);right.onclick=()=>shift(1);
 track.onscroll=update;
 new ResizeObserver(()=>{if(track.clientWidth)update()}).observe(track);
 track.onwheel=e=>{
  if(vertical.matches||e.ctrlKey||Math.abs(e.deltaX)>=Math.abs(e.deltaY))return;
  e.preventDefault();track.scrollLeft+=e.deltaY*(e.deltaMode?32:1);
 };
 track.onkeydown=e=>{
  if(e.key==='ArrowLeft'||e.key==='ArrowRight'){e.preventDefault();shift(e.key==='ArrowLeft'?-1:1)}
 };
 let drag=null;
 track.onpointerdown=e=>{
  if(!vertical.matches&&e.pointerType==='mouse'&&e.button===0)drag={x:e.clientX,start:track.scrollLeft};
 };
 track.onpointermove=e=>{
  if(!drag||!(e.buttons&1))return;
  if(!drag.moved&&Math.abs(e.clientX-drag.x)>6){drag.moved=true;track.setPointerCapture(e.pointerId)}
  if(drag.moved)track.scrollLeft=drag.start+drag.x-e.clientX;
 };
 track.onpointerup=track.onpointercancel=()=>{drag=null};
 function open(){
  if(!library[0].some(v=>half(v)===part))part=1-part;
  const vs=library[0].filter(v=>half(v)===part);
  const intro=vs[0]?.key==='0'||vs[0]?.key.endsWith('序章')?vs.shift():null;
  const pre=$('prelude'),swap=$('part');
  pre.hidden=!intro;swap.hidden=!library[0].some(v=>half(v)!==part);
  pre.innerHTML=icon('book');pre.append(intro?.name||'序章');
  pre.parentElement.querySelector('.cast-trigger')?.remove();
  if(intro)pre.after(castPreview.trigger(intro.name,intro.items));
  pre.onclick=()=>{last=pre;if(part)select(intro);else{vol=intro;play(vol.items[0],pre)}};
  swap.textContent=part?'前往第一部':'前往第二部';swap.insertAdjacentHTML('beforeend',icon('arrow'));
  swap.onclick=()=>{part=1-part;open()};
  const f=document.createDocumentFragment();
  for(const v of vs){
   const card=button('',()=>{last=card;select(v)},'arc');
   card.dataset.key=v.key;
   const pane=node('span','arc-art');pane.append(picture(art[v.key]?.[0]||v.art.slice(3),v.art));
   const title=node('span','arc-title');title.append(node('small','',label(v)),node('b','',v.name));
   card.append(pane,title);f.append(card);
  }
  track.replaceChildren(f);last=null;back();
 }
 function back(){
  ++token;current=vol=null;host.classList.remove('in-chapter');
  $('category').textContent='主线剧情 · 第'+(part?'二':'一')+'部';
  $('atlas').hidden=false;$('chapters').hidden=true;$('homeBack').hidden=true;
  rows.replaceChildren();$('chapterArt').replaceChildren();
  position();
  last?.focus({preventScroll:true});
 }
 function listTop(i){
  if(!heads[i]||!heads[0])return 0;
  return heads[i].offsetTop-heads[0].offsetTop;
 }
 function alignList(i){
  if(!listLayout||!heads.length||!list.clientHeight)return;
  const last=heads.length-1;
  const span=list.lastElementChild.offsetTop+list.lastElementChild.offsetHeight-heads[last].offsetTop;
  list.style.setProperty('--chapter-tail',Math.max(0,list.clientHeight-span)+'px');
  list.scrollTop=listTop(i);
 }
 function followList(){
  renderFrame=0;
  if(!listLayout||!list.clientHeight||!heads.length)return;
  let index=0;
  for(let i=1;i<heads.length;i++){
   if(listTop(i)>list.scrollTop+Math.min(62,list.clientHeight*.2))break;
   index=i;
  }
  if(index!==page)display(index,false);
 }
 list.addEventListener('scroll',()=>{
  if(listLayout&&!renderFrame)renderFrame=requestAnimationFrame(followList);
 },{passive:true});
 let listWidth=0,listHeight=0;
 new ResizeObserver(()=>{
  if(!listLayout||!list.clientHeight)return;
  if(listWidth!==list.clientWidth||listHeight!==list.clientHeight)alignList(page);
  listWidth=list.clientWidth;listHeight=list.clientHeight;
 }).observe(list);
 function listChapter(v,index=0){
  listLayout=true;host.classList.add('list-chapter');
  $('mainMap').hidden=false;
  heads=[...list.querySelectorAll('.chapter')];
  if(!heads.length&&list.firstElementChild)heads=[list.firstElementChild];
  select(v,index);
 }
 function select(v,index){
  current=vol=v;
  sections=[];
  for(const ep of v.items){
   if(sections.at(-1)?.name!==ep[3])sections.push({name:ep[3],items:[]});
   sections.at(-1).items.push(ep);
  }
  $('atlas').hidden=true;$('chapters').hidden=false;$('homeBack').hidden=false;
  host.classList.add('in-chapter');$('category').textContent='主线剧情';
  display(index??pages.get(v.key)??0);
  if(!listLayout)$('homeBack').focus({preventScroll:true});
 }
 function display(index,jump=true){
  if(!sections[index])return;
  if(!listLayout)++token;
  page=index;pages.set(current.key,page);
  const {name,items}=sections[page],data=art[current.key]?.[page+1];
  $('chapterArt').replaceChildren(picture(data?.[0],current.art,art[current.key]?.[0]));
  $('vLabel').textContent=label(current)+'  '+current.name;
  $('cTitle').textContent=name||current.name;
  $('cIntro').textContent=data?.[1]||'';
  prev.disabled=!page;next.disabled=page===sections.length-1;
  prev.parentElement.hidden=sections.length===1;
  $('chapterIndex').replaceChildren(...sections.map((s,i)=>{
   const b=button(String(i+1),()=>{display(i);$('chapterIndex').children[i].focus({preventScroll:true})});
   b.setAttribute('aria-label',s.name);if(i===page)b.setAttribute('aria-current','page');
   return b;
  }));
  if(listLayout){if(jump)alignList(page);return}
  rows.replaceChildren(...items.map(ep=>{
   const [id,tag,title]=ep,b=button('',()=>play(ep,b),'entry');
   b.dataset.id=id;
   const inner=node('span','entry-inner');
   inner.append(node('small','',tag.replace(/^第(.+)话$/,'$1')),node('i','page-icon'),node('b','',title===tag?name:title),node('span','enter','进入'));
   b.append(inner);return castPreview.row(b,tag+' · '+title,[ep]);
  }));
  progress();rows.scrollTop=0;
 }
 function progress(){
  let count=0;
  for(const b of rows.querySelectorAll('.entry')){
   const read=done.has(+b.dataset.id);if(read)count++;
   b.classList.toggle('finished',read);
   b.querySelector('.enter').textContent=read?'回看':'进入';
  }
  $('reading').replaceChildren(node('span','',count===rows.children.length?'本章已读完':'已读 '+count+' / '+rows.children.length+' 话'));
  const section=sections[page];
  $('reading').append(castPreview.trigger(section.name||current.name,section.items));
 }
 prev.onclick=()=>display(page-1);next.onclick=()=>display(page+1);
 function restore(ep){
  if(!current){vol=null;$('prelude').focus({preventScroll:true});return}
  const idx=sections.findIndex(s=>s.items.includes(ep));
  if(idx>=0&&idx!==page)display(idx);
  progress();
  const b=rows.querySelector('[data-id="'+ep?.[0]+'"]');
  b?.focus({preventScroll:true});b?.scrollIntoView({block:'nearest'});
 }
 function complete(ep){
  if(!ep||done.has(ep[0]))return;
  done.add(ep[0]);save('read',[...done]);
 }
 return {active,sync,open,back,restore,complete,listChapter};
}
