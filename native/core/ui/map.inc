static string volumeLabel(const Book& v){
 if(v.key=="0"||v.key.find("序章")!=string::npos)return "序章";
 if(v.key=="Final")return "最终篇";
 if(v.key.find("Ex")!=string::npos||v.key.find("EX")!=string::npos)return "EX";
 return "Vol."+v.key.substr(v.key.rfind(' ')+1);
}
static void chooseVolume(int bi){
 savedScroll=scroll;inertia=0;book=bi;chapter=0;arrival=0;
 auto& v=db.books[bi];
 if(v.key=="0"||v.chapters.empty()){start(0);return;}
 auto last=history.find(tag(bi));
 if(last!=history.end()&&last->is_number_integer()){
  int ep=last->get<int>();
  for(int j=0;j<(int)v.chapters.size();++j)if(ep>=v.chapters[j].first)chapter=j;
 }
 scroll=0;
}
static void stepButton(float x,float y,float w,float h,const string& icon,bool allowed,function<void()> run){
 auto hot=allowed&&hit(x,y,w,h,std::move(run));
 if(allowed)response(x,y,w,h);
 card(x,y,w,h,hot?cyan:white,5,h*.29f);
 if(!hot){
  tri(x+w*.25f,y,x+w+h*.12f,y,x+w*.7f,y+h*.55f,allowed?0xd4e8fcff:0xe8eff6ff);
 }
 symbol(icon,x+w*.5f,y+h*.5f,min(35.f,w*.59f),allowed?navy:0x8ea1b5ff);scaleUI();
}
static void mapView(){
 int intro=-1;bool other=false;
 vector<int> volumes;
 for(int i:visible){
  auto& v=db.books[i];
  if((v.key.rfind("II",0)==0)!=bool(part)){other=true;continue;}
  if(v.key=="0"||v.key.find("序章")!=string::npos)intro=i;
  else volumes.push_back(i);
 }
 if(intro<0&&volumes.empty()&&other){part=1-part;mapView();return;}
 float x=W*.05f,h=50.4f,y=81.8f;
 if(intro!=-1){
  if(hit(x,y,136,h,[intro]{chooseVolume(intro);}))response(x,y,136,h);
  card(x,y,136,h,white,6,13);panel(x,y,136,h,white,6,13,uiImage(1));
  symbol("book",x+44,y+h*.5f,34);textAt("序章",x+71,y+h*.5f,19.2f);scaleUI();
  card(x+146,y,40,h,white,6,13);castButton(x+166,y+25,intro);
 }
 if(other){
  float r=W-x-184;
  auto hot=hit(r,y,184,h,[]{part=1-part;scroll=0;inertia=0;arrival=0;});
  response(r,y,184,h);card(r,y,184,h,hot?pale:white,6,13);
  panel(r,y,184,h,white,6,13,uiImage(1));panel(r,y,5,h,cyan,3,13);
  textAt(part?"前往第一部":"前往第二部",r+24,y+25,19.2f);symbol("arrow",r+146,y+25,24);
  scaleUI();
 }
 float width=min(W*.31f,(H-134.5f-75.6f)*.80f),height=width*.43f,total=width+max(0,int(volumes.size())-1)*width*.64f;
 float middle=(H-75.6f+134.5f)*.5f;
 limit=max(0.f,total+W*.18f-W);scroll=min(scroll,limit);
 viewport(0,134.5f,W,H-210.1f);
 for(int i=0;i<(int)volumes.size();++i){
  float l=W*.09f+width*.64f*i-scroll,top=middle-height*.5f+height*.62f*(i%2?1.f:-1.f);
  if(l+width+50<0||l>W+50)continue;
  if(!light)top+=(1-ease(arrival*3.6f-i*.045f))*18;
  int bi=volumes[i];auto& v=db.books[bi];
  bool hot=hit(l-24,top,width+47,height+10,[bi]{chooseVolume(bi);});
  response(l-24,top,width+47,height+10);
  if(hot&&!drag)top-=3;
  float ph=height*.9f,skew=ph*.57735f,tw=width*.96f;
  card(l-1,top,tw,ph,pale,6,skew);
  panel(l-1,top,tw,ph,white,6,skew,image(v.mapImage),true,.43f,1.27f);
  float tx=l+width*.06f,ty=top+height*.73f,th=height*.32f,bar=width*.94f,d=th*.57735f;
  shadow(tx,ty+2,bar,th,6,d);panel(tx,ty+4,bar,th,0x29466bff,5,d);
  panel(tx,ty,bar,th,white,5,d);panel(tx+bar*.43f,ty,bar*.57f,th,white,5,d,uiImage(1));
  panel(tx,ty,5,th,cyan,3,d);
  tri(tx-d*.5f+4,ty+th,tx+d*.5f+2,ty+2,tx+d*.5f+21,ty+th,0xd7f3ffff);
  textAt(volumeLabel(v)+" "+v.title,tx+bar-17,ty+th*.5f,clamp(W*.0168f,17.f,22.5f),navy,2,bar-62);
  scaleUI();
 }
 viewport();
 if(scroll>1)stepButton(W*.018f,middle-35,46,64,"left",true,[]{scroll=max(0.f,scroll-W*.4f);});
 if(scroll+1<limit)stepButton(W*.982f-46,middle-35,46,64,"arrow",true,[]{scroll=min(limit,scroll+W*.4f);});
}
static void changeChapter(int index){
 chapter=clamp(index,0,max(0,(int)db.books[book].chapters.size()-1));
 scroll=mapped()?0:chapterTop(chapter);inertia=0;switchAge=0;
}
static void chapterCover(bool listMode){
 auto& v=db.books[book];
 int count=int(v.chapters.size());chapter=clamp(chapter,0,count-1);
 auto& c=v.chapters[chapter];
 illustration(c.image,58.32f,H,W*.65f,W*.356f,true);
 float offset=listMode?42.f:0.f;
 float x=W*.054f,w=W*.35f,y=H-254-offset;
 auto pre=volumeLabel(v)+" "+v.title;
 textAt(pre,x,y+6,16.8f,0x2d4c72ff,0,w);
 titleLine(x,y+20,min(w,length(pre,16.8f)));
 textAt(c.title.empty()?v.title:c.title,x,y+49,25.3f,0x2d4c72ff,0,w);
 captionLines(c.intro,x,y+82,w-30,16.8f,25,navy,3,false);
 if(count<2)return;
 float gap=clamp(w/7.5f,46.f,59.f),bw=gap-12,by=H-104.3f-offset;
 stepButton(x,by,bw,44.8f,"left",chapter>0,[]{changeChapter(chapter-1);});
 int first=clamp(chapter-2,0,max(0,count-5)),last=min(first+5,count);
 for(int i=first;i<last;i++){
  x+=gap;
  actionBtn(x,by,bw,44.8f,to_string(i+1),[i]{changeChapter(i);},chapter==i?cyan:white,21.1f,"",11);
 }
 stepButton(x+gap,by,bw,44.8f,"arrow",chapter+1<count,[]{changeChapter(chapter+1);});
}
static void chapterView(){
 auto& v=db.books[book];
 if(v.chapters.empty()){listPage();return;}
 chapterCover(false);
 auto& c=v.chapters[chapter];
 int done=0;for(int i=0;i<c.count;i++)if(isRead(book,c.first+i))++done;
 float left=W*.593f;
 card(left,144.3f,268,37.3f,0x2d4c72ff,1,20);
 rect(left-10,144.3f,5,37.3f,cyan,20);
 textAt("已读 "+to_string(done)+" / "+to_string(c.count)+" 话",left+24,163,16.6f,white);
 castButton(left+242,163,book,c.first,c.count,white);
 float top=192.2f,base=H-86.f;
 viewport(W*.37f,top,W*.63f,base-top);
 limit=max(0.f,c.count*90.f-(base-top));scroll=min(scroll,limit);
 for(int i=0;i<c.count;i++){
  float yy=top+5+90*i-scroll;
  if(yy+84<top||yy>base)continue;
  float px=W*.565f-(yy-top-5)*.508f,ew=W*.4105f,cy=yy+41.7f;
  int ei=c.first+i;auto& e=v.episodes[ei];
  bool hot=hit(px-17,yy,ew+34,83.4f,[ei]{start(ei);});
  response(px-17,yy,ew+34,83.4f);
  angleCard(px,yy,ew,83.4f,48.15f,hot);
  textAt(to_string(i+1),px+42,cy,16.3f,navy,1,31);
  if(isRead(book,ei))symbol("check",px+72,cy,23,0x19adc6ff);
  else{
   panel(px+63,cy-11,18,23,0xff9d00ff,2);
   panel(px+64.5f,cy-9,15,19,yellow,1);
   tri(px+66,cy-7,px+77,cy-7,px+66,cy+3,white);
  }
  textAt(e.title,px+91,cy,clamp(W*.0155f,16.f,20.f),navy,0,ew-262);
  badge(px+ew-154,cy-23.3f,85.6f,46.6f,cyan,26.9f);
  textAt("进入",px+ew-111,cy,19.8f,navy,1);scaleUI();
  castButton(px+ew-21,cy,book,ei);
 }
 viewport();
}