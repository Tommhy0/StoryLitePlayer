'use strict';
// Legacy volumes collapsed some cast changes into an exit keyed by portrait.
// Only reconstruct verified snapshots. No cast or dialogue from assets is stored.
// Keep in sync with native/core/fall_fixes.inc.
const FallFixes=(()=>{
 // Episode, row, FNV-1a, background already changed, music (-1 inherit, 0 stop),
 // number of preceding sounds, [slot, sorted fall key, face, signed position].
 const records=[
  [169,99,2126802193,true,-1,8,[[3,0,"00",-3]]],
  [182,57,2561608846,false,-1,4,[[1,0,"default",-1],[3,0,"default",-3],[5,0,"default",5]]],
  [183,71,1099033687,false,-1,3,[[1,0,"default",-1],[3,0,"default",-3],[5,0,"default",5]]],
  [190,63,432344532,false,-1,1,[[3,0,"06",-3]]],
  [193,29,1856531876,false,-1,1,[[3,0,"99",-3]]],
  [203,51,2579425038,false,-1,2,[[1,0,"default",-1],[5,0,"default",5]]],
  [207,91,1382373588,true,-1,4,[[1,0,"default",-1],[5,0,"default",5]]],
  [254,15,2415007945,false,-1,1,[[3,0,"06",-3]]],
  [285,26,1208744532,true,-1,9,[[1,1,"default",-1],[5,1,"default",-5],[3,0,"default",3]]],
  [292,48,3909690935,false,0,7,[[3,0,"06",3]]],
  [688,13,893302336,false,0,2,[[2,0,"00",-2],[4,1,"00",4]]],
  [749,72,21731491,true,-1,5,[[2,1,"06",-2],[4,0,"06",4]]],
  [1236,80,2747859684,false,-1,3,[[5,0,"09",4]]],
  [1389,38,1523898925,false,-1,4,[[5,0,"08",3]]],
  [1417,13,1937332776,false,0,3,[[3,0,"04",-3]]],
  [1418,2,2376872919,false,-1,2,[[1,0,"06",-1],[5,0,"01",5]]],
  [1497,8,4043581483,false,-1,1,[[2,0,"00",-2],[4,0,"00",4]]],
  [1514,46,1546559675,false,-1,2,[[2,0,"08",-2],[4,0,"04",4]]],
  [1643,26,1930838230,false,0,2,[[2,0,"04",-2],[4,0,"04",4]]],
  [1724,60,3758952032,false,-1,2,[[1,2,"04",1],[3,1,"06",-3],[5,0,"11",-5]]],
  [1796,30,2190416913,false,-1,4,[[4,0,"06",-4],[2,0,"04",2]]],
  [1797,28,529882457,false,-1,3,[[1,0,"default",1],[3,0,"default",-3],[5,0,"default",5]]],
  [1811,2,2031547117,false,-1,1,[[2,0,"07",-2],[4,1,"99",-4]]],
  [1834,108,372192814,false,-1,1,[[5,0,"21",3]]],
  [1840,46,1505968601,false,-1,2,[[3,0,"10",-3]]],
  [1865,0,346862952,true,-1,4,[[1,0,"05",1],[3,1,"06",-3],[5,0,"07",5]]],
 ];
 const leads=new WeakMap(),encoder=new TextEncoder();
 function prepare(source,rows,episode,fallMs){
  const record=records.find(r=>r[0]===Number(episode));
  if(!record)return;
  const [,index,expected,changed,music,count,cast]=record;
  const raw=source[index],prev=source[index-1],fx=raw?.[7];
  if(!fx?.exit||!Array.isArray(fx.se))return;
  const exits=Object.entries(fx.exit).sort(([a],[b])=>a<b?-1:a>b?1:0);
  const signature=JSON.stringify([raw.slice(0,7),exits,fx.slots||[],fx.se,
   prev?.[3]||'',prev?.[5]??0,prev?.[7]?.slots||[]]);
  if(signature.length>65536)return;
  let hash=2166136261;
  for(const byte of encoder.encode(signature))hash=Math.imul(hash^byte,16777619);
  if((hash>>>0)!==expected)return;
  const keys=exits.filter(([,v])=>/^falldown[lr]$/.test(v)).map(([k])=>k);
  if(cast.some(([,k])=>!keys[k]))return;
  const slots=cast.map(([i,k,face,p])=>[i,keys[k],face,Math.abs(p),'','',p<0?'falldownl':'falldownr','',1]);
  const base=changed||!prev?raw:prev;
  const lead={slots,wait:fallMs,se:[]};
  const row=rows[index].slice();
  const next=row[7]={...row[7],exit:{...fx.exit},se:[]};
  for(const key of keys)delete next.exit[key];
  fx.se.forEach((s,i)=>(i<count&&!s[0].startsWith('SFX_Emoticon_')?lead:next).se.push(s));
  if(fx.shake){lead.shake=fx.shake;delete next.shake}
  if(base[7]?.bgEffect)lead.bgEffect=base[7].bgEffect;
  if(base[7]?.zoom)lead.zoom=base[7].zoom;
  // Retain the original array indices for BondStage.prepare. Insert the
  // missing beat only after the timeline has been attached to its rows.
  rows[index]=row;
  leads.set(row,['fx','','',base[3],'',music===0?0:prev?.[5]??raw[5],'',lead]);
 }
 function expand(rows){
  return rows.flatMap(row=>leads.has(row)?[leads.get(row),row]:[row]);
 }
 return {prepare,expand};
})();
if(typeof module!=='undefined')module.exports=FallFixes;
