'use strict';
const {test}=require('node:test');
const assert=require('node:assert/strict');
const Cast=require('../web/cast.js');
const Formats=require('../web/formats.js');
const Compiled=require('../web/compiled.js');
const {File}=require('node:buffer');
const byName=c=>Object.fromEntries(c.values().map(p=>[p.name,p.kind]));
test('catalogue includes silent actors, voices, branch appearances and distinct identities',()=>{
 const c=Cast.collector(Cast.directory());
 const row=(speaker,id,slots=[])=>['d','只提到星野',speaker,'',id,0,'',{slots}];
 c.rows([row('老师',''),row('白子（通信）','shiroko',[[1,'rin'],[2,'np0124']]),
  ['q',[['选项一',[row('白子（恐怖·未知）','shiroko')]],['选项二',[row('优香',''),row('店员','citizen_animal1')]]]],
  row('???',''),row('','',[[1,'hoshino_robber']])]);
 assert.deepEqual(byName(c),{'白子':'student','白子＊恐怖':'student','优香':'student','店员':'npc','凛':'satellite','星野':'student'});
});
test('fan story respects scoped castType, ignores disconnected nodes and terminates cycles',()=>{
 const dir=Cast.directory([{meta:{characters:{v:{name:'访客',castType:'npc'},s:{name:'小光',castType:'satellite'}}}}]);
 const c=Cast.collector(dir,true);
 c.episode({start:'a',nodes:[
  {id:'a',lines:[{speaker:'v',text:'未花',actors:[{key:'s'},{key:'原创'}]}],options:[{to:'a'},{to:'b'}]},
  {id:'b',lines:[{actors:[{key:'学生甲',castType:'student'}]}]},
  {id:'orphan',lines:[{speaker:'路人'}]}
 ]});
 assert.deepEqual(byName(c),{'访客':'npc','小光':'satellite','原创':'other','学生甲':'student'});
});
test('AAP, AAP2 and compiled SLS2 resolve the same character without mounting a story',async()=>{
 for(const version of [1,2]){
  const meta={FormatVersion:version,nodes:[{Kind:'entry',Guid:'a',ConnectionsTo:['b']},
   {Kind:'dialogue',Guid:'b',Scripts:[{characters:[{}, {name:'yuuka'},{name:'rin'}],speakerSlotNum:1,text:'test'}]}]};
  const ext=version===1?'aap':'aap2';
  const aa=await Formats.open(new File([ext.toUpperCase()+'\n'+JSON.stringify(meta)],'test.'+ext));
  const sl=await Formats.open(new File([await Compiled.compile(aa.meta)],'test.slstory'));
  for(const ep of [aa.meta.episodes[0],await sl.episode(0)]){
   const c=Cast.collector(Cast.directory(),true);c.episode(ep);
   assert.deepEqual(byName(c),{'优香':'student','凛':'satellite'});
  }
 }
});
test('MomoTalk names and aliases fold alternate outfits into one identity',()=>{
 const c=Cast.collector(Cast.directory([],[{name:'示例学生',short:'示例（礼服）',key:'12345'}]));
 c.add('示例学生');c.add('示例（礼服）');c.add('示例');
 assert.deepEqual(c.values(),[{name:'示例',kind:'student',icon:12345}]);
});
