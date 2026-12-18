'use strict';
// SLS1 uses a UTF-8 directory followed by immutable blobs. Offsets start after the directory.
const StoryFormat=(()=>{
 const utf8=new TextDecoder('utf-8',{fatal:true});
 const list=a=>Array.isArray(a)?a:Array.isArray(a?.$values)?a.$values:[];
 const safe=s=>typeof s==='string'&&s.length>0&&s.length<=512&&!/[:\\?#\x00-\x1f]/.test(s)&&!s.split('/').some(x=>!x||x==='.'||x==='..');
 function check(ok,msg){if(!ok)throw Error(msg)}
 function fallDirection(cmd){
  const key=typeof cmd==='string'?cmd.toLowerCase():'';
  if(key==='falldownl'||key==='falldownleft')return -1;
  return key==='falldownr'||key==='falldownright'||key==='fall'?1:0;
 }
 const plain=t=>String(t??'').replace(/<br\s*\/?>/gi,'\n').replace(/<\/?(?:b|i|color|size|ruby|u)(?:=[^>]*)?>/gi,'');
 const names=['Angry','Chat','Dot','Exclaim','Heart','Music','Question','Respond','Shy','Surprise','Sweat','Twinkle','Upset','Think','Bulb','Sad','Sigh','Steam','Tear','Zzz'];
 const transitions={1408872282:'blend',3854440696:'fade',3868567233:'fade_white',3957412172:'left',1127535352:'right',4152299906:'up',3029168926:'down',3344317924:'tiles',1914875660:'circle'};
 function commands(raw,actors=[]){
  const cues=[],body=[];
  for(const line of String(raw??'').split(/\r?\n/)){
   const [cmd,...args]=line.trim().split(';'),key=cmd.toLowerCase().slice(1);
   if(!cmd.startsWith('#')){body.push(line);continue}
   if(['wait','bgshake','fx','zmc','clearst','hidemenu','showmenu'].includes(key))cues.push([key,...args]);
   else if(/^[1-5]$/.test(key)&&args[0]?.toLowerCase()==='fx')cues.push(['hit',+key,args[1]]);
   else if(/^[1-5]$/.test(key)&&fallDirection(args[0])){
    const actor=actors.find(a=>a.index===+key),action=args[0].toLowerCase();
    if(actor)actor.action=action;
    else cues.push(['fall',+key,action]);
   }
   else if(['st','stm','str'].includes(key)&&args.length>=4)cues.push([key,...args.slice(0,3),args.slice(3).join(';')]);
   else body.push(line);
  }
  const screen=cues.filter(c=>['st','stm','str'].includes(c[0])).at(-1);
  if(screen&&!screen[4]&&body.length)screen[4]=body.splice(0).join('\n');
  return {text:plain(body.join('\n')),cues};
 }
 function script(s){
  const cast=list(s.characters),light=list(s.highlightedSlotNums);
  const speaker=cast[s.speakerSlotNum]?.name||'';
  const actors=cast.map((c,i)=>!i||!c?.name?null:{
   key:c.name,face:c.faceId,slot:c.endingPos||i,from:c.startingPos||i,index:i,order:c.displayOrder,
   lit:light.length?light.includes(i):i===s.speakerSlotNum,
   emote:names[c.emoticon],action:fallDirection(c.action)?c.action.toLowerCase():['','greeting','falldownl','falldownr','shake','stiff','jump','hophop'][c.action],
   shape:['','sig','black','','near'][c.shapeOverride],enter:['','al','ar','a'][c.appear],
   exit:({4:'dl',5:'dr',6:'d'})[c.appear],effect:c.effect
  }).filter(Boolean);
  const line={...commands(s.text,actors),speaker,actors,background:s.bgFriendlyName||s.bgName||'',hash:s.bgName,music:s.bgmId===999?'':s.bgmId||'',
   popup:s.popup,bgEffect:s.bgEffect,sound:s.sound,voice:s.voice,lineId:s.LineId,transition:transitions[s.transition],transitionId:s.transition,
   mode:s.isDialogScript===false?'caption':'dialogue'};
  const rows=[];
  if(s.placeText)rows.push({...line,text:plain(s.placeText),mode:'place',voice:'',cues:[]});
  if(line.text||line.cues.length||!rows.length){
   if(rows.length){line.sound='';line.transition=undefined;line.actors=actors.filter(a=>!fallDirection(a.action)).map(a=>({...a,emote:'',action:'',enter:'',effect:0}))}
   rows.push(line);
  }
  return rows;
 }
 function aa(data,file){
  const nodes=list(data.nodes);let start,title;
  const graph=nodes.map(n=>{
   const kind=n.Kind||({Entry:'entry',Script:'dialogue',Selection:'choice',Exit:'exit'})[String(n.$type).split('NodeData')[0].split('.').pop()];
   const links=list(n.ConnectionsTo);
   const item={id:n.Guid,lines:[],next:links[0]};
   if(kind==='entry'){start=n.Guid;title=n.Title}
   else if(kind==='dialogue')item.lines=list(n.Scripts).flatMap(script);
   else if(kind==='choice'){
    delete item.next;
    item.options=n.Options?list(n.Options).map(o=>({text:plain(o.Text),to:o.TargetNodeId,default:!!n.DefaultOptionId&&o.OptionId===n.DefaultOptionId})):
     list(n.selectionTexts).slice(0,links.length).map((t,i)=>({text:plain(t),to:links[i],default:i===n.defaultSelectionIndex}));
   }else if(kind==='exit'){
    delete item.next;
    const text=n.IsEnding?n.EndText:[n.NeHeader,n.NeTitle].filter(Boolean).join(' · ');
    if(n.NeScriptDirty&&!n.IsEnding&&(n.NeScriptDirty.text||n.NeScriptDirty.popup||n.NeScriptDirty.bgName))item.lines=script(n.NeScriptDirty);
    if(text)item.lines.push({text:plain(text),mode:'caption'});
   }else throw Error('未知的 AA 节点类型');
   return item;
  });
  check(start,'找不到 AA 入口');
  const name=data.PreviewTitle||title||data.ProjectName||file;
  return {version:1,kind:'fan',reader:'老师',project:data.ProjectName||file.replace(/\.aap2?$/i,''),title:name,episodes:[{title:name,start,nodes:graph}]};
 }
 function graph(ep){
  check(typeof ep.title==='string'&&ep.title.trim()&&Array.isArray(ep.nodes),'章节标题或节点缺失');
  const nodes=new Map();
  for(const n of ep.nodes){
   check(typeof n.id==='string'&&n.id&&!nodes.has(n.id),'节点 ID 缺失或重复');
   check(Array.isArray(n.lines||[])&&(!n.options||Array.isArray(n.options)&&n.options.length&&!n.next),'节点格式错误 '+n.id);
   for(const l of n.lines||[]){
    check(typeof l.text==='string'&&l.text.length<=65536&&Array.isArray(l.actors||[])&&(l.actors||[]).length<=5,'台词格式错误 '+n.id);
    for(const a of l.actors||[])check(typeof a.key==='string'&&a.key,'角色缺少 key');
    for(const field of ['speaker','mode','speed','transition'])check(l[field]==null||typeof l[field]==='string','台词字段无效 '+field);
   }
   nodes.set(n.id,n);
  }
  check(nodes.has(ep.start),'无效章节入口');
  for(const n of nodes.values()){
   if(n.next!=null)check(nodes.has(n.next),'目标节点不存在 '+n.next);
   for(const o of n.options||[])check(typeof o.text==='string'&&o.text.trim()&&nodes.has(o.to),'选项或目标缺失 '+n.id);
  }
  // Cycles through a choice are interactive. Unconditional cycles can never finish.
  const seen=new Set();
  for(let n of nodes.values()){
   const chain=new Set();
   while(n&&!seen.has(n)){
    check(!chain.has(n),'检测到无条件循环 '+n.id);
    chain.add(n);n=nodes.get(n.next);
   }
   for(const v of chain)seen.add(v);
  }
  return nodes;
 }
 function validate(d){
  check(d.version===1&&['fan','official','resources'].includes(d.kind),'不支持的内容包版本或类型');
  check(typeof d.title==='string'&&d.title.trim(),'缺少标题');
  if(d.catalog){
   check(d.kind==='official'&&Array.isArray(d.catalog)&&d.catalog.length===3&&d.catalog.every(c=>Array.isArray(c)&&c.length),'目录格式错误');
   for(const v of d.catalog.flat()){
    check(typeof v.key==='string'&&Array.isArray(v.items)&&v.items.length,'无效分卷');
    for(const ep of v.items){
     check(Array.isArray(ep)&&Number.isSafeInteger(ep[0])&&typeof ep[1]==='string'&&typeof ep[2]==='string','无效章节');
     check(Object.hasOwn(d.files,'story/'+ep[0]+'.json'),'缺少章节 '+ep[0]);
     if(ep[4])check(Object.hasOwn(d.files,'momo/'+v.key+'.json'),'缺少聊天记录');
    }
   }
  }
  else if(d.kind!=='resources'){
   check(Array.isArray(d.episodes)&&d.episodes.length,'没有章节');
   for(const ep of d.episodes)graph(ep);
  }
  return d;
 }
 async function open(file){
  const head=await file.slice(0,8).arrayBuffer(),pack=/\.slstory$/i.test(file.name);
  let meta,base=0;
  if(pack){
   if(head.byteLength===8&&utf8.decode(head.slice(0,4))==='SLS2'){
    const codec=typeof module!=='undefined'?require('./compiled.js'):Compiled;
    return codec.open(file,8+new DataView(head).getUint32(4,true));
   }
   check(head.byteLength===8&&utf8.decode(head.slice(0,4))==='SLS1','无效的 SLStory 文件头');
   base=8+new DataView(head).getUint32(4,true);
   check(base<=file.size&&base<=32*1024*1024+8,'目录损坏或过大');
   meta=JSON.parse(utf8.decode(await file.slice(8,base).arrayBuffer()));
  }else{
   check(/\.aap2?$/i.test(file.name)&&file.size<=32*1024*1024,'请选择 AAP、AAP2 或 SLStory 文件');
   const src=utf8.decode(await file.arrayBuffer()).replace(/^AAP2?\r?\n/,'');
   const raw=JSON.parse(src);
   check(!raw.FormatVersion||raw.FormatVersion<=2,'不支持的 AAP 版本');
   meta=aa(raw,file.name);
  }
  validate(meta);
  const files=new Map();
  for(const [path,range] of Object.entries(meta.files||{})){
   check(safe(path)&&Array.isArray(range)&&range.length===2,'非法资源路径或索引');
   const [off,len]=range,key=path.toLowerCase();
   check(!files.has(key)&&[off,len].every(Number.isSafeInteger)&&off>=0&&len>0&&base+off+len<=file.size,'资源越界或重名 '+path);
   files.set(key,[base+off,len]);
  }
  function blob(path,type){
   const range=files.get(path.toLowerCase());
   if(range)return file.slice(range[0],range[0]+range[1],type);
  }
  async function json(path){
   const b=blob(path,'application/json');
   check(b&&b.size<=32*1024*1024,'无法读取 '+path);
   return JSON.parse(utf8.decode(await b.arrayBuffer()));
  }
  let end=base;
  for(const [off,len] of [...files.values()].sort((a,b)=>a[0]-b[0])){
   check(off===end,'资源索引重叠或不连续');
   end+=len;
  }
  if(pack)check(end===file.size,'内容包长度不符');
  for(const group of [meta.backgrounds,meta.music,meta.sounds]){
   for(const key of Object.values(group||{}))check(safe(key)&&files.has(key.toLowerCase()),'缺少媒体 '+key);
  }
  for(const actor of Object.values(meta.characters||{})){
   check(actor&&typeof actor==='object'&&(!actor.box||Array.isArray(actor.box)&&actor.box.length===4&&actor.box.every(Number.isFinite)),'角色数据错误');
   for(const path of [actor.image,...Object.values(actor.faces||{})]){
    if(path!==undefined)check(safe(path)&&files.has(path.toLowerCase()),'缺少立绘 '+path);
   }
  }
  return {meta,blob,json,files,file};
 }
 return {open,graph,validate,aa,names,commands,script,transitions,fallDirection};
})();
if(typeof module!=='undefined')module.exports=StoryFormat;
