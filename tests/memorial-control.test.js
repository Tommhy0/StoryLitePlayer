'use strict';
const {test}=require('node:test');
const assert=require('node:assert/strict');
const {create,clips,eventKey}=require('../web/memorial-control');
const {entry,annotate,prepareTimeline}=require('../web/bond-stage');

function stub(extra=[]){
 const animations=['Idle_01','Talk_01_M','Talk_01_A','Talk_02_M','Talk_02_A','Eye_Close_01','Idle_01_R',...extra];
 const log=[],events=new Set(),ended=new Set();
 return {log,animations,animationInfo:Object.fromEntries(animations.map(n=>[n,{duration:1,events:[]}])),
  play:(...v)=>log.push(['play',...v]),queue:(...v)=>log.push(['queue',...v]),clear:n=>log.push(['clear',n]),
  onEvent:f=>{events.add(f);return ()=>events.delete(f)},onComplete:f=>{ended.add(f);return ()=>ended.delete(f)},
  emit:e=>events.forEach(f=>f(e)),finish:(track,animation)=>ended.forEach(f=>f({track,animation}))};
}
test('event payload wins over an empty marker, duplicate and wrong tracks are ignored',()=>{
 const rig=stub(),spoken=[],c=create(rig,{say:k=>spoken.push(k)});
 c.tap();c.tap();
 assert.deepEqual(rig.log.filter(c=>c[0]==='play').slice(-2).map(c=>c.slice(1,3)),[[1,'Talk_01_M'],[2,'Talk_01_A']]);
 const e={track:1,animation:'Talk_01_M',name:'images/sound/Talk',stringValue:'TEST_MemorialLobby_1',time:1};
 rig.emit({...e,track:2});rig.emit({...e,stringValue:''});rig.emit(e);rig.emit(e);
 rig.emit({...e,time:3,stringValue:'Test_MemorialLobby_2'});rig.emit({...e,stringValue:'Dev_Test'});
 assert.deepEqual(spoken,['test_memoriallobby_1','test_memoriallobby_2']);
 rig.finish(1,'Talk_01_M');c.tick(.1);c.tap();assert.equal(c.status().current,'Talk_02_M');
 c.dispose();rig.emit({...e,animation:'Talk_02_M'});assert.equal(spoken.length,2);
 assert.equal(eventKey({name:'unrelated',stringValue:'Other'}),'');
});
test('only complete alternate pairs are selected',()=>{
 const r=stub(['Talk_01_A_CN','Talk_02_A_CN','Talk_02_M_CN']);
 assert.deepEqual(clips(r,true).talks,[['Talk_01_M','Talk_01_A'],['Talk_02_M_CN','Talk_02_A_CN']]);
});
test('start, queued idle, long press, sustained touch, release and gaze are exclusive',()=>{
 const r=stub(['Start_Idle_01','Pat_01_M','Pat_02_M','PatEnd_01_M','Look_01_M','LookEnd_01_M']);
 const c=create(r,{head:[1,1,10,20]});
 assert.equal(c.status().mode,'intro');assert.equal(r.log[1][2],'Idle_01');
 r.finish(0,'Start_Idle_01');c.tick(.1);c.press(1,1);c.tick(.49);assert.equal(c.status().mode,'idle');
 c.tick(.02);assert.equal(c.status().mode,'pat');assert.ok(r.log.some(l=>l[0]==='queue'&&l[2]==='Pat_02_M'));
 c.release();assert.equal(c.status().current,'PatEnd_01_M');
 r.finish(1,'PatEnd_01_M');c.tick(.1);
 c.press(40,1);c.move(75,11,true);c.tick(.7);assert.equal(c.status().mode,'look');
 c.release(true);assert.equal(c.status().current,'LookEnd_01_M');assert.equal(c.status().index,-1);
});
test('a short swipe immediately engages pat, follows movement, and suppresses tap',()=>{
 const r=stub(['Pat_01_M','Pat_02_M','PatEnd_01_M','Look_01_M']);
 const c=create(r);
 const bone={data:{name:'Touch_Point'},worldX:50,worldY:1080,x:0,y:0};
 const sk={bones:[bone]};
 c.pose(sk,0);c.press(50,1080);c.move(150,1080,true);c.pose(sk,.2);
 assert.equal(c.status().mode,'pat');assert.ok(bone.x>0&&bone.x<=13.5);
 c.move(-250,900,true);c.tick(.8);bone.x=bone.y=0;c.pose(sk,.2);
 assert.ok(bone.x<0&&bone.y<0);assert.equal(c.status().mode,'pat');
 assert.equal(r.log.filter(a=>a[0]==='play'&&a[2]==='Pat_01_M').length,1);
 c.release();assert.equal(c.status().mode,'ending');assert.equal(c.status().index,-1);
 c.press(50,1080);c.move(110,1080,true);assert.equal(c.status().mode,'pat');
 c.release(true);assert.equal(c.status().mode,'ending');assert.equal(c.status().index,-1);
});
test('a single tap during entry starts dialogue and a deliberate head swipe can interrupt it',()=>{
 const r=stub(['Start_Idle_01','Pat_01_M','PatEnd_01_M']);
 const spoken=[];const c=create(r,{head:[1,1,10,20],say:key=>spoken.push(key)});
 c.press(0,0);c.release();assert.equal(c.status().mode,'talk');
 assert.equal(c.status().current,'Talk_01_M');
 c.press(0,0);c.move(10,0,true);assert.equal(c.status().mode,'pat');
 r.emit({track:1,animation:'Talk_01_M',name:'Talk',stringValue:'old'});
 r.finish(1,'Talk_01_M');c.tick(.1);assert.equal(c.status().mode,'pat');assert.deepEqual(spoken,[]);
 c.release();c.press(0,0);c.release();assert.equal(c.status().current,'Talk_02_M');
 c.dispose();c.tap();assert.equal(c.status().index,1);
});
test('localized audio may outlast its animation until an explicit interruption',()=>{
 const r=stub(['Start_Idle_01','Pat_01_M','PatEnd_01_M']);
 let hidden=0;
 const c=create(r,{head:[0,0,10,10],hide(){hidden++}});
 r.finish(0,'Start_Idle_01');c.tick(.1);assert.equal(hidden,0);
 c.tap();assert.equal(hidden,1);
 r.finish(1,'Talk_01_M');c.tick(.1);assert.equal(hidden,1);
 c.press(0,0);c.move(50,0,true);assert.equal(hidden,2);
 c.release();r.finish(1,'PatEnd_01_M');c.tick(.1);assert.equal(hidden,2);
});
test('story markers use schedule, character and original unpaginated branch path',()=>{
 const map={123:{character:99,schedule:1000,key:'example_home'}};
 assert.equal(entry({key:'99'},[123,0,0,0,[1,1000]],map),map[123]);
 assert.equal(entry({key:'98'},[123],map),undefined);
 assert.equal(entry({key:99},[123,0,0,0,[1,1001]],map),undefined);
 const first=['d','A'],second=['d','B'],q=['q',[['one',[first]],['two',[second]]]];
 const rows=[['p','0'],['d','1'],q,['d','3'],['d','4']];
 const marks=annotate(rows,[[1,'Idle_01'],['2/0/0','Talk_01_M'],[4,null]]);
 assert.equal(marks.get(rows[0]),undefined);assert.equal(marks.get(first).clip,'Talk_01_M');
 assert.equal(marks.get(q),marks.get(second));assert.equal(marks.get(q),marks.get(rows[3]));
 assert.equal(marks.get(rows[4]),undefined);
});
test('entry wait stays out of the source and does not shift script paths',()=>{
 const rows=[['d','0'],['n','1'],['d','2'],['d','3']];
 const input={cues:[[1,'Talk_01_M'],[3,null]],timing:{1:0,2:2800},join:[2],lead:1600,musicDelay:300};
 const {projected,marks,beats}=prepareTimeline(rows,input);
 assert.equal(projected.length,5);assert.equal(rows.length,4);
 assert.equal(projected[2],rows[1]);assert.equal(projected[1][0],'fx');
 assert.deepEqual(beats.get(projected[1]),{ms:1600,musicDelay:300,virtual:true});
 assert.equal(marks.get(projected[1]).clip,'Idle_01');
 assert.equal(beats.get(rows[1]).ms,0);
 assert.equal(beats.get(rows[2]).join,true);
 assert.equal(marks.get(rows[1]),marks.get(rows[2]));assert.ok(!marks.has(rows[3]));
});
test('a single timed block may occupy a gap between ordinary lines',()=>{
 const rows=[['d','0'],['d','1']];
 const input={cues:[],silent:{at:1,events:[[0,'Idle_01'],[260,'Talk_01_M'],[1060,null]]}};
 const {projected,marks,beats}=prepareTimeline(rows,input);
 assert.deepEqual(projected.map(row=>marks.get(row)?.clip),[undefined,'Idle_01','Talk_01_M',undefined]);
 assert.deepEqual(projected.map(row=>beats.get(row)?.ms),[undefined,260,800,undefined]);
});
test('choosing either sub-branch preserves the common action on rejoin',()=>{
 const a=['n','a'],b=['n','b'],rows=[['n','0'],['q',[['a',[a]],['b',[b]]]],['n','2'],['n','3']];
 const cues=[[0,'Talk_01_M'],['1/0/0','Talk_02_M'],['1/1/0','Talk_02_M'],[3,null]];
 const {marks,beats}=prepareTimeline(rows,{cues,timing:{'1/0/0':1200,'1/1/0':1900},join:[2]});
 assert.equal(marks.get(rows[2]).clip,'Talk_02_M');
 assert.equal(marks.get(rows[2]).carry,true);assert.equal(beats.get(rows[2]).join,true);
 assert.equal(beats.get(a).ms,1200);assert.equal(beats.get(b).ms,1900);
});
