'use strict';
const {test}=require('node:test');
const assert=require('node:assert/strict');
const {File}=require('node:buffer');
const F=require('../web/formats.js');
const story={version:1,kind:'official',title:'T',episodes:[{title:'E',start:'0',nodes:[{id:'0',lines:[{text:'line'}]}]}]};
function pack(meta,media=''){
 const data=Buffer.from(JSON.stringify(meta)),head=Buffer.alloc(8);
 head.write('SLS1');head.writeUInt32LE(data.length,4);
 return new File([head,data,media],'test.slstory');
}
test('binary offsets are relative to UTF-8 header end',async()=>{
 const file=pack({...story,title:'中文',files:{'a.jpg':[0,1],'b.ogg':[1,2]}},'abc');
 const p=await F.open(file);
 assert.equal(await p.blob('B.ogg').text(),'bc');
});
test('reject traversal, case collisions, truncation, overlap and missing assets',async()=>{
 for(const files of [{'../a':[0,2]},{a:[0,1],A:[1,1]},{a:[0,9]},{a:[0,1],b:[0,1]}])
  await assert.rejects(F.open(pack({...story,files},'xx')));
 await assert.rejects(F.open(pack({...story,music:{1:'missing.ogg'}})));
});
test('validate targets, reject automatic cycles, allow deliberate loops',()=>{
 const graph=nodes=>F.graph({start:'a',title:'T',nodes});
 assert.throws(()=>graph([{id:'a',next:'x'}]));
 assert.throws(()=>graph([{id:'a',next:'a'}]));
 assert.throws(()=>graph([{id:'a'},{id:'a'}]));
 assert.equal(graph([{id:'a',options:[{to:'a',text:'again'}]}]).size,1);
});
test('AAP uses ordered links. AAP2 uses explicit IDs.',async()=>{
 for(const v of [1,2]){
  const nodes=[
   {Guid:'e',$type:'EntryNodeData, Assembly-CSharp',Title:'T',ConnectionsTo:['c']},
   {Guid:'c',...(v===1?{$type:'SelectionNodeData',ConnectionsTo:['b','a'],selectionTexts:{$values:['1','2']},defaultSelectionIndex:1}:
    {Kind:'choice',ConnectionsTo:['a','b'],Options:[{OptionId:'1',Text:'1',TargetNodeId:'b'},{OptionId:'2',Text:'2',TargetNodeId:'a'}],DefaultOptionId:'2'})},
   {Guid:'a',Kind:'exit'},{Guid:'b',Kind:'exit'}];
  const f=new File([v===1?'\ufeff':'AAP2\r\n',JSON.stringify({nodes:{$values:nodes}})],v===1?'x.aap':'x.aap2');
  const opts=(await F.open(f)).meta.episodes[0].nodes[1].options;
  assert.deepEqual(opts.map(o=>o.to),['b','a']);assert.ok(opts[1].default);
 }
});

const compiled=require('../web/compiled.js'),tree=require('../web/resources.js');
test('SLS2 indexes chapters lazily and preserves explicit branch targets',async()=>{
 const ep={title:'E',start:'a',nodes:[
  {id:'a',options:[{text:'1',to:'b',default:true},{text:'2',to:'c'}]},
  {id:'b',lines:[{text:'ok'}],next:'c'},{id:'c',lines:[{text:'end'}]}
 ]};
 const data=await compiled.compile({...story,episodes:[ep,ep,ep]});
 const p=await F.open(new File([data],'story.slstory'));
 assert.equal(p.files.size,0);assert.equal(p.cache.size,0);
 assert.deepEqual(compiled.plan(await p.episode(0)),compiled.plan(ep));
 await p.episode(1);await p.episode(2);
 assert.equal(p.cache.size,2);
 await assert.rejects(F.open(new File([data.slice(0,-1)],'short.slstory')));
 const corrupt=new Uint8Array(await data.arrayBuffer());corrupt[corrupt.length-5]^=1;
 const damaged=await F.open(new File([corrupt],'broken.slstory'));
 await damaged.episode(0);
 await assert.rejects(damaged.episode(2));
});
test('compiler rejects inline resources and invalid command graphs',async()=>{
 const d=structuredClone(story);
 d.episodes[0].nodes[0].lines[0].background='data:image/jpeg;base64,aaaa';
 await assert.rejects(compiled.compile(d));
 d.episodes[0].nodes[0].next='0';
 await assert.rejects(compiled.compile(d));
});
test('AA direction fields, full-width stage coordinates and exit remain distinct',()=>{
 const [r]=F.script({text:'#stm;[0,75];serial;85;title\n#bgshake\n#3;fx;shot\n#wait;20',characters:[{name:'narrator'},{name:'actor',startingPos:1,endingPos:3,appear:4,emoticon:0}],transition:3957412172});
 assert.equal(r.text,'');assert.equal(r.cues.length,4);assert.equal(r.cues[0][4],'title');
 assert.equal(r.actors[0].exit,'dl');assert.equal(r.actors[0].emote,'Angry');
 assert.equal(r.actors.length,1);assert.equal(r.transition,'left');
 assert.equal(Object.keys(F.transitions).length,9);
});
test('shared resource cache retains original bytes and voice keys',async()=>{
 const record={name:'R',entries:[['voices/X.wav',new File(['abc'],'X.wav')],['bg/B.jpg',new File(['123'],'B.jpg')]]};
 const p=await tree.open(tree.cache(record));
 assert.equal(p.meta.voices.X,'voices/X.wav');
 assert.equal(await p.blob('bg/b.jpg','image/jpeg').text(),'123');
 assert.equal(await p.blob('voices/x.wav','audio/wav').text(),'abc');
});
test('lobby music aliases read the full file even when WebView requires an explicit slice end',async()=>{
 const file={size:4,slice(start,end,type){return new Blob(['OggS']).slice(start,end??0,type)}};
 for(const path of ['music/12.ogg','music/Theme_12.ogg','music/12.mp3']){
  const p=await tree.open({name:'Resources',entries:[[path,file]]});
  assert.equal(p.meta.music[12],path);
  const clip=p.blob(p.meta.music[12],path.endsWith('.mp3')?'audio/mpeg':'audio/ogg');
  assert.equal(await clip.text(),'OggS');
 }
});
