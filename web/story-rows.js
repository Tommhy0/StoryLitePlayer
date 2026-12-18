'use strict';
// Compatibility for the legacy official story/<id>.json blocks only. The same
// words in an authored graph, a reply label or a MomoTalk message are literal.
const StoryRows=(()=>{
 const gestures=new Map([
  ['点头','greeting'],['点点头','greeting'],['点头点头','greeting'],['鞠躬','greeting'],
  ['摇头','shake'],['摇摇头','shake'],['摇头摇头','shake'],['发抖','stiff'],['颤抖','stiff'],
  ['抖','stiff'],['抖抖','stiff'],['抽动','stiff'],['跳','jump'],['跳起','jump'],['跳跃','jump']
 ]);
 const performed=new Set(['踉跄','气得发抖','哆哆嗦嗦','突然起身','惊吓']);
 const emotes=new Map([
  ['眼前一亮','Twinkle'],['汗','Sweat'],['反应（惊）','Respond'],['灵光一闪','Bulb'],
  ['!','Exclaim'],['?','Question'],['?!','Surprise'],['音符♪','Music'],['叽叽喳喳','Chat'],
  ['……','Dot'],['脸红','Shy'],['沮丧','Upset']
 ]);
 function clean(t){
  return t.replace(/\[\/(?:tooltip|i)\]|\[i\]/gi,'').replace(/\[ruby＝/gi,'[ruby=');
 }
 // Older volumes filled an empty stage with a default centre portrait for
 // off-screen dialogue, even when the very same speaker had just fallen.
 function removeFallPlaceholder(raw){
  const fx=raw[7];
  if(raw[0]!=='d'||!fx?.exit||fx.who||fx.slots?.length!==1)return raw;
  const [i,key,,p,,entry,action,,lit]=fx.slots[0];
  if(i!==3||p!==3||!lit||entry||action||raw[4]!==key||!/^falldown[lr]$/i.test(fx.exit[key]))return raw;
  const row=raw.slice();row[7]={...fx,slots:[]};return row;
 }
 function row(raw){
  raw=removeFallPlaceholder(raw);
  const [kind,source,who,,key,,emotion,original={}]=raw;
  if(kind==='q'){
   const out=raw.slice();
   out[1]=source.map(([label,branch,...flags])=>[clean(label),prepare(branch),...flags]);
   return out;
  }
  if(kind==='fx')return raw;
  let text=clean(source),type=kind,fx=original;
  const teacher=kind==='d'&&who==='老师'&&!key&&!emotion&&!fx.who;
  const ns=kind==='n'&&/^\[ns\d+\s*\]\s*/i.exec(text);
  if(teacher||ns){
   if(ns)text=text.slice(ns[0].length);
   if(text.trim())return ['q',[[text,[]]],'',raw[3],'',raw[5],'',fx];
  }
  if(kind==='d')text=text.replace(/^(?:\d\d)?;(?=.)/,'');
  if(kind==='n'||kind==='d'){
   const slots=fx.slots||[];
   if(text.startsWith('[神态')){
    text=text.replace(/^\[神态[：:]([^\]]+)\]\s*/,(all,list)=>{
     const ids=list.split('、').map(name=>emotes.get(name));
     if(slots.length&&ids.length===slots.length&&ids.every(Boolean)&&slots.every(s=>!s[7])){
      fx={...fx,slots:slots.map((s,i)=>{const copy=s.slice();copy[7]=ids[i];return copy})};
     }
     return '';
    });
   }
   if(kind==='n'&&/^(?:画面|屏幕)(?:震动|摇晃|晃动)$/.test(unwrapped(text))){
    fx={...fx,shake:1};text='';
   }else if(text==='#clearST'||text==='#st;[0,0];instant;1;'){
    text='';
   }else if(text.includes('（')){
    // A standalone cue needs a real target. Never strip an arbitrary aside,
    // a teacher action ("点头" can be an option), or a line about falling.
    const i=fx.who?slots.findIndex(s=>s[0]===fx.who):key?slots.findIndex(s=>s[1]===key):slots.length===1?0:-1;
    const hasExit=Object.values(fx.exit||{}).some(v=>/^(?:d|falldown[lr])$/.test(v));
    text=text.replace(/（([^（）]{1,5})）/g,(all,name)=>{
     if((name==='倒下'||name==='晕倒')&&(hasExit||i>=0&&slots[i][6]))return '';
     if(i>=0&&slots[i][6]&&performed.has(name))return '';
     const action=gestures.get(name);
     if(!action||i<0)return all;
     if(!fx.slots[i][6]){
      const actors=fx.slots.slice();actors[i]=actors[i].slice();actors[i][6]=action;
      fx={...fx,slots:actors};
     }
     return '';
    });
   }
   if(!text.trim()){
    type='fx';text='';
    const exits=Object.values(fx.exit||{}),fall=cmd=>/^falldown(?:l|r|left|right)$|^fall$/.test(cmd);
    if(fx.wait==null&&(exits.length||fx.slots?.some(s=>s[6]||s[7]))&&!exits.some(fall)&&!fx.slots?.some(s=>fall(s[6])))
     fx={...fx,wait:Math.max(900,fx.t?.[1]||0,fx.zoom?.[3]||0)};
   }
  }
  if(type===kind&&text===source&&fx===original)return raw;
  const out=raw.slice();out[0]=type;out[1]=text;out[7]=fx;
  if(type==='fx')out[2]=out[4]=out[6]='';
  return out;
 }
 function unwrapped(text){
  return text.startsWith('（')&&text.endsWith('）')?text.slice(1,-1):text;
 }
 // Verified [s]/[ns] runs that lost even the speaker in early volumes.
 // Episode, zero-based row, option count, FNV-1a of the UTF-8 JSON array
 // of [kind,text,speaker] triples. Never guess from quotes or punctuation.
 const runs=[
    [73,55,1,2895240445], [558,65,2,2944632086], [562,41,2,1645158197],
    [562,45,2,1470328015], [562,53,2,4162720577], [563,10,1,2459033409],
    [573,3,1,2307112316], [573,5,1,2664606299], [573,17,1,2466247020],
    [573,21,2,1249381779], [574,24,1,3151761744], [597,10,1,3057378],
    [597,15,1,2732852902], [609,47,2,715612041], [642,50,2,214648355],
    [653,32,2,2606296304], [653,36,1,1913846479], [653,39,1,1684741458],
    [653,42,1,2721277531], [662,41,1,1406585244], [666,28,1,2249160555],
    [723,44,1,345203487], [723,50,1,1723754504], [726,41,1,4166610704],
    [726,48,1,2920862091], [726,50,1,1171394746], [726,52,1,2181284498],
    [726,63,1,692363780], [726,65,1,687337967], [726,68,1,1449579965],
    [726,70,1,2111446856], [726,72,1,1588523184], [726,74,3,2815613697],
    [726,79,3,470073498], [726,83,1,4166610704], [726,87,1,4004473610],
    [745,49,1,3331295955], [745,53,1,4068285085], [746,109,1,294901587],
    [747,27,2,1715923478], [747,139,1,521501520], [748,11,1,2512545790],
    [748,34,1,1105045203], [748,38,1,2571467184], [786,3,1,2183363719],
    [794,48,1,2562784545], [794,60,1,2067943057], [794,63,2,437886712],
    [809,12,2,2509220892], [843,29,1,1639142693], [843,33,2,3165600991],
    [859,17,2,116776712], [859,32,2,3332892675], [859,39,2,973232031],
    [859,65,1,2170039607], [859,67,1,2639647577], [859,70,1,3679101147],
    [859,74,1,2925410825], [859,76,1,616094368], [859,78,1,212316920],
    [915,59,1,941655071], [1007,66,1,1751339639], [1007,67,1,2102447866],
    [1088,57,1,4166610704], [1097,37,1,1045277367], [1097,49,1,885569615],
    [1097,52,1,2200543464], [1104,5,1,2071562774], [1122,13,1,2332169238],
    [1166,18,1,2918429700], [1166,22,1,2764508404], [1319,4,1,239328035],
    [1356,10,1,3490869562], [1359,81,1,2149335440], [1365,13,1,402980023],
    [1372,29,1,4075964876], [1382,17,1,436494618], [1382,21,1,1802583866],
    [1382,25,1,358347475], [1382,32,2,1158572496], [1385,36,1,2148324942],
    [1399,50,1,3379998637], [1963,19,2,1451848034],
 ];
 const encoder=new TextEncoder();
 function prepare(rows,episode){
  const result=rows.map(row);
  if(episode==null)return result;
  for(const [id,start,n,expected] of runs){
   if(id!==Number(episode)||start+n>rows.length)continue;
   const group=rows.slice(start,start+n);
   if(group.some(r=>typeof r[1]!=='string'||r[1].length>8192))continue;
   let hash=2166136261;
   for(const byte of encoder.encode(JSON.stringify(group.map(r=>r.slice(0,3)))))hash=Math.imul(hash^byte,16777619);
   if((hash>>>0)!==expected)continue;
   const opts=group.map(r=>[clean(r[1]).replace(/^\[ns\d+\s*\]\s*/i,''),[]]);
   const base=group[0];
   result[start]=['q',opts,'',base[3],'',base[5],'',base[7]];
   // Keep the old indices intact until the memorial timeline is attached.
   for(let j=1;j<n;j++)result[start+j]=['merged',''];
  }
  return result;
 }
 return {prepare};
})();
if(typeof module!=='undefined')module.exports=StoryRows;
