static void answers(bool=false){
 auto& f=db.frame;int n=(int)f.choices.size();
 if(!n)return;
 bool motion=!light&&answerFx;
 float w=min(660.f,W*.86f),font=clamp(W*.0152f,16.f,24.f);
 rect(0,0,W,H,fade(0x0c1e365c,motion?unit(age/.16f):1));
 float height=0;
 vector<Strings> rows;rows.reserve(n);
 for(auto& s:f.choices){
  auto v=wrap(s,font,w-60);if(v.empty())v.emplace_back("");
  height+=(v.size()*1.5f+1.72f)*font+15;rows.push_back(std::move(v));
 }
 height-=15;
 float top=H*.13f,bottom=H*.92f;
 contentLimit=max(0.f,height-(bottom-top));
 contentScroll=min(contentScroll,contentLimit);
 float y=top+max(0.f,(bottom-top-height)*.5f)-contentScroll;
 viewport(0,top-6,W,bottom-top+13);
 for(int i=0;i<n;i++){
  float h=(rows[i].size()*1.5f+1.72f)*font,x=(W-w)*.5f;
  float k=motion?ease((age-i*.045f)/.23f):1;
  if(n>6)k=motion?ease(age/.23f):1;
  bool picked=i==choice;float alpha=choice<0||picked?k:1-unit(pickTime/.18f);
  float py=y+(1-k)*17;
  if(py+h>=hotTop&&py<hotBottom&&k>0){
   bool hover=hit(x,py,w,h,[i]{selectAnswer(i);});
   response(x,py,w,h);
   if(picked&&motion)scaleUI(W*.5f,py+h*.5f,1-.04f*sinf(unit(pickTime/.2f)*3.14159f));
   if(picked)panel(x-4,py-5,w+8,h+10,0x91e8ff9f,12);
   shadow(x,py,w,h,8,0,alpha);
   Color bg=picked||hover?cyan:f.defaultChoice==i?yellow:white;
   panel(x,py,w,h,fade(bg,alpha),8);
   panel(x,py,6,h,fade(picked||f.defaultChoice==i?white:cyan,alpha),3);
   float m=py+h*.5f-(rows[i].size()-1)*.75f*font;
   for(auto& str:rows[i]){textAt(str,W*.5f,m,font,fade(navy,alpha),1,w-52);m+=font*1.5f;}
   if(picked&&motion){
    float p=unit(pickTime/.20f);
    rect(x+(w-60)*p,py+2,38,h-4,fade(white,(1-p)*.65f),20);
   }
   scaleUI();
  }
  y+=h+15;
 }
 viewport();
 scrollBar(W*.5f+w*.5f+8,top,bottom-top,contentScroll,contentLimit);
}
static void subtitles(const string& s){
 if(s.empty()||hideUI||currentMem<0)return;
 auto& item=hall.items()[currentMem];
 string who=(playing&&!db.frame.speaker.empty())?db.frame.speaker:item.speaker;
 if(playing&&db.frame.speaker.empty()&&!db.frame.text.empty())who.clear();
 float x=W*.12f,w=W-2*x,sz=20.6f,lh=32;
 auto lines=wrap(s,sz,w);
 int first=max(0,(int)lines.size()-10);
 float th=max(47.f,lh*(lines.size()-first)+12);
 float y=H-50.4f-th-(who.empty()?0:33),top=y-86.4f;
 gradient(0,top,W,(H-top)*.51f,0x0a123100,0x0a1231ad);
 gradient(0,top+(H-top)*.51f,W,(H-top)*.49f,0x0a1231ad,0x0a122dde);
 if(!who.empty()){
  panel(x,y+4,5,23,0x74e8ffff,2,5);
  textAt(who,x+18,y+16,24.5f,white,0,w-55);
  float left=x+36+min(length(who,24.5f),w-55);
  field4(left,y+16,x+w-left,1.3f,0xabdfffb5,0xabdfff00,0xabdfff00,0xabdfffb5);
  y+=33;
 }
 y+=12;
 for(int i=first;i<int(lines.size());++i){
  label(lines[i],x+1,y+2,sz,0x0a123da4);
  label(lines[i],x,y,sz,white);
  y+=lh;
 }
 if(playing){
  float a=W*.91f,b=H-68.f+2.5f*sinf(3*timer);
  tri(a-14,b,a,b,a-7,b+9,0x7feaffff);
 }
}
static void dialogue(){
 auto& f=db.frame;
 if(!f.choices.empty()){answers();return;}
 if(f.text.empty())return;
 if(f.kind=="s"){
  rect(0,0,W,H,0x10274285);
  float sz=clamp(W*.02f,20.f,32.f);
  auto rendered=wrap(f.text,sz,W*.76f);
  float cy=H*.5f-(rendered.size()-1)*.925f*sz;
  for(auto& s:rendered){
   textAt(s,W*.5f+1,cy+2,sz,0x142947c4,1,0,false);
   textAt(s,W*.5f,cy,sz,white,1,0,false);cy+=sz*1.85f;
  }
  return;
 }
 if(f.kind=="p"){
  float k=light?1:ease(age/.34f);
  float sz=clamp(W*.0215f,19.f,33.f),w=min(W*.95f,length(f.text,sz)+W*.08f+sz*2),y=H*.24f;
  rect(-14,y,w,sz*2.18f,fade(0x193e64e7,k),14);rect(0,y+sz*2.18f,w-14,3,fade(cyan,k));
  textAt(f.text,W*.08f-60*(1-k),y+sz*1.09f,sz,fade(white,k),0,w-W*.08f-32);return;
 }
 static Typeset layout;
 float w=min(W*.82f,1150.f),x=(W-w)*.5f;
 layout.layout(f.markup.empty()?f.text:f.markup,w-19);
 bool speaker=!f.speaker.empty();
 float cap=min(H*.49f,layout.height);
 float box=max(H*.31f,(speaker?51.4f:0)+cap+82.8f),y=H-box;
 gradient(0,y,W,box*.28f,0x0c1c3400,0x0c1c34ba);
 gradient(0,y+box*.28f,W,box*.33f,0x0c1c34ba,0x0c1e36e6);
 gradient(0,y+box*.61f,W,box*.2f,0x0c1e36e6,0x0c1e36fa);
 gradient(0,y+box*.81f,W,box*.19f,0x0c1e36fa,0x0b182eff);
 if(speaker){
  label(f.speaker,x+7.5f,y+52.4f,25,white,0,w-14,true);
  rule(x,y+88.7f,w,1,0xe5f5ff82);
 }
 float line=y+(speaker?105.9f:54.5f);
 int n=age>=duration()?999999:int(age*speed)+1;
 layout.paint(x+9.5f,line,n,cap);
 if(age>=duration()){
  float a=W*.93f,b=H-51+2.5f*sinf(timer*4.76f);
  tri(a-21.8f,b,a,b,a-10.9f,b+15.5f,cyan);
 }
}
static float pulse(const initializer_list<pair<float,float>>& keys,float t){
 auto prev=*keys.begin();
 for(auto k:keys){
  if(t<k.first)return prev.second+(k.second-prev.second)*unit((t-prev.first)/(k.first-prev.first));
  prev=k;
 }
 return prev.second;
}
// The mirrored track in web/stage.js uses 60 Hz ticks, vh and degrees.
struct FallPose {float tick,x,y,angle;};
static FallPose fallPose(float age){
 static constexpr FallPose keys[]={
  {0,0,0,0},{1,.5f,0,.2f},{4,4.5f,0,2.1f},{5,5.3f,0,3.1f},{9,6.9f,0,6.1f},
  {12,8,0,6.6f},{17,9.3f,0,6.9f},{22,9.7f,0,7},{25,8.8f,0,6.4f},
  {29,5.8f,0,4.4f},{33,2.7f,0,2},{36,1.6f,0,.6f},{40,1.3f,0,-.2f},{46,1,0,-.6f},
  {52,.9f,0,-1},{56,.9f,.6f,-1.7f},{60,.9f,2.7f,-2.6f},{63,.9f,5.7f,-3.1f},
  {65,.9f,8.4f,-3.4f},{67,.9f,12.5f,-3.5f},{69,.9f,19.4f,-1.7f},{71,.9f,29.7f,3.1f},
  {73,.9f,44.4f,9.6f},{74,.9f,53.5f,13.3f},{75,1.8f,67,17},{76,4.1f,86,20.6f},
  {78,10.8f,129,27},{81,17.2f,166,33},{107,17.2f,166,42}
 };
 float tick=age*107000.f/fallMs;
 FallPose a=keys[0];
 for(auto b:keys){
  if(tick<b.tick){
   float u=(tick-a.tick)/(b.tick-a.tick);
   return {tick,a.x+(b.x-a.x)*u,a.y+(b.y-a.y)*u,a.angle+(b.angle-a.angle)*u};
  }
  a=b;
 }
 return a;
}
static void drawActor(const Actor& a,int crowd,float dx,float dy,float age,bool exit,vector<EmotionAnchor>* marks=nullptr){
 bool motion=actions&&!light;
 int fall=fallDirection(exit?a.exit:a.action);
 if(age<0||(!motion&&(exit||fall))||(fall&&age*1000>=fallMs))return;
 auto pic=image(a.image);if(!pic.id)return;
 float angle=0;
 float t=motion?unit(age/.375f):1;t=t*t*(3-2*t);
 float base=crowd>2?.89f:crowd>1?.93f:1.f,floor=crowd>2?.02f:crowd>1?.01f:0;
 float h=H*base*a.height,w=h*pic.w/pic.h;
 float cx=W*(a.fromX+(a.x-a.fromX)*t),alpha=1;
 float l=cx-w*(.5f-a.origin)+dx,v=H*(1-floor)-h-H*a.lift*base+dy;
 if(motion){
  if(exit&&!fall){
   int dir=a.exit=="dl"||a.exit=="left"?-1:a.exit=="dr"||a.exit=="right"?1:0;
   float u=ease(age/(dir?.37f:.185f));
   if(u>=1)return;
   l+=dir*W*.43f*u;alpha=1-u;
  }else if(!exit&&!a.enter.empty()){
   int dir=a.enter=="left"?1:a.enter=="right"?-1:0;
   alpha=ease(age/(dir?.42f:.235f));l+=dir*W*.45f*(1-alpha);
  }
  if(a.action=="jump"||a.action=="hophop"){
   float p=age/(a.action=="jump"?.333f:.65f);
   if(a.action=="hophop")p=p<=.51f?p/.51f:(p-.51f)/.49f;
   v+=H*.01f*pulse({{0.f,0.f},{.15f,-4.08f},{.4f,-4.45f},{.75f,-.7f},{1.f,0.f}},p);
  }
  if(a.action=="greeting"||a.action=="nod")v+=H*.01f*pulse({{0.f,0.f},{.21f,5.86f},{.46f,6.94f},{.53f,6.94f},{.84f,.42f},{1.f,0.f}},age/.717f);
  if(a.action=="shake")l+=H*.01f*pulse({{0.f,0.f},{1.f,-2.78f},{2.f,2.78f},{3.f,-.69f},{4.f,.69f},{5.f,-.35f},{6.f,.35f},{7.f,0.f}},age*7/.483f);
  if(a.action=="stiff"&&age<.783f)l-=sinf(age*64.2f)*H*.0049f;
  if(fall){
   auto p=fallPose(age);
   l+=fall*H*.01f*p.x;v+=H*.01f*p.y;angle=fall*p.angle;
  }
  if(a.action=="surprise")v-=sinf(unit(age*3)*3.14f)*28;
 }
 if(a.shape=="close")v-=H*.07f;
 float k=a.shape=="near"?1.17f:a.shape=="far"?.87f:1.f;
 l-=w*(k-1)*.5f;v-=h*((k-1)*.35f-(k>1?.01f:0));h*=k;w*=k;
 Color tint=fade(a.shape=="black"?0x000000ff:a.shape=="sig"?0x87cdfff0:a.lit?white:0x9c9da0ff,alpha);
 // Rotate the full mesh or both the base and the face around the same pivot.
 if(angle)scaleUI(l+w*.5f,v+h*.5f,1,angle);
 if(!portrait(a,l,v,w,h,tint,timer,(exit&&!fall)||light||!animated||!rigInstall)){
  paint(pic,l,v,w,h,tint);
  if(!a.patch.empty())paint(image(a.patch),l+a.px*w,v+a.py*h,a.pw*w,a.ph*h,tint);
 }
 if(angle)scaleUI();
 if(marks)marks->push_back({&a,l,v,w,h,age,alpha,angle});
}
static void stage(float dt){
 auto& f=db.frame;
 rect(0,0,W,H,0x0e2033ff);
 float dx=0,dy=0;
 if(f.shake&&cameraFx&&!light){float a=16*unit(1-age*1.8f);dx=sinf(age*65)*a;dy=cosf(age*48)*a;}
 float z=1,k=f.zoomMs?ease(age*1000/f.zoomMs):1;
 z+=(f.zoom-1)*k;
 float x=dx+W*f.zoomX*k,y=dy+W*f.zoomY*k,skew=0;
 if(!light&&cameraFx)moveBackground(f,age,z,x,y,skew);
 auto bg=f.bg.empty()&&f.kind=="s"?uiImage(6):image(f.bg);
 if(bg.id||f.bg.empty())trans=unit(trans+dt*1000/max(1,f.transitionMs));
 if(light||!fadeBG||oldBG.empty()||f.transition=="none")trans=1;
 if(trans<1)cover(oldBG,0,0,W,H);
 if(bg.id){
  float u=ease(trans);auto& tr=f.transition;
  bool wipe=trans<1&&(tr=="left"||tr=="right"||tr=="up"||tr=="down");
  if(wipe){
   bool horiz=tr=="left"||tr=="right";
   clip(tr=="left"?W*(1-u):0,tr=="up"?H*(1-u):0,horiz?std::max(1.f,W*u):W,horiz?H:std::max(1.f,H*u));
  }
  if(skew)paint(bg,(W-W*z)/2+x,(H-H*z)/2+y,W*z,H*z,fade(white,wipe?1:u),true,skew);
  else fillArea(bg,(W-W*z)/2+x,(H-H*z)/2+y,W*z,H*z,.5f,.44f,fade(white,wipe?1:u));
  if(wipe)clip();
 }
 if(trans>=1)oldBG.clear();
 int num=int(f.actors.size());
 if(age*1000<fallMs)for(auto& a:leaving)drawActor(a,oldCount,dx,dy,age,true);
 static vector<EmotionAnchor> marks;
 marks.clear();
 for(auto& a:f.actors)drawActor(a,num,dx,dy,age-(actions&&!light?a.enterDelay:0),false,actions?&marks:nullptr);
 emotions(db,marks);
 screenFX(f,age,timer,particles&&!light);
 if(!f.transition.empty()&&trans<1){
  auto& tx=f.transition;
  if(tx=="tiles"){
   for(int j=0;j<8;j++)for(int i=0;i<15;i++){
    float t=unit(1+(i+j)*.045f-trans*2),w=W/15,h=H/8;
    rect((i+.5f-.5f*t)*w,(j+.5f-.5f*t)*h,t*w,t*h,0x101e2fff);
   }
  }else if(tx=="circle"){
   float d=hypotf(W,H),r=1+d*trans*.5f;disc(W*.5f,H*.5f,d,0x101e2fff,d-r);
  }else if(tx.find("White")!=string::npos||tx.find("white")!=string::npos)rect(0,0,W,H,fade(white,1-trans));
  else if(tx=="fade"||tx.find("Black")!=string::npos||tx.find("black")!=string::npos)rect(0,0,W,H,fade(0x000000ff,1-trans));
 }
 if(!hideUI)dialogue();
}
static void playView(float dt){
 auto& f=db.frame;
 if(hall.active()){
  rect(0,0,W,H,0x0d1e30ff);hall.draw(dt,W,H);
  auto voice=hall.voice();if(!voice.empty())audio::voice(voice);
  subtitles(playing&&!f.text.empty()?f.text:hall.subtitle());
  if(playing&&!hideUI&&!f.choices.empty())answers();
 }else if(playing&&f.kind=="chat"){
  momo(true);return;
 }else if(playing)stage(dt);
 if(hideUI)return;
 if(viewer){
  gradient(0,0,W,114,0x0d163768,0x0d163700);
  float left=W*.036f,cy=45.2f;
  tool(left,cy,"back",[]{leave();},cyan,54,38);
  auto& v=hall.items()[currentMem];
  textAt(v.title,left+71,cy+1,18,0x20273d83,0,W-370);
  textAt(v.title,left+71,cy,18,white,0,W-370);
  float x=W-left-44;
  tool(x,cy,"eye",[]{hideUI=true;});
  tool(x-58,cy,silent?"mute":"sound",[]{silent=!silent;syncAudio();config(true);});
  tool(x-116,cy,"list",[]{openPanel(7);});
  return;
 }
 if(f.menu){
  float x=W*.974f-44,cy=43.6f;
  tool(W*.026f,cy,"back",[]{leave();},cyan);
  tool(x,cy,"full",[]{fullscreen();});
  tool(x-54,cy,"sliders",[]{autoRun=false;openPanel(1);});
  tool(x-108,cy,silent?"mute":"sound",[]{silent=!silent;syncAudio();config(true);});
  actionBtn(x-188,cy-20,70,40,"自动",[]{autoRun=!autoRun;},autoRun?yellow:white,16.6f,"",7);
  tool(x-242,cy,"prev",[]{previous();},logLines.size()>1?white:0xc2ccd7b8);
 }
 rect(0,H-3,W*unit(f.progress),3,cyan);
}
