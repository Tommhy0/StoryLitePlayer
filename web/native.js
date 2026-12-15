'use strict';
// Native Android documents are references to user-selected SAF grants, never raw file paths.
const NativeLibrary=(()=>{
 class DocumentSlice{
  constructor(record,offset=0,size=record.size,type=''){
   this.record=record;this.native=true;this.offset=offset;this.size=size;this.type=type;
   this.name=record.name;this.relativeName=record.path;
   this.url='local/'+record.id+'/'+offset+'/'+size+'/'+encodeURIComponent(type||'application/octet-stream');
  }
  slice(a=0,b=this.size,type=''){
   const at=Math.max(0,Math.min(a,this.size));
   return new DocumentSlice(this.record,this.offset+at,Math.max(0,Math.min(b,this.size)-at),type);
  }
  async response(){
   const r=await fetch(this.url,{cache:'no-store'});
   if(!r.ok)throw Error('文件不可用，请重新导入 '+this.name);
   return r;
  }
  async text(){return (await this.response()).text()}
  async arrayBuffer(){return (await this.response()).arrayBuffer()}
  stream(){return new ReadableStream({start:async c=>{
   try{c.enqueue(new Uint8Array(await this.arrayBuffer()));c.close()}catch(e){c.error(e)}
  }})}
 }
 function restore(record){
  if(record.native)return new DocumentSlice(record.native);
  if(record.documents)return {...record,entries:record.documents.map(([k,v])=>[k,new DocumentSlice(v)])};
  return record;
 }
 function persist(file){
  if(file.native)return {name:file.name,native:file.record};
  if(file.entries?.[0]?.[1]?.native){
   return {name:file.name,scope:file.scope,skeletons:file.skeletons,documents:file.entries.map(([k,v])=>[k,v.record])};
  }
  return file.entries?ResourceTree.cache(file):file;
 }
 async function receive(memory=false){
  try{
   const items=await (await fetch('picked.json',{cache:'no-store'})).json();
   if(!items.length)throw Error('没有找到支持的文件');
   await addBooks(items.map(r=>new DocumentSlice(r)),memory);
  }catch(e){(memory?memoryReport:report)(e.message)}
 }
 async function save(name,blob){
  const reader=new FileReader();
  reader.onload=()=>StoryDevice.exportStory(name,reader.result.split(',')[1]);
  reader.readAsDataURL(blob);
 }
 return {restore,persist,receive,save};
})();
