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
