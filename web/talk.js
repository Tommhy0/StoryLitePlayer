'use strict';
// Separate reader shell. Keep the same episode IDs, answers and bond-event graph.
window.talk=(()=>{
 const host=$('mt'),names=$('mtNames'),search=$('mtSearch'),episodes=$('mtEpisodes');
 const mobile=matchMedia('(max-width:760px)');
 let origin=0,order=0,selected=null;
 const avatar=v=>image('momo/'+v.key+'.webp');
 function sync(to){
  const chat=to==='chat';
  host.classList.toggle('talking',chat);
  if(chat)host.classList.add('show-detail');
  $('mtPeople').setAttribute('aria-pressed',String(!chat));
  $('mtTalk').setAttribute('aria-pressed',String(chat));
  $('mtTalk').disabled=!selected;
 }
 function directory(){
  if(view==='chat')leave();
  host.classList.remove('show-detail');
  search.focus({preventScroll:true});
 }
 function close(){
  leave();if(origin===1)home(0);else{browse(origin);tabs[1].focus({preventScroll:true})}
 }
 function choose(v,detail=true){
  if(view==='chat'||!notice.hidden)leave();
  ++token;selected=vol=v;
  host.classList.toggle('show-detail',detail);
  sync('home');
  for(const b of names.children)if(b.dataset.key)b.setAttribute('aria-pressed',String(v.key===b.dataset.key));
  const profile=$('mtCard');
  profile.replaceChildren(avatar(v),node('b','',v.name),node('span','',v.group),castPreview.trigger(v.name,v.items,currentPack,v.short));
  const f=document.createDocumentFragment();
  for(const ep of v.items){
   const b=button('',()=>play(ep,b),'episode');
   b.dataset.id=ep[0];b.append(node('small','',ep[1]),node('span','',ep[2]));
   const memory=BondStage.info(v,ep);
   if(memory){
    const badge=node('em','mt-memory','记忆大厅');
    badge.title=memory.silent?'本话使用本地记忆大厅的语音字幕':'剧情中会切入记忆大厅，缺少对应模型时按普通剧情播放';
    b.append(badge);
   }
   b.insertAdjacentHTML('beforeend',icon('message'));f.append(castPreview.row(b,ep[1]+' · '+ep[2],[ep],currentPack,v.short));
  }
  episodes.replaceChildren(f);$('mtProfile').scrollTop=0;
 }
 function render(){
  const term=search.value.trim().toLowerCase(),f=document.createDocumentFragment();
  const rows=library[1].filter(v=>(v.name+v.short+v.group).toLowerCase().includes(term));
  if(order===1)rows.sort((a,b)=>a.name.localeCompare(b.name,'zh-CN'));
  if(order===2)rows.sort((a,b)=>b.items.length-a.items.length);
  for(const v of rows){
   const b=button('',()=>choose(v),'student');
   b.dataset.key=v.key;b.setAttribute('aria-pressed',String(v===selected));
   const info=node('span','mt-label');info.append(node('strong','',v.name),node('small','',v.group||v.items[0][2]));
   b.append(avatar(v),info,node('span','mt-count',v.items.length+' 话'));f.append(b);
  }
  if(!rows.length)f.append(node('p','','没有找到这位学生'));
  names.replaceChildren(f);names.scrollTop=0;
 }
 function open(previous){
  origin=previous;
  search.value='';selected=null;render();choose(library[1][0],false);
 }
 search.oninput=render;
 $('mtOrder').onclick=()=>{
  order=(order+1)%3;
  $('mtOrder').firstChild.textContent=['默认顺序','姓名排序','话数排序'][order];
  render();
 };
 $('mtFull').onclick=()=>$('screen').click();
 $('mtExit').onclick=$('mtClose').onclick=close;
 $('mtBack').onclick=$('mtPeople').onclick=directory;
 $('mtTalk').onclick=()=>{
  if(view==='chat'){feed.scrollTop=feed.scrollHeight;return}
  if(selected){host.classList.add('show-detail');episodes.querySelector('button')?.focus()}
 };
 function handleKey(e){
  if(e.isComposing)return true;
  if(e.key==='Escape'){
   e.preventDefault();
   if(document.activeElement===search&&search.value){search.value='';render()}
   else if(view==='chat')leave();
   else if(mobile.matches&&host.classList.contains('show-detail'))directory();
   else close();
   return true;
  }
  if(e.target===search)return true;
  if(e.key==='/'&&!e.ctrlKey&&!e.altKey&&!e.metaKey){e.preventDefault();directory();return true}
  return false;
 }
 return {open,sync,handleKey};
})();
