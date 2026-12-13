'use strict';
window.library=[];
window.chapterArt=Object.create(null);
window.stageAssets={faces:Object.create(null),tracks:{}};
window.stageEmotions={};
let currentPack=null,customStory=false;
const sources=new Map(),urls=new Map();
const types={jpg:'image/jpeg',jpeg:'image/jpeg',webp:'image/webp',png:'image/png',ogg:'audio/ogg',wav:'audio/wav',mp3:'audio/mpeg',m4a:'audio/mp4',woff2:'font/woff2'};
function media(path){
 if(urls.has(path))return urls.get(path);
 const entry=sources.get(path.toLowerCase());
 if(!entry)return '';
 const [pack,key]=entry,type=types[key.split('.').pop().toLowerCase()];
 if(!type)return '';
 const url=URL.createObjectURL(pack.blob(key,type));
 urls.set(path,url);return url;
}
let aliases,customFont;
function clearMedia(){
 for(const url of urls.values())URL.revokeObjectURL(url);
 urls.clear();sources.clear();
 if(customFont)document.fonts.delete(customFont);
 customFont=null;
 themePaths.forEach((_,i)=>document.documentElement.style.removeProperty('--media'+i));
}
function mount(primary,extras=[]){
 clearMedia();currentPack=primary;aliases=new Map();
 const faces=Object.create(null),tracks=Object.create(null);
 window.stageAssets={faces,tracks};window.stageEmotions={};
 for(const pack of [...extras,primary]){
  const d=pack.meta;
  for(const path of pack.files.keys())sources.set(path,[pack,path]);
  const bind=(key,path)=>{
   if(typeof path==='string'&&pack.files.has(path.toLowerCase()))sources.set(key.toLowerCase(),[pack,path]);
  };
  for(const [key,path] of Object.entries(d.backgrounds||{}))bind('bg/'+key+'.jpg',path);
  for(const [key,path] of Object.entries(d.music||{}))bind('music/'+key+'.ogg',path);
  for(const [key,path] of Object.entries(d.sounds||{}))bind('se/'+key,path);
  if(d.stage){
   Object.assign(faces,d.stage.faces);Object.assign(tracks,d.stage.tracks);
   stageAssets.click=d.stage.click;
  }
  for(const [key,value] of Object.entries(d.characters||{})){
   const id=String(value.id||key);
   aliases.set(key,{id,name:value.name||key});
   if(value.image){
    bind('cast/'+id+'.webp',value.image);
    faces[id]={box:value.box||[-400,-1400,800,1400],parts:{},base:'01'};
   }
   for(const [face,path] of Object.entries(value.faces||{})){
    const faceKey=id+'@'+face;
    bind('cast/'+faceKey+'.webp',path);
    faces[faceKey]={box:value.box||[-400,-1400,800,1400],parts:{},base:face};
   }
  }
  if(d.emotions)window.stageEmotions=d.emotions;
 }
 themePaths.forEach((path,i)=>{
  const url=media(path);
  if(url)document.documentElement.style.setProperty('--media'+i,'url("'+url+'")');
 });
 const url=media('ui/AnthropicSans-Roman-Variable.woff2');
 if(url){
  customFont=new FontFace('Anthropic Sans','url("'+url+'")',{weight:'300 800'});
  document.fonts.add(customFont);
 }
}
function storyRows(ep){
 const graph=StoryFormat.graph(ep);
 function walk(id,initial){
  let last=initial;
  const rows=[];
  while(id){
   const n=graph.get(id);
   for(const line of n.lines||[]){
    const bg=String(line.background??last[3]),music=String(line.music??last[5]);
    const fx={slots:[],se:[],text:line.speed};
    if(line.transition)fx.t=[line.transition,line.transition==='blend'?500:1000];
    for(const sound of [line.sound,line.voice])if(sound&&sources.has('se/'+String(sound).toLowerCase()))fx.se.push([String(sound),0]);
    for(const [i,a] of (line.actors||[]).entries()){
     const k=aliases.get(a.key)?.id||a.key,face=String(a.face||'01');
     const key=stageAssets.faces[k+'@'+face]?k+'@'+face:k;
     if(!stageAssets.faces[key]||!sources.has('cast/'+key.toLowerCase()+'.webp'))continue;
     if(a.shape==='near')fx.near=i+1;
     const p=Number.isInteger(a.slot)&&a.slot>=1&&a.slot<=5?a.slot:3;
     fx.slots.push([i+1,key,face,p,a.shape,a.enter,typeof a.action==='string'?a.action:'',a.emote,a.lit??(a.key===line.speaker)]);
    }
    const who=aliases.get(line.speaker)?.name||String(line.speaker||'');
    last=[line.mode==='caption'?'s':line.mode==='place'?'p':'d',line.text,who,bg,'',music,'',fx];
    rows.push(last);
   }
   if(n.options){
    const keep=last[7].slots?.map(s=>[...s.slice(0,5),'','','',0]);
    rows.push(['q',n.options.map(o=>[o.text,()=>walk(o.to,last),o.default]),'',last[3],'',last[5],'',{slots:keep}]);
    break;
   }
   id=n.next;
  }
  return rows;
 }
 return walk(ep.start,['n','','','','','','',{}]);
}
