static void tool(float x,float cy,const string& icon,function<void()> run,Color bg=white,float w=44,float h=40){
 bool hover=hit(x,cy-h*.55f,w,h*1.1f,std::move(run));
 response(x,cy-h*.55f,w,h*1.1f);
 card(x,cy-h*.5f,w,h,hover&&bg==white?pale:bg,5.4f,h*.17633f);
 symbol(icon,x+w*.5f,cy,22.95f);scaleUI();
}
static void actionBtn(float x,float y,float w,float h,const string& text,function<void()> run,Color color=white,float sz=17,const string& icon="",float lean=0){
 bool hover=hit(x,y,w,h,std::move(run));
 response(x,y,w,h);
 badge(x,y,w,h,hover&&color==white?pale:color,lean);
 float q=icon.empty()?0:sz*1.55f;
 if(q)symbol(icon,x+w*.5f-(min(w-q-16,length(text,sz))+q)*.5f+sz*.62f,y+h*.5f,sz*1.23f);
 textAt(text,x+(w+q)*.5f,y+h*.5f,sz,navy,1,w-14-q);scaleUI();
}
static void castButton(float x,float y,int b,int e=-1,int count=1,Color color=0x6685a0ff){
 bool hover=hit(x-21,y-21,42,42,[=]{roster(b,e,count);});
 if(hover)disc(x,y,18,0x72daff58);
 symbol("people",x,y,21,hover?blue:color);
}
static void go(float x,float cy,bool play,bool single=false,bool straight=false,float w=56.3f){
 badge(x,cy-19.1f,w,38.2f,single?yellow:cyan,straight?6.7f:15.4f);
 symbol(play?"play":"arrow",x+w*.5f,cy,20);
}
static void episodeTile(float x,float y,float w,int bi,int ep,bool independent=false){
 auto& v=db.books[bi];bool alone=ep<0;
 float h=independent?82.f:67.f,cy=y+h*.5f;
 if(y>=hotBottom||y+h<=hotTop)return;
 bool hover=hit(x,y,w,h,[=]{
  inertia=0;
  if(alone){
   savedScroll=scroll;book=bi;scroll=0;arrival=0;
   if(db.books[bi].episodes.size()==1){scroll=savedScroll;start(0);}
  }else start(ep);
 });
 float l=x-(hover?3:0);
 response(x,y,w,h);
 if(hover)panel(l-2,y-2,w+4,h+4,cyan,9);
 card(l,y,w,h);
 panel(l,y,6,h,cyan,3);rect(l+3,y,3,h,cyan);
 float tw=min(W*.044f,68.f),left=l+w*(independent?.057f:.033f),right=l+w-w*(independent?.055f:.04f)-tw;
 string tag,title;
 if(alone){
  tag=v.subtitle;
  if(tag.find("SLStory")!=string::npos)tag="SLSTORY";
  tag+=" · "+to_string(v.episodes.size())+" 话";title=v.title;
 }else{
  auto& a=v.episodes[ep];tag=a.subtitle;title=a.title;
  if(title.empty())title=tag;
 }
 textAt(tag,left,cy-11,13.1f,0x31739fff,0,right-left-56);
 textAt(title,left,cy+9,clamp(W*.0133f,16.f,20.f),navy,0,right-left-56);
 go(right,cy,!alone||v.episodes.size()==1,false,true,tw);scaleUI();
 castButton(right-25,cy,bi,ep);
}
static void headerView(){
 float h=58.32f,x=W*.033f,cy=h*.5f;
 gradient(0,h,W,5,0x25436337,0x25436300);
 rect(0,0,W,h,white);
 auto t=uiImage(8);
 if(t.id){
  clip(0,0,4*h,h);paint(t,0,0,h*1.92f*t.w/t.h,h*1.92f);
  field4(3*h,0,h,h,0xffffff00,white,white,0xffffff00);clip();
 }
 if(book>=0){tool(x,cy,"back",[]{back();},cyan);x+=56;}
 string title=names[tab];
 if(mapped()&&book<0)title+=part?" · 第二部":" · 第一部";
 float sz=clamp(W*.0215f,21.f,26.28f);
 textAt(title,x,cy-1,sz,navy,0,440);
 titleLine(x+1,cy+18,length(title,sz)*.916f);
 x=W-W*.033f-44;
 tool(x,cy,"full",[]{fullscreen();});x-=56;
 tool(x,cy,"gear",[]{openPanel(1);});x-=56;
 tool(x,cy,"upload",[]{savedLibrary=scroll;scroll=0;inShelf=true;expanded=false;inertia=0;});
 if(!tab&&!visible.empty()&&all_of(visible.begin(),visible.end(),[](int b){return db.books[b].volume;})){
  x-=127.6f;
  actionBtn(x,cy-20,115.6f,40,mapMode?"简约列表":"主线地图",[]{
   mapMode=!mapMode;arrival=0;inertia=0;
   if(book>=0){auto& v=db.books[book];part=v.key.rfind("II",0)==0;scroll=mapMode?0:chapterTop(chapter);}
   else scroll=0;
   config(true);
  },cyan,15.2f,"map",7);
 }
}
static void dock(){
 float y=H-75.6f,h=72.6f,cy=y+3+h*.5f;
 gradient(0,y-10,W,10,0x35608700,0x3560871e);
 rect(0,y,W,h+3,white);rect(0,y,W,3,cyan);
 static const char* icons[]={"book","bond-icon","event-icon","pen","memory-icon"};
 float w=min(300.f,W*.2f),start=(W-5*w)*.5f;
 for(int i=0;i<5;i++){
  float x=start+i*w,cx=x+w*.5f;
  bool hover=hit(x,y,w,75.6f,[i]{selectTab(i);});
  if(tab==i||hover)rect(x,y+3,w,h,pale);
  if(i==tab){
   clip(x,y+3,w,h);
   gradient(x,y+3,w,h,0x72daff00,0x72daff80);
   rect(x+w*.015f,y+3,w*.199f,h,0xffffffbd,h*.554f);
   rect(x+w*.76f,y+3,w*.29f,h,0xb5eeff6b,h*.554f);
   rect(cx-w*.24f,H-9,w*.48f,5,yellow,2.3f);
   clip();
  }
  if(i)rect(x,y+3,1,h,0xd4e5f0ff);
  response(x,y,w,h+3);
  float sz=clamp(W*.015f,16.f,18.72f),gap=sz*.65f,span=length(names[i],sz)+gap+43.9f;
  float left=cx-span*.5f;
  symbol(icons[i],left+22,cy-(hover?3:0),43.9f);
  textAt(names[i],left+44+gap,cy,sz);scaleUI();
 }
}
static void angleCard(float x,float y,float w,float h,float skew,bool selected=false){
 if(selected)panel(x-2.5f,y-2.5f,w+5,h+5,cyan,9,skew);
 card(x,y,w,h,white,7,skew);
 auto tex=uiImage(1);
 if(tex.id){
  float tw=min(w,h*tex.w/tex.h);
  panel(x+w-tw,y,tw,h,white,7,skew,tex);
 }
 panel(x,y,8,h,cyan,4,skew);
 rect(x+4-skew*.5f,y,4,h,cyan,skew);
}
static void volumeCard(float x,float y,float w,int b){
 auto& v=db.books[b];
 float h=97.92f,cy=y+h*.5f;
 if(y>=hotBottom||y+h<=hotTop)return;
 bool one=v.episodes.size()==1;
 bool hover=hit(x,y,w,h,[=]{
  savedScroll=scroll;inertia=0;book=b;chapter=0;chosen=b;
  if(one)start(0);else {scroll=0;arrival=0;}
 });
 response(x,y,w,h);
 if(hover&&!down)x-=3;
 float skew=W<1160?28:56.53f;
 angleCard(x,y,w,h,skew,hover);
 float picX=x+w*.04f,picW=w*.93f*.27f,ph=h-10;
 auto pic=image(v.image);
 panel(picX,y+5,picW,ph,pic.id?white:pale,3,skew*ph/h,pic,true,.39f,1.50f);
 if(!v.logo.empty()){
  panel(picX,y+5,picW,ph,0x14223340,3,skew*ph/h);
  contain(image(v.logo),picX+1,y+10,picW-2,h-20);
 }
 float left=x+w*.334f,gw=clamp(W*.044f,46.f,68.f),gx=x+w*.96f-gw;
 float tw=gx-left-(one?54:98);
 string id=tab==2?"EVENT "+v.key:v.key=="0"?"PROLOGUE":v.subtitle;
 if(v.key=="Final")id="FINAL";
 float fs=clamp(W*.01f,12.f,15.f);
 float width=min(tw,length(id,fs)+fs*1.64f);
 panel(left+3,cy-27,width,19.3f,0x2d4c72ff,3,7.8f);
 textAt(id,left+3+width*.5f,cy-17,fs,white,1,width-10);
 float title=tab==2?clamp(W*.0133f,16.f,20.f):clamp(W*.0166f,16.f,21.17f);
 if(length(v.title,title)>tw*1.18f)title*=.86f;
 if(length(v.title,title)>tw*1.22f)captionLines(v.title,left,cy-2,tw,title,title+2,navy,2,true);
 else textAt(v.title,left,cy+12.3f,title,navy,0,tw);
 if(!one)textAt(to_string(v.episodes.size())+" 话",gx-54,cy,13.184f,0x516883ff,2,55,false);
 go(gx,cy,one,one,false,gw);scaleUI();castButton(gx-25,cy,b);
}
static void listPage(){
 bool empty=visible.empty();
 menuBackground(empty);
 float top=58.32f,base=H-75.6f;
 if(empty){
  textAt("空",W*.5f,(top+base)*.5f,21.6f,0x6889a3ff,1);
  return;
 }
 const bool chapterPanel=book>=0&&tab==0&&db.books[book].volume&&!db.books[book].chapters.empty();
 const bool volume=book>=0&&tab==2&&db.books[book].volume&&!db.books[book].cover.empty();
 bool art=chapterPanel||volume||(!hero.empty()&&!brand.empty());
 if(chapterPanel){
  auto& chapters=db.books[book].chapters;
  chapter=0;
  for(int j=1;j<(int)chapters.size();++j)if(scroll+62>=chapterTop(j))chapter=j;
  chapterCover(true);
 }else if(art){
  illustration(volume?db.books[book].cover:hero,top,base,W*.48f,W*.3936f,false,volume);
  if(!brand.empty())brandMark(base);
 }
 float l=art?W*.454f:W*.05f,r=art?W*.974f:W*.95f;
 if(r-l>1080){l+=(r-l-1080)*.5f;r=l+1080;}
 float first=top,x=l+W*.031f,w=r-l-W*.062f,y;
 if(book>=0){
  auto& v=db.books[book];
  x=l+W*.02f;w=r-l-W*.02f-14;
  float b=top+20.16f,e=x+w-45;
  polygon(vertex(x,b,0,0,0x2d4c72ff),vertex(e,b,0,0,0x2d4c72ff),vertex(e-24,b+43,0,0,0x2d4c72ff),vertex(x,b+43,0,0,0x2d4c72ff));
  rect(x,b,6,43,cyan);textAt(v.title,x+22,b+21.5f,19.3f,white,0,w-98);
  castButton(x+w-20,b+21.5f,book);first=b+53;
  viewport(l-3,first,r-l+4,base-first);
  y=first+8.64f-scroll;
  for(auto& c:v.chapters){
   if(!c.title.empty()){
    if(y+40>first&&y<base){
     textAt(c.title,x+2,y+20,14.85f,0x2d4c72ff,0,w-58);castButton(x+w-21,y+20,book,c.first,c.count);
    }
    y+=50;
   }
   for(int i=c.first;i<c.first+c.count;i++){
    episodeTile(x,y,w,book,i);y+=77;
   }
  }
  if(v.chapters.empty())for(int i=0;i<int(v.episodes.size());i++){episodeTile(x,y,w,book,i);y+=77;}
 }else{
  viewport(l,top,r-l,base-top);
  y=top+21.6f-scroll;
  for(auto b:visible){
   if(!db.books[b].volume){episodeTile(x,y,w,b,-1,true);y+=93.52f;}
   else {volumeCard(x,y,w,b);y+=109.44f;}
  }
 }
 limit=max(0.f,y+scroll+15-base);
 if(chapterPanel)limit=max(limit,chapterTop(int(db.books[book].chapters.size())-1));
 scroll=min(scroll,limit);
 viewport();
 gradient(l,base-18,r-l,18,0xe2f2ff00,0xe2f2ffde);
 if(scroll>0)gradient(l,first,r-l,16,0xbbe4f5da,0xbbe4f500);
 scrollBar(r-4,first+8,base-first-16,scroll,limit);
}
static void shelf(){
 if(inShelf){resourcePage();return;}
 if(tab==1&&!visible.empty()){momo(false);return;}
 if(tab==4&&!visible.empty()){memPage();return;}
 if(mapped()){
  menuBackground();
  if(book>=0)chapterView();else mapView();
 }else listPage();
 headerView();
 if(!mapped()||book<0)dock();
}