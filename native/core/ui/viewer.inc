static void cycleLanguage(){
 language=language==1?0:language==0?2:1;cn=language==1;hall.language(language);config(true);
}
static const char* languageLabel(){
 return language==1?"中文优先":language==2?"韩配优先":"日配优先";
}
static void memPage(){
 rect(0,0,W,H,0xc0d4dfff);
 rect(W*.15f,0,W*.58f,H,0xffffff30,H*.47f);
 float left=W*.036f,cy=40;
 tool(left,cy,"back",[]{back();},cyan,56,38);
 textAt("场景选择",left+71,cy,18,navy);
 float w=min(1060.f,.88f*W),h=min(720.f,.79f*H),x=(W-w)*.5f,y=H*.54f-h*.5f;
 shadow(x,y+4,w,h,13);panel(x,y,w,h,white,12);
 textAt("记忆大厅",x+22,y+29,23);titleLine(x+22,y+43,92);
 textAt(to_string(hall.items().size())+" 个场景",x+130,y+29,14,muted);
 actionBtn(x+w-166,y+10,144,37,hasPicker()?"导入记忆大厅":"重新扫描",[]{chooseFolder(true);},cyan,16,"upload");
 rect(x,y+57,w,h-95,0xf1f8ffff);rule(x,y+57,w);
 searchBar(x+32,y+72,w-180,false,"搜索学生或模型编号");
 float a=x+w-138;
 panel(a,y+72,106,40,0xc4d9e9ff,5);panel(a+1,y+73,104,38,white,4);
 hit(a,y+72,106,40,[]{cycleLanguage();});
 textAt(languageLabel(),a+11,y+92,15,navy,0,73,false);symbol("down",a+92,y+92,13);
 float top=y+127,bottom=y+h-38,col=(w-74)*.5f;
 viewport(x+26,top,w-52,bottom-top);
 int n=0;
 for(int i=0;i<(int)hall.items().size();++i){
  const auto& v=hall.items()[i];
  if(!query.empty()&&!matchText(v.title+" "+v.stem+" "+v.fullName+" "+v.key+" "+v.speaker))continue;
  float x0=x+32+(n%2)*(col+10),b=top+81.6f*(n/2)-scroll;++n;
  if(b+76<top||b>=bottom)continue;
  bool over=hit(x0,b,col,71.6f,[i]{openViewer(i);});
  response(x0,b,col,71.6f);
  if(over)panel(x0-2,b-2,col+4,75.6f,cyan,9);
  card(x0,b,col,71.6f);
  panel(x0,b,6,71.6f,cyan,3);
  float right=x0+col-44;
  symbol("play",x0+col-27,b+36,17,blue);
  auto chip=[&](const string& name,float size){
   right-=size+6;panel(right,b+24,size,23,0xe9f6ffff,4);
   textAt(name,right+size*.5f,b+35,13.2f,0x317ba7ff,1,size-3);
  };
  if(v.voices&4)chip("韩",24);
  if(v.voices&1)chip("日",24);
  if(v.voices&2)chip("中",24);
  if(!v.music.empty()||v.bgm)chip("音乐",38);
  textAt(v.title,x0+23,b+25,18.5f,navy,0,max(90.f,right-x0-32));
  textAt(v.stem.empty()?v.key:v.stem,x0+23,b+50,13.2f,muted,0,max(90.f,right-x0-32),false);
  scaleUI();
 }
 viewport();
 limit=max(0.f,81.6f*((n+1)/2)-(bottom-top));scroll=min(scroll,limit);
 scrollBar(x+w-20,top,bottom-top-6,scroll,limit);
 if(n==0&&!query.empty())textAt("没有找到匹配的场景",W*.5f,(top+bottom)*.5f,18,muted,1);
 rule(x,bottom,w);textAt("轻触人物对话    ·    滑动或长按头顶摸摸",W*.5f,bottom+19,13,muted,1,0,false);
}

static string sourceName(string path){
 if(path.rfind("mem:",0)==0)path.erase(0,4);
 for(auto delimiter:{"%2F","%3A","%20"}){
  size_t pos=0;
  while((pos=path.find(delimiter,pos))!=string::npos)path.replace(pos,3,string(delimiter)=="%20"?" ":"/");
 }
 auto offset=path.find_last_of("/\\");
 return offset==string::npos||offset+1>=path.size()?path:path.substr(offset+1);
}
static void removeDialog(){
 if(removeRoot<0||removeRoot>=(int)roots.size()){closePopup();return;}
 float x=W*.5f-302,y=H*.5f-148;
 dialogFrame(x,y,604,296,"移除来源",true);
 textAt(sourceName(roots[removeRoot]),W*.5f,y+107,21,navy,1,544);
 textAt("此操作仅移除当前程序的引用，原始文件将保留。",W*.5f,y+153,17,muted,1,550,false);
 actionBtn(x+104,y+211,178,51,"取消",[]{closePopup();},white,20,"",9);
 actionBtn(x+322,y+211,178,51,"移除",[]{
  if(removeRoot>=0&&removeRoot<(int)roots.size())roots.erase(roots.begin()+removeRoot);
  removeRoot=-1;closePopup();config(true);reload();
 },yellow,20,"",9);
}
static void readingMenu(){
 float x=(W-620)*.5f,y=(H-323)*.5f;
 dialogFrame(x,y,620,323,viewer?"场景操作":"阅读操作",true);
 auto button=[&](int i,const string& label,const string& icon,function<void()> run){
  actionBtn(x+38+(i%2)*280,y+83+(i/2)*73,258,55,label,run,i==0?cyan:white,18,icon,9);
 };
 if(viewer)button(0,"选择其他场景","list",[]{leave();});
 else button(0,"对话记录","message",[]{openPanel(4);});
 button(1,"隐藏界面","eye",[]{closePopup();hideUI=true;});
 button(2,languageLabel(),"sound",[]{cycleLanguage();});
 button(3,"播放设置","gear",[]{openPanel(1);});
 button(4,"全屏","full",[]{fullscreen();closePopup();});
 button(5,viewer?"返回列表":"退出本话","back",[]{leave();});
}

static void openShelfItem(int i){
 if(i<0||i>=(int)db.books.size())return;
 selectTab(db.books[i].category);
 if(tab==1){chosen=i;mtFocus=true;return;}
 book=i;scroll=0;
 if(!db.books[i].volume&&db.books[i].episodes.size()==1)start(0);
}
static void resourcePage(){
 field4(0,0,W,H,0xf9fcffff,0xeeF8ffff,0xe0f3ffff,0xe9f7ffff);
 rect(W*.665f,0,W*.14f,H,0x72daff1c,H*.577f);
 float w=min(930.f,W*.90f),x=(W-w)*.5f,top=64.8f,r=x+w;
 viewport(0,top,W,H-top);
 float y=119-scroll;
 textAt("LOCAL FILES",x,y+6,13.4f,blue);textAt("资源管理",x,y+39,31);
 if(hasPicker()){
  actionBtn(r-443,y+7,160,49,"导入记忆大厅",[]{chooseFolder(true);},pale,17,"memory-icon");
  actionBtn(r-270,y+7,112,49,"导入文件夹",[]{chooseFolder(false);},white,17);
  actionBtn(r-145,y+7,145,49,"导入文件",[]{chooseFiles();},yellow,17,"upload");
 }else{
  actionBtn(r-328,y+7,160,49,"扫描记忆大厅",[]{chooseFolder(true);},pale,17,"memory-icon");
  actionBtn(r-155,y+7,155,49,"扫描 Library",[]{chooseFolder(false);},yellow,17,"repeat");
 }
 y+=88;
 hit(x,y-8,433,35,[]{rigInstall=!rigInstall;clearPortraits();config(true);});
 panel(x,y,18,18,rigInstall?blue:muted,3);
 if(rigInstall)symbol("check",x+9,y+9,15,white);else panel(x+1,y+1,16,16,white,2);
 textAt("读取动态立绘",x+26,y+9,14,navy,0,160,false);
 textAt("关闭后可减少内存占用，仍保留表情和动作",x+127,y+9,13,muted,0,485,false);
 y+=34;
 auto row=[&](const string& tag,const string& title,function<void()> run={},int compile=-1,int remove=-1){
  float h=77,a=y;y+=90;
  if(a+h<top||a>H)return;
  float rw=w-50;
  bool enabled=bool(run),over=enabled&&hit(x,a,rw,h,run);
  card(x,a,rw,h,over?pale:white,8);
  panel(x,a,7,h,enabled?cyan:0x7ce6d1ff,3);
  float avail=rw-(compile>=0?229:89);
  textAt(tag,x+29,a+23,13.5f,0x2582b9ff,0,avail);
  textAt(title,x+29,a+50,20,navy,0,avail);
  if(compile>=0)actionBtn(x+rw-199,a+18,151,40,"编译 .slstory",[compile]{exportBook(compile);},yellow,16);
  symbol(enabled?"arrow":"check",x+rw-28,a+38,enabled?16:25,navy);
  if(remove>=0){
   bool active=hit(r-43,a+10,43,57,[remove]{removeRoot=remove;openPanel(6);});
   symbol("close",r-20,a+38,15,active?blue:navy);
  }
 };
 auto fold=[&](const string& name,bool& open){
  if(y+37>=top&&y<H){
   hit(x,y,w-50,37,[target=&open]{*target=!*target;inertia=0;});
   symbol(open?"down":"play",x+18,y+17,13,0x3c7095ff);
   textAt(name,x+31,y+17,16,0x3c7095ff);
  }
  y+=53;
 };
 if(db.indexedEpisodes>0)row("记忆大厅 · 外部索引",to_string(db.indexedEpisodes)+" 话已关联");
 if(!hall.items().empty())row("记忆大厅 · 本地场景",to_string(hall.items().size())+" 个本地场景",[]{selectTab(4);});
 int official=0;
 map<string,vector<int>> packs;
 for(int i=0;i<(int)db.books.size();++i){
  auto& b=db.books[i];if(b.category==3)continue;
  official+=(int)b.episodes.size();packs[b.source].push_back(i);
 }
 if(official){
  row("官方剧情 · "+to_string(official)+" 话","进入选集",[]{
   for(auto& b:db.books)if(b.category!=3){selectTab(b.category);break;}
  });
  fold(to_string(packs.size())+" 个独立剧情文件",expanded);
  if(expanded)for(auto& it:packs){
   int n=0;for(int i:it.second)n+=(int)db.books[i].episodes.size();
   int first=it.second.front();
   row(string(names[db.books[first].category])+" · "+to_string(n)+" 话",sourceName(it.first),[first]{openShelfItem(first);});
  }
 }
 if(db.resources)row("资源目录 · "+to_string(db.resources)+" 个文件","共享资源");
 for(int i=0;i<(int)db.books.size();++i){
  auto& b=db.books[i];
  if(b.category!=3)continue;
  bool aa=b.subtitle=="AAP"||b.subtitle=="AAP2";
  row("二创 · "+to_string(b.episodes.size())+" 话 · "+b.subtitle,b.title,[i]{openShelfItem(i);},aa?i:-1);
 }
 if(!roots.empty()){
  fold("来源目录与文件  ·  "+to_string(roots.size()),showFolders);
  if(showFolders)for(int i=0;i<(int)roots.size();++i){
   auto& p=roots[i];
   row((p.rfind("mem:",0)==0?"记忆大厅  ·  ":"本地  ·  ")+sourceName(p),p,{},-1,i);
  }
  actionBtn(x,y,154,45,"刷新本地资源",[]{reload();},white,16,"repeat");y+=62;
 }
 limit=max(0.f,y+scroll+53-H);scroll=min(scroll,limit);viewport();
 scrollBar(W-15,top+10,H-top-22,scroll,limit);
 gradient(0,top,W,10,0x6587a115,0x6587a100);rect(0,0,W,top,white);
 bool over=hit(W*.043f,0,122,top,[]{back();});
 symbol("back",W*.068f,top*.5f,23,over?blue:navy);
 textAt("返回",W*.08f,top*.5f,16,over?blue:navy);
}