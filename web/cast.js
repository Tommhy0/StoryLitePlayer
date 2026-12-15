'use strict';
// Work on the original scene graph. Simulating playback here would change the
// active pack, lose off-screen speakers, and repeatedly traverse choice loops.
const CastIndex=(()=>{
 const roster=typeof module!=='undefined'?require('./cast-roster.js'):CastRoster;
 const valid=new Set(['student','satellite','npc','other']);
 const clean=s=>typeof s==='string'?s.trim().replace(/\s+/g,' ').slice(0,100):'';
 const label=s=>{
  if(/白子.*恐怖/.test(s))return '白子＊恐怖';
  return s.replace(/[（(](?:通信|通讯|电话|广播|无所属|未知|受伤|面具|泳装|礼服|运动服|正月|睡衣|乘务员|一年级|二年级|幼年|校服|武装|临战|骑行服|兔女郎|头盔|私服|温泉|巫女|旗袍|偶像|乐队|露营|导游|打工|初中生)[^）)]*[）)]$/,'').trim();
 };
 const ignore=/^(?:[?？…·.\s]+|先生|老师|老師|선생님|sensei|teacher|旁白|narrator|系统|我|泳装|礼服|通信|通讯|未命名|无|未知|无所属|运动服|正月|私服|睡衣|全员|全体|众人|所有人|尖锐的声音|声音|叮咚|通知广播|广播|广告|监视器|沙勒)$/i;
 const people=new Map();
 for(const row of roster.split('\n')){
  const [name,icon,...keys]=row.split(' ');
  const person={name,kind:icon==='-'?'satellite':icon==='.'?'npc':'student',icon:+icon||0};
  for(const key of [name,...keys])people.set(key,person);
 }
 const alternate={
  尼禄:'妮禄',妮露:'妮禄',爱露:'阿露',春香:'遥香',芹奈:'芹娜',三森:'弥守',瑠美:'留美',
  实里:'实梨',花绘:'花江',康娜:'叶渚',弥奈:'南',千秋:'千明',朱音:'茜',白子恐怖:'白子＊恐怖',
  小瞬:'瞬',蒙面白子:'白子',蒙面野宫:'野宫',蒙面绫音:'绫音',蒙面星野:'星野',蒙面芹香:'芹香',
  风香:'枫香',美祢:'美弥',咏叶:'歌原',沙耶:'纱绫',琴里:'小鸟',玛利娜:'玛丽娜',桃香:'桃可',
  御坂:'御坂美琴',食蜂:'食蜂操祈',佐天:'佐天泪子',琳:'凛',sena:'濑名',ibuki:'伊吹',tsubaki:'椿',hifumi:'日富美'
 };
 for(const [alias,name] of Object.entries(alternate))people.set(alias,people.get(name));
 function directory(packs=[],contacts=[]){
  const aliases=new Map(),students=new Map(),assets=new Map();
  for(const v of contacts){
   if(!v.short)continue;
   const name=label(clean(v.short)).replace(/（[^）]+）$/,'');
   const entry={name,kind:'student',icon:people.get(name)?.icon||(/^\d+$/.test(v.key)?+v.key:0)};
   for(const key of [v.name,v.short,name])if(key)students.set(clean(key),entry);
  }
  for(const pack of packs){
   for(const [key,c] of Object.entries(pack.meta.characters||{})){
    if(!c||typeof c!=='object')continue;
    aliases.set(key,c);
    if(c.id&&c.name&&!assets.has(c.id))assets.set(c.id,c);
   }
  }
  return {aliases,students,assets};
 }
 function collector(dir,custom=false){
  const found=new Map();
  function add(raw,hint='',type){
   const key=clean(raw),spoken=clean(hint);
   if(!key&&!spoken)return;
   const c=dir.aliases.get(key),asset=dir.assets.get(key);
   const id=clean(c?.id||key).toLowerCase().split('@')[0];
   const name=label(clean(c?.name)||spoken||key);
   if(!name||ignore.test(name)||id==='np0095')return;
   const explicit=[type,c?.castType,asset?.castType].find(k=>valid.has(k));
   const lookup=k=>dir.students.get(k)||people.get(k);
   const known=lookup(name)||lookup(id)||people.get(id.split('_')[0])||lookup(name.replace(/（[^）]+）$/,''));
   const overridden=explicit&&c?.name&&known?.name!==name;

   const display=overridden?name:known?.name||name;
   const kind=explicit||known?.kind||(custom&&!/^(?:npc|路人|店员|服务生|市民|行人|警卫|居民|村民|学生[ABC])(?:\s*[A-Z0-9]+)?$/i.test(name)?'other':'npc');
   const person={name:display,kind,icon:overridden?0:known?.icon||0};
   if(!found.has(display)||explicit)found.set(display,person);
  }
  function rows(data){
   if(!Array.isArray(data))throw Error('没有可读取的台词');
   const pending=[data],slots=new Set(),voiced=new Set();
   while(pending.length){
    for(const row of pending.pop()){
     if(!Array.isArray(row))continue;
     if(row[0]==='q'&&Array.isArray(row[1])){
      for(const branch of row[1])if(Array.isArray(branch?.[1]))pending.push(branch[1]);
     }
     const fx=row[7]||{},actors=Array.isArray(fx.slots)?fx.slots:[];
     const key=clean(row[4])||clean(actors.find(a=>a?.[0]===fx.who)?.[1]);
     const speaker=clean(row[2]);
     if(speaker&&!ignore.test(speaker)){
      add(key||speaker,speaker);
      if(key)voiced.add(key);
     }
     if(key)slots.add(key);
     for(const a of actors)if(clean(a?.[1]))slots.add(clean(a[1]));
    }
   }
   for(const id of slots){
    if(voiced.has(id))continue;
    // Generic NPC art is often reused. Never assign another speaker's name.
    const alias=dir.assets.get(id);
    if(people.has(id)||people.has(id.split('_')[0])||alias?.castType||people.has(label(clean(alias?.name)))){
     add(id,clean(alias?.name));
    }else if(!/^(?:np\d+|ch\d+|.*_\w+)$/.test(id))add(id);
   }
  }
  function episode(ep){
   const nodes=new Map(ep.nodes.map(n=>[n.id,n])),seen=new Set(),pending=[ep.start];
   while(pending.length){
    const id=pending.pop();
    if(seen.has(id))continue;
    seen.add(id);
    const n=nodes.get(id);
    if(!n)throw Error('缺少分支');
    for(const line of n.lines||[]){
     for(const a of line.actors||[])add(a.key,'',a.castType);
     if(line.speaker&&line.mode!=='place'&&line.mode!=='caption')add(line.speaker);
    }
    if(n.next!=null)pending.push(n.next);
    for(const o of n.options||[])pending.push(o.to);
   }
  }
  return {add,rows,episode,values:()=>Array.from(found.values())};
 }
 return {directory,collector};
})();
if(typeof module!=='undefined')module.exports=CastIndex;
