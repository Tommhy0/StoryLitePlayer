'use strict';
const Direction=(()=>{
 const clamp=(v,a,b)=>Math.max(a,Math.min(b,Number(v)||0));
 const coord=s=>String(s).replace(/[\[\]\s]/g,'').split(',').map(x=>clamp(x,-10000,10000));
 function inherit(fx){
  return {screens:fx.screens,menu:fx.menu,zoom:fx.zoom?.slice(0,3).concat(0),bgEffect:fx.bgEffect,popup:fx.popup,near:fx.near};
 }
 function apply(fx,line,prev,bgChanged){
  Object.assign(fx,inherit(prev),{popup:line.popup,bgEffect:line.bgEffect,near:undefined});
  if(bgChanged)fx.zoom=null;
  fx.shake=line.shake;
  if(line.zoom)fx.zoom=line.zoom;
  for(const [cmd,a,b,c,d] of line.cues||[]){
   switch(cmd){
    case 'wait':fx.wait=clamp((fx.wait||0)+Number(a),0,600000);break;
    case 'bgshake':fx.shake=true;break;
    case 'hidemenu':case 'showmenu':fx.menu=cmd==='showmenu';break;
    case 'fx':fx.touch=String(a).toLowerCase()==='aronatouch';break;
    case 'hit':(fx.hit??={})[a]=b;break;
    case 'zmc':{
     const [x,y]=coord(b);
     fx.zoom=[x,y||0,clamp(c,200,10000),/smooth|move/i.test(a)?clamp(d,0,60000):0];break;
    }
    case 'st':case 'stm':case 'str':{
     const [x,y]=coord(a);
     fx.screens=[...(fx.screens||[]).slice(-99),{align:cmd,x,y:y||0,speed:b,size:clamp(c||64,10,400),text:String(d||'')}];break;
    }
    case 'clearst':fx.screens=[];break;
   }
  }
 }
 // Only known formatting tokens create elements. All other input remains literal text.
 function rich(box,text){
  const tokens=String(text).split(/(\[(?:[0-9a-f]{6}(?:[0-9a-f]{2})?|-|size=[0-9]+|ruby=[^\]\n]+|\/size|\/ruby)\])/ig);
  if(tokens.length===1)return null;
  const state={color:[],size:[],ruby:[]},segments=[];
  let length=0;
  for(let i=0;i<tokens.length;i++){
   if(i%2){
    const t=tokens[i].slice(1,-1),k=t.toLowerCase();
    if(k==='-')state.color.pop();
    else if(k.startsWith('/'))state[k.slice(1)].pop();
    else if(k.startsWith('size='))state.size.push(clamp(t.slice(5),10,400));
    else if(k.startsWith('ruby='))state.ruby.push(t.slice(5));
    else state.color.push('#'+t);
   }else if(tokens[i]){
    const note=state.ruby.at(-1),wrap=document.createElement(note?'ruby':'span');
    if(state.size.length)wrap.style.fontSize=clamp(state.size.at(-1)/64,.4,4)+'em';
    if(state.color.length)wrap.style.color=state.color.at(-1);
    const a=document.createTextNode(tokens[i]),b=document.createElement('span');
    b.style.visibility='hidden';wrap.append(a,b);
    const rt=note?document.createElement('rt'):null;
    if(rt){rt.textContent=note;wrap.append(rt)}
    const chars=Array.from(tokens[i]);
    segments.push({a,b,rt,chars,start:length});length+=chars.length;box.append(wrap);
   }
  }
  return {length,draw(n){
   for(const {a,b,rt,chars,start} of segments){
    const i=clamp(n-start,0,chars.length);
    a.data=chars.slice(0,i).join('');b.textContent=chars.slice(i).join('');
    if(rt)rt.style.visibility=i?'visible':'hidden';
   }
  }};
 }
 const screen=document.getElementById('overlays'),popup=document.getElementById('cg'),touch=document.getElementById('touch'),
 tools=document.querySelector('#stage .tools'),weather=document.getElementById('weather'),bg=document.getElementById('backdrop');
 const painted=new Map();
 function setWeather(id,enabled){
  const mapped=window.effectNames?.[id]??id;
  const name=enabled&&id?typeof mapped==='object'?'scroll-'+id:String(mapped):'';
  if(name===weather.dataset.id)return;
  weather.dataset.id=name;weather.replaceChildren();weather.className='';bg.style.filter='';bg.style.animation='';
  for(const a of bg.getAnimations())if(a.id==='pan')a.cancel();
  if(!name)return;
  if(typeof mapped==='object'){
   const axis=mapped.Scroll==='Horizontal'?'X':'Y';
   const frame=n=>({transform:'scale(1.35) translate'+axis+'('+clamp(n/29.6,-12,12)+'%)'});
   bg.animate([frame(mapped.ScrollFrom),frame(mapped.ScrollTo)],{id:'pan',duration:clamp(mapped.ScrollTime,1,60000),fill:'forwards',easing:'ease-in-out'});return;
  }
  const url=media('effects/'+id);
  if(url){const image=new Image();image.src=url;weather.append(image);return}
  if(/filter_gray/i.test(name))bg.style.filter='grayscale(1)';
  else if(/filter_red/i.test(name))weather.className='red';
  else if(/wave/i.test(name))bg.style.animation='water 1.45s ease-in-out '+(/short/i.test(name)?1:'infinite');
  else if(/focusline/i.test(name))weather.className='focus-lines';
  else if(/flash|underfire|teleport/i.test(name))weather.className='flash';
  else if(/^BG_Fire$/i.test(name))weather.className='fire';
  else if(/noise/i.test(name))weather.className='noise';
  else if(/mist|sandstorm/i.test(name))weather.className='mist';
  else if(/scroll/i.test(name)){
   const [,axis,speed]=name.match(/scroll([ltrb])_([\d.]+)/i)||[];
   bg.style.setProperty('--dx',({L:'-8%',R:'8%'})[axis]||'0%');
   bg.style.setProperty('--dy',({T:'-8%',B:'8%'})[axis]||'0%');
   bg.style.animation='scrollBG '+(5/(Number(speed)||1))+'s linear infinite alternate';
  }else if(/rain|snow|cherry|dust|shining|ash|love|fireworks/i.test(name)){
   const rain=/rain/i.test(name),up=/love|dust|ash|fireworks/i.test(name);
   weather.className=rain?'rain':'particles';
   for(let i=0;i<(rain?48:25);i++){
    const el=document.createElement('i');
    el.textContent=rain?'':/love/i.test(name)?'♥':/shining|fireworks/i.test(name)?'✦':/cherry/i.test(name)?'❀':'●';
    el.style.color=/love|cherry/i.test(name)?'#ffbcd3':/ash_red/i.test(name)?'#ffa050':/black/i.test(name)?'#333':'white';
    el.style.left=(i*37%107)+'%';el.style.animationDelay=-(i*1.73%5)+'s';
    el.style.animationDuration=(rain?.6+(i%4)/14:4+i%5)+'s';
    if(up)el.style.animationDirection='reverse';weather.append(el);
   }
  }
 }
 function show(fx,skip,cfg){
  tools.classList.toggle('concealed',fx.menu===false);
  setWeather(fx.bgEffect,cfg.weather);
  const src=fx.popup?media('popups/'+fx.popup):'';
  if(src!==popup.dataset.src){
   popup.dataset.src=src;popup.replaceChildren();
   if(src){
    const img=new Image();img.alt='';img.src=src;popup.append(img);
    if(!skip&&cfg.trans)img.animate([{opacity:0,transform:'scale(.87)'},{opacity:1,transform:'scale(1.015)'},{transform:'scale(1)'}],300);
   }
  }
  touch.hidden=!fx.touch;
  const active=fx.screens||[];
  for(const [key,el] of painted)if(!active.includes(key)){el.remove();painted.delete(key)}
  for(const item of active)if(!painted.has(item)){
   const el=document.createElement('div');
   el.className=item.align;el.style.left=50+item.x/29.6+'%';el.style.top='calc(50% - '+item.y/29.6+'vw)';
   el.style.fontSize='clamp(12px,'+item.size/29.6+'vw,12vh)';
   if(!rich(el,item.text))el.textContent=item.text;
   screen.append(el);painted.set(item,el);
   if(!skip&&cfg.speed&&item.speed!=='instant'){
    if(item.speed==='serial')el.animate([{clipPath:'inset(0 100% 0 0)'},{clipPath:'inset(0 0 0 0)'}],{duration:Math.min(12000,cfg.speed*item.text.length),easing:'steps('+Math.max(1,item.text.length)+',end)'});
    else el.animate([{opacity:0},{opacity:1}],450);
   }
  }
 }
 function hit(host,kind){
  const el=document.createElement('i');el.className='impact';host.append(el);
  const times=/3$/.test(kind)?3:/2$/.test(kind)?2:1;
  const a=el.animate([{opacity:0,transform:'scale(.15)'},{opacity:1,offset:.15},{opacity:0,transform:'scale(1.35)'}],{duration:310,iterations:times});
  a.onfinish=()=>el.remove();
  host.animate([{filter:'brightness(2.3)'},{filter:'brightness(1)'}],260);
 }
 function reset(){show({},true,{});painted.clear();screen.replaceChildren()}
 return {apply,inherit,show,reset,rich,hit};
})();
