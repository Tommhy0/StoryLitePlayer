// Geometry is expressed in the same 720-high design space as the story stage.
// Card slants are centered. Texture coordinates can be sheared independently
// to keep cover photos upright while clipping to a skewed, rounded silhouette.
static Vertex vertex(float x,float y,float u,float v,Color c){
 return {x,y,u,v,(uint8_t)(c>>24),(uint8_t)(c>>16),(uint8_t)(c>>8),(uint8_t)c};
}
static void polygon(Vertex a,Vertex b,Vertex c,Vertex d,unsigned id=0){
 Vertex v[]={a,b,c,d};
 static const unsigned short ix[]={0,1,2,2,3,0};
 mesh(id,0,false,v,4,ix,6);
}
static void field4(float x,float y,float w,float h,Color a,Color b,Color c,Color d){
 polygon(vertex(x,y,0,0,a),vertex(x+w,y,1,0,b),vertex(x+w,y+h,1,1,c),vertex(x,y+h,0,1,d));
}
static void panel(float x,float y,float w,float h,Color color,float radius=6,float skew=0,
                  Image tex={},bool upright=false,float focus=.5f,float fill=1){
 if(w<=0||h<=0||!(color&255))return;
 if(radius<=0&&!tex.id){rect(x-skew*.5f,y,w,h,color,skew);return;}
 float r=clamp(radius,0.001f,.5f*min(w,h)),tilt=skew/h;
 float tw=w,th=h;
 if(upright&&tex.id){
  float k=max(max(w*fill,w+fabsf(skew))/tex.w,h/tex.h);
  tw=tex.w*k;th=tex.h*k;
 }
 // 4 x 7 points for a normal corner, more for circular profile images.
 int n=r<3?3:r<12?5:r<30?8:14;
 Vertex points[122];unsigned short indices[540];int count=0;
 points[0]=vertex(x+w*.5f,y+h*.5f,.5f,(h*.5f+(th-h)*focus)/th,color);
 for(int corner=0;corner<4;corner++){
  float ox=corner==0||corner==3?r:w-r;
  float oy=corner<2?r:h-r;
  for(int i=0;i<=n;i++){
   float a=1.570796327f*(corner+2+float(i)/n),dx=cosf(a),dy=sinf(a);
   int k=corner*(n+1)+i;
   for(int outer=0;outer<2;outer++){
    float rr=outer?r+.56f:max(.001f,r-.40f);
    float px=ox+rr*dx,py=oy+rr*dy,d=tilt*(h*.5f-py);
    float u=.5f+(px-w*.5f+(upright?d:0))/tw,v=(py+(th-h)*focus)/th;
    points[1+2*k+outer]=vertex(x+px+d,y+py,u,v,outer?color&0xffffff00:color);
   }
   unsigned short start=(unsigned short)(1+2*k),next=(unsigned short)(1+2*((k+1)%(4*n+4)));
   for(auto ix:{0,int(start),int(next),int(start),start+1,next+1,int(start),next+1,int(next)})indices[count++]=(unsigned short)ix;
  }
 }
 mesh(tex.id,0,false,points,1+(n+1)*8,indices,count);
}
static void shadow(float x,float y,float w,float h,float r=7,float skew=0,float alpha=1){
 if(!light)panel(x-1.9f,y+2.1f,w+3.8f,h+3.4f,fade(0x153a590d,alpha),r+2,skew);
 panel(x-.8f,y+2.2f,w+1.6f,h+1.9f,fade(0x17395714,alpha),r+1,skew);
 panel(x,y+2,w,h,fade(0x17395722,alpha),r,skew);
}
static void card(float x,float y,float w,float h,Color color=white,float r=7,float skew=0){
 shadow(x,y,w,h,r,skew);
 panel(x,y,w,h,color,r,skew);
}
static void rule(float x,float y,float w,float h=1,Color color=0xd7e3edff){
 rect(x,y,w,h,color);
}
static void titleLine(float x,float y,float w){rect(x,y,w,4,yellow,1.5f);}
static void textAt(const string& s,float x,float cy,float sz,Color col=navy,int align=0,float width=0,bool bold=true){
 label(s,x,cy-sz*.5f,sz,col,align,width,bold);
}
static void captionLines(const string& s,float x,float y,float width,float sz,float lh,Color color,int lines=3,bool bold=false){
 auto text=wrap(s,sz,width);
 for(int i=0;i<min(lines,(int)text.size());++i){
  string t=text[i];if(i==lines-1&&text.size()>size_t(lines))t+="…";
  label(t,x,y+lh*i,sz,color,0,width,bold);
 }
}
static void contain(Image t,float x,float y,float w,float h,Color c=white){
 if(!t.id)return;
 float k=min(w/t.w,h/t.h);
 paint(t,x+(w-t.w*k)*.5f,y+(h-t.h*k)*.5f,t.w*k,t.h*k,c);
}
static void fillArea(Image t,float x,float y,float w,float h,float focusX=.5f,float focusY=.5f,Color c=white){
 if(!t.id)return;
 float k=max(w/t.w,h/t.h),u=w/(t.w*k),v=h/(t.h*k),left=(1-u)*focusX,top=(1-v)*focusY;
 polygon(vertex(x,y,left,top,c),vertex(x+w,y,left+u,top,c),vertex(x+w,y+h,left+u,top+v,c),vertex(x,y+h,left,top+v,c),t.id);
}
static void portraitCircle(const string& src,const string& name,float x,float y,float d){
 auto t=image(src);
 panel(x-d*.5f,y-d*.5f,d,d,t.id?white:0xdcebf5ff,d*.5f,0,t,true,.34f);
 if(!t.id)textAt(slice(name,1),x,y,d*.45f,0x5987adff,1,d);
}
static void scrollBar(float x,float top,float h,float value,float max){
 if(max<=0||(!drag&&sinceScroll>.85f))return;
 float s=std::max(31.f,h*h/(max+h));
 panel(x,top,4,h,0xffffff48,2);panel(x,top+value/max*(h-s),4,s,0x659bb8a6,2);
}
// Use the caller's optional local UI media. A missing file never initiates a download.
static const char* uiFiles[]={
 "ui/Common_Btn_Normal_B_S_Pt.png","ui/Image_AngleBtn_Deco.png","ui/UITex_BGPoliLight_1.png",
 "ui/emotions.png","ui/Popup_Img_Deco_1.png","ui/Popup_Img_Deco_2.png","ui/Scenario_Bg.png",
 "ui/UITex_BGPoliLight_4.png","ui/Common_Top_Menu_Bg.png","","ui/Common_Btn_Normal_Y_S_Pt.png",
 "bg/bg_mainoffice.jpg","ui/mtreply.png","ui/mtstory.png"
};
static Image uiImage(int id){return image(media[id]);}
static void badge(float x,float y,float w,float h,Color c,float skew=0){
 float r=min(h*.15f,6.f);
 card(x,y,w,h,c,r,skew);
 if(c==cyan||c==yellow){
  auto t=uiImage(c==cyan?0:10);
  if(t.id){
   float tw=min(w,h*(float(t.w)/t.h));
   panel(x+w-tw,y,tw,h,white,r,skew,t);
  }else tri(x+w*.55f,y+h,x+w-skew*.5f,y+h,x+w+skew*.5f,y+h*.22f,0xffffff3b);
 }
}
static void diamond(float x,float y,float r,Color c){
 polygon(vertex(x,y-r,0,0,c),vertex(x+r,y,0,0,c),vertex(x,y+r,0,0,c),vertex(x-r,y,0,0,c));
}
static void menuBackground(bool empty=false){
 auto t=empty?Image{}:uiImage(6);
 if(t.id&&mapped())paint(t,0,0,W,H);
 else if(t.id)fillArea(t,0,0,W,H,.5f,0);
 else field4(0,0,W,H,0xeffaffff,0xdbefffff,0xd0ecfeff,0xe0f3ffff);
 float a=light?.2f:.2f+.3f*fabsf(fmodf(timer/1.25f,2.f)-1);
 if(t.id){
  for(int i:{2,7}){
   auto u=uiImage(i);if(!u.id)continue;
   float h=W*u.h/u.w;
   for(float y=0;y<H;y+=max(1.f,h))paint(u,0,y,W,h,fade(white,i==2?a:.7f-a));
  }
 }
 rect(W*.2f-H*.4f,0,W*.23f,H,fade(white,a*.54f),H*.577f);
 rect(W*.72f-H*.2f,0,W*.136f,H,fade(white,a*.31f),H*.577f);
}
// Hero and map chapter illustration share a clipped cover photograph with
// three fade stops. No source images are transformed on disk.
static void illustration(const string& src,float top,float bottom,float w,float end,bool chapter,bool volume=false){
 float h=bottom-top;
 Image t=image(src);
 float gap=chapter?0:w*.013f;
 auto fill=[&](float right,float edge,Color c){
  polygon(vertex(0,top,0,0,c),vertex(right,top,1,0,c),vertex(edge,bottom,1,1,c),vertex(0,bottom,0,1,c));
 };
 fill(w,end,white);
 if(!t.id)return;
 float fraction=chapter?.75f:volume?.72f:1.f;
 float k=max(w/t.w,fraction*h/t.h),tw=t.w*k,th=t.h*k;
 auto pix=[&](float x,float q,Color c){return vertex(x,top+h*q,((tw-w)*(chapter?.46f:volume?.50f:.73f)+x)/tw,((th-h*fraction)*(chapter?.40f:.35f)+h*q)/th,c);};
 if(!chapter)polygon(pix(0,0,white),pix(w-gap,0,white),pix(w-gap+(end-w)*fraction,fraction,white),pix(0,fraction,white),t.id);
 else{
  // The upper-left corner follows the chapter mask, independently of the right edge.
  polygon(pix(.14f*w,0,white),pix(w,0,white),pix(w+(end-w)*.24f,.24f,white),pix(0,.24f,white),t.id);
  polygon(pix(0,.24f,white),pix(w+(end-w)*.24f,.24f,white),pix(w+(end-w)*.75f,.75f,white),pix(0,.75f,white),t.id);
  auto bg=uiImage(6);if(bg.id){
   polygon(vertex(0,top,0,top/H,white),vertex(.14f*w,top,.14f*w/W,top/H,white),
    vertex(0,top+h*.24f,0,(top+h*.24f)/H,white),vertex(0,top,0,top/H,white),bg.id);
  }
 }
 auto stripe=[&](float u,float v,Color a,Color b){
  polygon(pix(0,u,a),pix(w-gap+(end-w)*u,u,a),pix(w-gap+(end-w)*v,v,b),pix(0,v,b));
 };
 if(chapter){
  stripe(.25f,.40f,0xffffff00,0xffffff3f);stripe(.40f,.60f,0xffffff3f,0xffffffd9);
  stripe(.60f,.75f,0xffffffd9,white);stripe(.75f,1,white,white);
 }else{
  if(volume){
   stripe(.44f,.54f,0xedfbff00,0xedfbff52);stripe(.54f,.65f,0xedfbff52,0xf6fcffdb);
   stripe(.65f,.72f,0xf6fcffdb,0xf4faffff);stripe(.72f,1,0xf4faffff,0xf4faffff);
  }else{
  stripe(.54f,.69f,0xedfbff00,0xedfbff65);stripe(.69f,.85f,0xedfbff65,0xf6fcffea);stripe(.85f,1,0xf6fcffea,0xf4faffff);
  }
  rect(w*.55f,top,w*.046f,h,0xffffff43,h*.36f);
 }
 line(w,top,end,bottom,1.3f,white);
}
static void brandMark(float h){
 auto t=image(brand);if(!t.id)return;
 float x=W*.052f,w=min(331.2f,W*.29f),cx=x+w*.5f;
 float size=w*t.h/t.w,base=h-26;
 paint(t,x,base-size-21,w,size);
 const string motto="STORY PLAYER";
 float sz=12.8f,span=length(motto,sz)+4.85f*(motto.size()-1);
 x=cx-span*.5f;
 rect(x-44,base-9,32,2,0x60c9efff,1);
 for(char cp:motto){string s(1,cp);textAt(s,x,base-8,sz,0x42678aff);x+=length(s,sz)+4.85f;}
 rect(x+8,base-9,32,2,0x60c9efff,1);
}