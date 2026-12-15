#pragma once
#include "draw.h"
#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>
namespace sl {
// Cache line breaks and annotation spans. Advancing a typewriter only changes
// the last visible segment, never the layout of the rest of the sentence.
struct Typeset {
 struct Run {std::string text,note;float x,y,sz,w;Color c;bool bold;int count;};
 std::vector<Run> runs;
 std::string source;
 float width=-1,height=0;
 void layout(const std::string& s,float limit){
  if(s==source&&limit==width)return;
  source=s;width=limit;runs.clear();height=0;
  std::vector<float> sizes{23.76f};std::vector<Color> colors{white};
  Strings notes{""};bool bold=false;size_t start=0;
  float x=0,high=23.76f;bool ruby=false;
  auto newline=[&](){
   float dy=ruby?16.f:0;
   for(size_t j=start;j<runs.size();j++)runs[j].y=height+dy+high-runs[j].sz;
   height+=high+dy+15.44f;x=0;high=23.76f;ruby=false;start=runs.size();
  };
  bool separate=true;
  for(size_t i=0;i<s.size();){
   if(s[i]=='['||s[i]=='<'){
    auto end=s.find(s[i]=='['?']':'>',i+1);
    if(end!=s.npos&&end-i<256){
     auto t=s.substr(i+1,end-i-1),v=t;
     for(char& c:t)if(c>='A'&&c<='Z')c+=32;
     bool skip=true;
     if(t=="br"||t=="br/"||t=="br /")newline();
     else if(t=="b"||t=="/b")bold=t=="b";
     else if(t=="-"||t=="/color"){if(colors.size()>1)colors.pop_back();}
     else if(t=="/size"){if(sizes.size()>1)sizes.pop_back();}
     else if(t=="/ruby"){if(notes.size()>1)notes.pop_back();}
     else if(t.compare(0,5,"size=")==0)sizes.push_back(23.76f*std::clamp(float(std::atoi(t.c_str()+5))/64,.55f,2.6f));
     else if(t.compare(0,5,"ruby=")==0)notes.push_back(v.substr(5));
     else if(t!="i"&&t!="/i"&&t!="u"&&t!="/u"){
      if(t.compare(0,6,"color=")==0)t.erase(0,6);
      if(!t.empty()&&t.front()=='#')t.erase(0,1);
      if((t.size()==6||t.size()==8)&&t.find_first_not_of("abcdef0123456789")==t.npos){
       uint32_t val=uint32_t(std::strtoul(t.c_str(),nullptr,16));colors.push_back(t.size()==6?(val<<8)|255:val);
      }else skip=false;
     }
     if(skip){i=end+1;separate=true;continue;}
    }
   }
   if(s[i]=='\r'){++i;continue;}
   if(s[i]=='\n'){newline();++i;continue;}
   auto first=i++;while(i<s.size()&&(s[i]&0xc0)==0x80)i++;
   auto u=s.substr(first,i-first);float sz=sizes.back(),w=length(u,sz);
   if(x+w>limit&&x>0)newline();
   if(separate||x==0){runs.push_back({"",notes.back(),x,0,sz,0,colors.back(),bold,0});separate=false;}
   auto& run=runs.back();run.text+=u;run.w+=w;run.count++;
   x+=w;high=std::max(high,sz);ruby=ruby||!run.note.empty();
  }
  if(x>0)newline();
 }
 void paint(float x,float y,int n,float maxH)const{
  int visible=n;float shift=0;
  for(auto& r:runs){if(n<=0)break;shift=std::max(shift,r.y+r.sz-maxH);n-=r.count;}
  n=visible;
  // Caller provides a bounded reading window even for unusually long imported lines.
  for(auto& r:runs){
   if(n<=0)break;
   float top=y+r.y-shift;
   if(top>=y-1){
    if(n>=r.count)label(r.text,x+r.x,top,r.sz,r.c,0,0,r.bold);
    else label(slice(r.text,n),x+r.x,top,r.sz,r.c,0,0,r.bold);
    if(!r.note.empty())label(r.note,x+r.x+r.w*.5f,top-15,14,r.c,1,r.w+15);
   }
   n-=r.count;
  }
 }
};
}
