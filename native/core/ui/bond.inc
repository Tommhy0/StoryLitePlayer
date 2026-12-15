static constexpr Color pink=0xfc96abff,slate=0x4b5a6fff,pinkInk=0x353f4eff;
static void searchBar(float x,float y,float w,bool rounded,const string& hint){
 float r=rounded?20.f:6.f;
 hit(x,y,w,40,[]{focusSearch();});
 panel(x,y,w,40,searchActive?(rounded?0xffb342ff:cyan):0xd5e5f2ff,r);
 panel(x+1.5f,y+1.5f,w-3,37,white,r-1);
 float start=x+(rounded?36.f:14.f);
 if(rounded)symbol("search",x+22,y+20,18,0x87929eff);
 bool empty=query.empty();
 textAt(empty?hint:query,start,y+20,16,empty?0x8a939dff:navy,0,w-64,false);
 if(searchActive&&fmodf(timer,1)<.52f)rect(start+min(length(query,16),w-65),y+10,1.5f,20,navy);
 if(!empty){
  if(hit(x+w-35,y,35,40,[]{replaceSearch("");}))disc(x+w-20,y+20,14,pale);
  symbol("close",x+w-20,y+20,16,muted);
 }
}
static void searchKeyboard(){
 // No-DEX build: offer the actual characters from the installed catalogue,
 // so an IME or an external keyboard is optional even on Android NativeActivity.
 float w=800,h=540,x=(W-w)*.5f,y=(H-h)*.5f;
 dialogFrame(x,y,w,h,"检索");
 panel(x+26,y+76,435,45,white);
 textAt(query.empty()?"输入姓名或编号":query,x+40,y+99,18,query.empty()?muted:navy,0,398);
 actionBtn(x+476,y+76,91,45,"退格",[]{replaceSearch(slice(query,max(0,chars(query)-1)));});
 actionBtn(x+576,y+76,91,45,"清空",[]{replaceSearch("");});
 actionBtn(x+676,y+76,98,45,"完成",[]{closePopup();},cyan);
 Strings letters;
 auto add=[&](const string& s){
  for(size_t i=0;i<s.size();){
   size_t j=i++;while(i<s.size()&&((unsigned char)s[i]&192)==128)++i;
   auto ch=s.substr(j,i-j);
   if(ch!=" "&&find(letters.begin(),letters.end(),ch)==letters.end())letters.push_back(ch);
  }
 };
 add("0123456789abcdefghijklmnopqrstuvwxyz_-");
 for(int i:visible){
  if(tab==1)add(db.books[i].title);else if(tab==4)add(hall.items()[i].title);
 }
 viewport(x+20,y+136,w-40,h-160);
 overlayLimit=max(0.f,ceilf(letters.size()/15.f)*49-(h-160));
 overlayScroll=min(overlayScroll,overlayLimit);
 for(int i=0;i<(int)letters.size();++i){
  float a=x+26+(i%15)*50,b=y+136+(i/15)*49-overlayScroll;
  if(b+45<hotTop||b>hotBottom)continue;
  auto ch=letters[i];
  actionBtn(a,b,44,42,ch,[ch]{replaceSearch(query+ch);},white,19);
 }
 viewport();
}
static void profileView(int bi,float x,float y,float w,float h){
 auto& v=db.books[bi];float cx=x+w*.5f,pad=W*.02f;
 contentLimit=max(0.f,222+62*v.episodes.size()-h);
 contentScroll=min(contentScroll,contentLimit);
 float q=y-contentScroll;
 viewport(x,y,w,h);
 if(q+206>y){
  disc(cx,q+72,52,0x06152b28);
  portraitCircle(v.image,v.title,cx,q+72,100.8f);
  textAt(v.title,cx,q+148,20.5f,pinkInk,1,w-60);
  textAt(v.subtitle,cx,q+176,16,0x6c7d8fff,1,w-60,false);
  castButton(x+w-31,q+27,bi,-1,1,0xd37994ff);
 }
 float a=x+pad,width=w-2*pad;
 for(int i=0;i<int(v.episodes.size());i++){
  auto& ep=v.episodes[i];float py=q+208+i*62.f,m=py+27;
  if(py+54<y||py>y+h)continue;
  bool hover=hit(a,py,width,54,[=]{book=chosen=bi;start(i);});
  response(a,py,width,54);
  panel(a,py,width,54,0xf4cdd5ff,9);
  panel(a+1,py+1,width-2,52,hover?0xffdee6ff:0xfff1f4ff,8);
  textAt(ep.subtitle,a+16,m,14.2f,0x995370ff,0,51);
  float end=a+width-86;
  if(!ep.memorial.empty()){
   end-=75;
   symbol("memory-icon",end+7,m,17);
   textAt("记忆大厅",end+19,m,12,0xde4472ff,0,54);
  }
  textAt(ep.title,a+65,m,17.02f,pinkInk,0,end-a-66);
  symbol("message",a+width-62,m,21,0xec839dff);
  scaleUI();castButton(a+width-24,m,bi,i,1,0xd37994ff);
 }
 viewport();scrollBar(x+w-6,y+6,h-12,contentScroll,contentLimit);
}
static void replyCard(float x,float top,float w,const vector<float>& rowHeights,float height){
 auto& f=db.frame;bool bond=f.bondCard;float left=x+w*.05f,width=w*.90f;
 panel(x,top,w,height,0xcdd3dcff,10);panel(x+1,top+1,w-2,height-2,bond?0xffedf1ff:0xf3f7f8ff,10);
 auto deco=uiImage(bond?13:12);
 if(deco.id){
  float dw=min(w,bond?140.f:260.f),dh=dw*deco.h/deco.w;
  panel(x+w-dw-1,top+1,dw,min(height-2,dh),white,9,0,deco);
 }
 rect(left,top+12,4,22,bond?pink:blue);textAt(bond?"羁绊剧情":"回复",left+12,top+22,17);
 rule(left,top+39,width,1,0x87929eff);
 float y=top+51;
 for(int i=0;i<int(f.choices.size());i++){
  float h=rowHeights[i];
  if(y+h>hotTop&&y<hotBottom){
   bool hot=hit(left,y,width,h,[i]{selectAnswer(i);});
   response(left,y,width,h);
   if(choice==i)scaleUI(left+width*.5f,y+h*.5f,1-.04f*sinf(unit(pickTime*5)*3.14159f));
   card(left,y,width,h,bond?pink:hot||choice==i?0xeaf1f7ff:white,10);
   auto lines=wrap(f.choices[i],17,width-30);
   float cy=y+h*.5f-(int(lines.size())-1)*12.5f;
   for(auto& l:lines){textAt(l,left+width*.5f,cy,17,bond?white:pinkInk,1,width-22,bond);cy+=25;}
   scaleUI();
  }
  y+=h+10;
 }
}
static void feed(int bi,float x,float y,float w,float h){
 auto& v=db.books[bi];auto& e=v.episodes[episode];auto& f=db.frame;
 if(hit(x+10,y+8,51,44,[]{leave();}))panel(x+14,y+8,44,44,pale);
 symbol("back",x+36,y+30,25,slate);
 textAt(v.shortName,x+68,y+30,19,pinkInk,0,w*.33f);
 float right=x+80+min(length(v.shortName,19),w*.33f);
 textAt(e.subtitle+"　"+e.title,right,y+30,15,0x677689ff,0,w+x-right-25,false);
 rule(x,y+59,w,1.5f,0xe1e7ecff);
 float top=y+60,bottom=y+h;
 hit(x,top,w,bottom-top,[]{advance();});
 viewport(x,top,w,bottom-top);
 struct Bubble{float y,width,height;bool head;Strings lines;};
 vector<Bubble> rows;rows.reserve(f.messages.size());
 float q=15,maxW=w-144;
 for(int i=0;i<int(f.messages.size());i++){
  auto& m=f.messages[i];bool head=!m.mine&&(!i||f.messages[i-1].mine);
  if(i&&(head||m.mine))q+=10;
  auto lines=wrap(m.text,17.02f,maxW-20);
  float tw=0;for(auto& l:lines)tw=max(tw,length(l,17.02f));
  float bh=m.image.empty()?max(36.f,10+lines.size()*25.5f):166.f;
  rows.push_back({q,m.image.empty()?tw+20:166,bh,head,std::move(lines)});
  q+=bh+5+(head?31:0);
 }
 vector<float> replyHeight;float cardH=0,replyW=w-54.3f;
 if(!f.choices.empty()){
  cardH=52;for(auto& s:f.choices){
   float rh=max(42.f,14+25.f*wrap(s,17,replyW*.9f-30).size());replyHeight.push_back(rh);cardH+=rh+10;
  }
 }
 contentLimit=max(0.f,q+cardH+37-(bottom-top));
 contentScroll=min(contentScroll,contentLimit);
 float start=top-contentLimit+contentScroll;
 for(int i=0;i<int(rows.size());i++){
  auto& m=f.messages[i];auto& row=rows[i];
  float py=start+row.y;
  if(py+row.height+46<top||py>bottom)continue;
  if(!light&&i+1==int(rows.size())&&f.choices.empty())py+=10*(1-ease(age/.14f));
  float l=m.mine?x+w-20-row.width:x+101;
  if(row.head){
   portraitCircle(v.image,v.title,x+54.5f,py+39,67.8f);
   textAt(v.shortName,l,py+15,17.02f,slate,0,maxW,false);py+=31;
  }
  if(m.image.empty()){
   Color bg=m.mine?0x4a8ac6ff:slate;
   panel(l,py,row.width,row.height,bg,10);
   if(row.head)tri(l+1,py+9,l-7,py+15,l+1,py+22,bg);
   if(m.mine)tri(l+row.width-1,py+9,l+row.width+7,py+15,l+row.width-1,py+22,bg);
   float yy=py+17.6f;
   for(auto& str:row.lines){textAt(str,l+10,yy,17.02f,0xecf2fbff,0,maxW,false);yy+=25.5f;}
  }else{
   panel(l,py,166,166,0xcdd3dcff,8);
   panel(l+2,py+2,162,162,white,7);contain(image(m.image),l+8,py+8,150,150);
  }
 }
 if(cardH>0)replyCard(x+33.8f,start+q+10,replyW,replyHeight,cardH);
 viewport();scrollBar(x+w-6,top+6,bottom-top-12,contentLimit-contentScroll,contentLimit);
}
static void momo(bool chat){
 auto bg=uiImage(11);
 if(bg.id)fillArea(bg,0,0,W,H);else menuBackground();
 float w=clamp(W*.82f,950.f,1570.f),h=H*.84f;
 if(W<1100){w=W;h=H;}
 float x=(W-w)*.5f,y=(H-h)*.5f,end=x+w,base=y+h,top=y+60,mid=x+75+(w-75)*.42f;
 float l=x+75,span=mid-l;
 if(!light&&arrival<.19f)scaleUI(W*.5f,H*.5f,.94f+.06f*ease(arrival/.19f));
 shadow(x-2,y,w+4,h+4,12,0,1.65f);panel(x,y,w,h,white,11);
 panel(x,y,w,60,pink,11);rect(x,y+30,w,30,pink);
 symbol("mt-logo",x+37,y+30,42,white);
 textAt("MomoTalk",x+67,y+30,32,white);
 auto exit=[](){if(playing)leave();selectTab(originTab);};
 auto tool=[&](float cx,const string& s,function<void()> action){
  if(hit(cx-22,y+8,44,44,action))panel(cx-22,y+8,44,44,0xffffff33);
  symbol(s,cx,y+30,25,white);
 };
 tool(end-92,"full",[]{fullscreen();});tool(end-38,"close",exit);
 panel(x,top,75,h-60,slate,10);rect(x,top,75,h-75,slate);rect(x+15,top,60,h-60,slate);
 auto rail=[&](float py,const string& id,function<void()> action,bool on){
  bool hover=hit(x,py,75,75,action);
  if(on||hover)rect(x,py,75,75,0x68788fff);
  symbol(id,x+37.5f,py+37.5f,36,fade(white,(on||hover)?1:.58f));
 };
 rail(top,"people",[]{if(playing)leave();focusSearch();},!chat);
 rail(top+75,"message",[]{contentScroll=0;},chat);
 rail(base-75,"back",exit,false);
 rect(l,top,span,h-60,0xf3f7f8ff);rule(l,top+73,span,2,0xe1e7ecff);
 rule(mid-1,top,1,h-60,0xe1e7ecff);
 scaleUI();
 searchBar(l+16,top+16.5f,span-142,true,"搜索学生");
 const char* orderNames[]={"默认顺序","姓名排序","话数排序"};
 actionBtn(mid-115,top+16.5f,98.7f,40,orderNames[order],[]{order=(order+1)%3;sideScroll=0;},white,15,"",10.7f);
 tri(mid-23,top+21,mid-30,top+21,mid-23,top+28,slate);
 if(chat)chosen=book;
 if(chosen<0||chosen>=int(db.books.size()))chosen=visible.front();
 // Collation crosses the platform boundary. Rebuild only when the catalogue,
 // query or order changes, including while a live chat is typing.
 if(lastOrder!=order||lastSearch!=query){
  matchingStudents.clear();
  for(auto b:visible){
   auto& entry=db.books[b];
   if(query.empty()||matchText(entry.title+entry.shortName+entry.subtitle+entry.key))matchingStudents.push_back(b);
  }
  if(order==1){
   if(studentSortKeys.empty()){
    studentSortKeys.resize(db.books.size());
    for(auto i:visible)studentSortKeys[i]=nameSortKey(db.books[i].title);
   }
   stable_sort(matchingStudents.begin(),matchingStudents.end(),[](int a,int b){return studentSortKeys[a]<studentSortKeys[b];});
  }
  if(order==2)stable_sort(matchingStudents.begin(),matchingStudents.end(),[](int a,int b){return db.books[a].episodes.size()>db.books[b].episodes.size();});
  lastOrder=order;lastSearch=query;
 }
 const auto& rows=matchingStudents;
 float rowSize=clamp(W*.053f,52.f,75.f)+29.f,avatar=rowSize-29,start=top+75;
 sideLimit=max(0.f,rowSize*rows.size()-(base-start));sideScroll=min(sideScroll,sideLimit);
 viewport(l,start,span,base-start);
 if(rows.empty())textAt("没有找到这位学生",l+span*.5f,start+30,17,muted,1);
 for(int j=0;j<int(rows.size());++j){
  float yy=start+rowSize*j-sideScroll;
  if(yy+rowSize<start||yy>base)continue;
  int b=rows[j];auto& v=db.books[b];
  bool hover=hit(l,yy,span,rowSize,[b]{
   if(playing)leave();
   chosen=b;contentScroll=0;searchActive=false;
  });
  if(b==chosen||hover)rect(l,yy,span,rowSize,0xe1e7ecff);
  float cx=l+W*.016f,cy=yy+rowSize*.5f;
  portraitCircle(v.image,v.title,cx+avatar*.5f,cy,avatar);
  cx+=avatar+clamp(W*.01f,10.f,15.f);
  textAt(v.title,cx,cy-12,clamp(W*.014f,16.f,21.f),pinkInk,0,mid-cx-66);
  textAt(v.subtitle,cx,cy+14,clamp(W*.011f,13.f,17.f),0x697786ff,0,mid-cx-65,false);
  textAt(to_string(v.episodes.size())+" 话",mid-21,cy,14,0x627484ff,2,45,false);
  rule(l,yy+rowSize-1,span,1,0xdfe5e9ff);
 }
 viewport();scrollBar(mid-6,start,base-start,sideScroll,sideLimit);
 if(chat)feed(book,mid,top,end-mid,base-top);
 else profileView(chosen,mid,top,end-mid,base-top);
}