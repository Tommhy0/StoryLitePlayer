static void toggle(float cx,float cy,bool enabled,float w=52,float h=28){
 panel(cx-w*.5f,cy-h*.5f,w,h,enabled?0x53d3ffff:0xc0d1ddff,h*.5f);
 panel(cx-w*.5f+1,cy-h*.5f+1,w-2,h-2,enabled?cyan:0xd5e0e7ff,h*.5f);
 float knob=cx+(enabled?1:-1)*(w-h)*.5f;
 disc(knob,cy+1,h*.5f-1.2f,0x34506c38);
 panel(knob-h*.5f+2,cy-h*.5f+2,h-4,h-4,white,h*.5f);
}
static void dialogFrame(float x,float y,float w,float h,const string& title,bool compact=false){
 float header=compact?58:65;
 hit(0,0,W,H,[]{closePopup();});
 hit(x,y,w,h,[]{});
 shadow(x,y+3,w,h,12);
 panel(x,y,w,h,0xf4f7f9f9,11);
 auto t=uiImage(4);if(t.id)panel(x,y,min(w*.54f,header*1.93f*t.w/t.h),header*1.93f,white,10,0,t);
 t=uiImage(5);
 if(t.id){
  float width=min(w*.72f,170.f*t.w/t.h),th=width*t.h/t.w;
  panel(x+w-width,y+h-th,width,th,white,10,0,t);
 }
 float sz=compact?21.f:25.6f,cy=y+header*.5f,cx=x+w*.5f;
 textAt(title,cx,cy-1,sz,navy,1,w-130);
 titleLine(cx-33,cy+sz*.67f,66);
 rule(x+1,y+header,w-2,1.5f,0xc3dae7ff);
 bool active=hit(x+w-63,y+4,57,header-8,[]{closePopup();});
 symbol("close",x+w-35,cy,compact?23.f:27.5f,active?blue:navy);
}
static void settingsPage(){
 float w=800,h=534,x=(W-w)*.5f,y=(H-h)*.5f;
 dialogFrame(x,y,w,h,"播放设置");
 float l=x+29,top=y+94,sw=742,sh=411;
 shadow(l,top,sw,sh,4,0,.44f);
 panel(l,top,sw,sh,0xbcd6e9ff,4);
 panel(l+1,top+1,sw-2,sh-2,white,3);
 rect(l+1,top+1,155,sh-2,0xc6ebffff);
 const char* names[]={"演出","声音","阅读操作"};
 for(int j=0;j<(playing?3:2);++j){
  float py=top+1+70*j;
  bool hover=hit(l+1,py,155,70,[j]{if(j==2){openPanel(7);return;}settingPage=j;overlayScroll=0;inertia=0;});
  if(j==settingPage||hover)rect(l+1,py,155,70,hover&&j!=settingPage?pale:white);
  rule(l+1,py+70,155);
  textAt(names[j],l+78,py+35,20,navy,1);
 }
 float left=l+168,cy=top+13,bottom=cy+385;
 panel(left,cy,561,385,0xf2f4f5ff,5);
 viewport(left,cy,561,385);
 float rowY=cy-overlayScroll;
 auto row=[&](const string& name,bool* value=nullptr,int channel=-1,const string& sub=""){
  float y=rowY;rowY+=60;
  if(y+60<cy||y>bottom)return;
  float a=left+18,m=y+30;
  rule(a,y+59,525,1.3f,0xdde5e8ff);
  rule(a,m-11,3,22,cyan);
  textAt(name,a+12,m-(sub.empty()?0:8),17,navy,0,178);
  if(!sub.empty())textAt(sub,a+12,m+12,12.6f,0x55718fff,0,280,false);
  if(value){
   bool v=*value;
   hit(a,y,525,60,[value]{
    *value=!*value;
    if(value==&landingMusic&&!playing){
     if(viewer&&currentMem>=0)modelMusic(hall.items()[currentMem],true);
     else homeMusic();
    }
    if(value==&light||value==&animated)clearPortraits();
    syncAudio();config(true);
   });
   toggle(left+514,m,v);
  }else if(channel>=0){
   float pos=channel==4?(instantText?1.f:unit((65.f-1000.f/speed)/54.f)):vol[channel];
   float sx=a+214,track=209.5f,knob=sx+pos*track;
   if(m>=cy&&m<=bottom)faders.push_back({sx,m,track,channel});
   if(hit(sx-18,m-22,track+36,44,[]{}))panel(sx-12,m-13,track+24,26,0x72daff23,13);
   panel(sx,m-3,track,6,0xcdd7dfff,3);
   disc(sx,m,10,0xcfd7ddff);disc(sx+track,m,10,0xcfd7ddff);
   disc(knob,m+1,14,0x7291a42f);disc(knob,m+.5f,11.5f,0x3baccaab);disc(knob,m,10.6f,cyan);
   string info=channel==4?(instantText?"即时":to_string(speed)+" 字/秒"):to_string(int(pos*100+.5f))+"%";
   textAt(info,a+525,m,14,0x496585ff,2,88);
  }else{
   hit(a,y,525,60,[]{if(light){notify("关闭低负载模式后可切换帧率");return;}fps=fps==60?30:60;config(true);});
   textAt(light?"30 FPS":to_string(fps)+" FPS",a+525,m,16,0x3975a3ff,2);
  }
 };
 if(settingPage==0){
  row("文字速度",nullptr,4);
  row("选项动效",&answerFx);row("人物动作与表情符号",&actions);row("动态立绘与眨眼",&animated);
  row("背景转场",&fadeBG);row("镜头平移与震动",&cameraFx);row("环境特效",&particles);
  row("点击动效",&tapFx);row("低负载模式",&light,-1,"限制至 30 FPS，精简动态演出");
  row("帧率上限",nullptr,-1,light?"由低负载模式控制":"点按切换 30 / 60 FPS");
 }else{
  row("大厅音乐",&landingMusic,-1,db.lobbyMusic.empty()?"缺少 music/12.ogg":"Shooting Stars");
  row("大厅音量",nullptr,3);row("剧情音乐",nullptr,0);row("剧情音效",nullptr,1);
  row("全部静音",&silent);row("语音音量",nullptr,2);
 }
 viewport();
 overlayLimit=max(0.f,rowY+overlayScroll-bottom);overlayScroll=min(overlayScroll,overlayLimit);
 scrollBar(left+553,cy,385,overlayScroll,overlayLimit);
}
static void castPage(){
 float w=680,h=498.2f,x=(W-w)*.5f,y=(H-h)*.5f;
 dialogFrame(x,y,w,h,"出场角色",true);
 textAt(castHeading,x+22,y+87,16,navy,0,w-182);
 textAt("显示 NPC",x+w-74,y+87,14,navy,2);
 hit(x+w-151,y+62,141,47,[]{npc=!npc;overlayScroll=0;config(true);});
 toggle(x+w-42,y+87,npc,42,24);
 float l=x+19,top=y+116.5f,bottom=top+339.6f;
 panel(l,top,642,339.6f,0xbfd4e3ff,7);panel(l+1,top+1,640,337.6f,0xe7eff5ee,6);
 viewport(l,top,642,339.6f);
 int total=0;float q=top+15-overlayScroll;
 for(auto& group:vector<pair<string,string>>{{"student","学生"},{"satellite","卫星角色"},{"other","其他角色"},{"npc","NPC"}}){
  if(!npc&&group.first=="npc")continue;
  int n=0;for(auto& p:people)if(p.group==group.first)n++;
  if(!n)continue;
  if(q<bottom&&q+25>top){
   rect(l+15,q,3,19,cyan);
   textAt(group.second+"  "+to_string(n),l+27,q+9,14.8f,navy);
  }
  q+=26;
  int j=0;
  for(auto& p:people)if(p.group==group.first){
   float a=l+15+(j%3)*206,b=q+(j/3)*59;
   if(b<bottom&&b+52>top){
    panel(a,b,199,52,0xcddde7ff,6);panel(a+1,b+1,197,50,white,5);
    portraitCircle(p.image,p.name,a+27,b+26,36);
    textAt(p.name,a+53,b+26,14.7f,navy,0,castEpisodes>1?88:136);
    if(castEpisodes>1)textAt(to_string(p.count)+" 话",a+190,b+26,12.3f,muted,2,42,false);
   }
   ++j;
  }
  q+=59*((n+2)/3)+12;total+=n;
 }
 if(!total)textAt(loadingCast?"正在读取出场名单…":"暂无出场记录",W*.5f,top+168,17,muted,1);
 viewport();
 overlayLimit=max(0.f,q+overlayScroll-bottom);overlayScroll=min(overlayScroll,overlayLimit);
 scrollBar(l+634,top+7,325,overlayScroll,overlayLimit);
 textAt("显示 "+to_string(total)+" 人 · 共 "+to_string(castEpisodes)+" 话",x+21,y+h-21,13,muted,0,400,false);
 textAt("包含所有选项分支",x+w-21,y+h-21,13,muted,2,200,false);
}
static void logPage(){
 float w=780,h=540,x=(W-w)*.5f,y=(H-h)*.5f;
 dialogFrame(x,y,w,h,"对话记录");
 float top=y+82,bottom=y+h-25,py=bottom+overlayScroll;
 viewport(x+20,top,w-40,bottom-top);
 for(auto it=logLines.rbegin();it!=logLines.rend();++it){
  auto lines=wrap(*it,19,w-100);float entry=20+lines.size()*28;
  py-=entry+10;
  if(py<bottom&&py+entry>=top){
   panel(x+25,py,w-50,entry,white,8);
   rect(x+27,py+9,4,entry-18,cyan);
   for(int j=0;j<(int)lines.size();++j)label(lines[j],x+47,py+12+28*j,19,navy,0,w-94);
  }
 }
 viewport();overlayLimit=max(0.f,top-py+overlayScroll);
 if(logLines.empty())textAt("暂无对话记录",W*.5f,H*.5f,18,muted,1);
}
static void options(){
 rect(0,0,W,H,fade(modal==1?0x00000088:0x0a203a9e,light?1:ease(optionAge/.15f)));
 float k=light?1:ease(optionAge/.167f);
 scaleUI(W*.5f,H*.5f,.93f+.07f*k);
 if(modal==3)castPage();
 else if(modal==4)logPage();
 else if(modal==5)searchKeyboard();
 else if(modal==6)removeDialog();
 else if(modal==7)readingMenu();
 else settingsPage();
 scaleUI();
}