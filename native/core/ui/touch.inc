// Procedural approximation of the two front-end rings, disk, fragments and trail.
// Batch line/triangle geometry into the existing UI buffer, no extra framebuffer.
static void shard(float x,float y,float s,float a,Color c){
 float u=s*cosf(a),v=s*sinf(a);
 tri(x+u,y+v,x-u*.5f-v*.866f,y-v*.5f+u*.866f,x-u*.5f+v*.866f,y-v*.5f-u*.866f,c);
}
static void touch(){
 if(light||!tapFx){bursts.clear();trail.clear();return;}
 trail.erase(remove_if(trail.begin(),trail.end(),[](const TrailPoint& v){return timer-v.t>.32f;}),trail.end());
 for(size_t i=1;i<trail.size();++i){
  auto& a=trail[i-1];auto& b=trail[i];
  float t=unit((timer-a.t)/.32f),p=1-t;
  line(a.x,a.y,b.x,b.y,7*p,fade(0x369dffff,p*.23f));
  line(a.x,a.y,b.x,b.y,1.9f*p,fade(0xd6ffffff,p));
  if(i%3==1)shard(b.x+13*t*sinf(i*7.f),b.y+13*t*cosf(i*7.f),5*p,i*2.3f+t,fade(cyan,p));
 }
 bursts.erase(remove_if(bursts.begin(),bursts.end(),[](const Burst& b){return timer-b.t>.70f;}),bursts.end());
 for(auto& v:bursts){
  float x=v.x,y=v.y,age=timer-v.t;
  if(age<.2f){
   float t=age*5,p=1-unit((t-.11f)/.89f),r=34*(.326f+.674f*ease(t));
   disc(x,y,r+5,fade(cyan,.23f*p));disc(x,y,r,fade(white,.62f*p));
  }
  if(age<.6f){
   float t=age/.6f,p=unit(t*7)*(1-unit((t-.2f)/.8f));
   for(int i=0;i<2;i++){
    float r=(i?53.6f:45.95f)*pulse({{0.f,.42f},{.214f,.716f},{.55f,.92f},{1.f,1.f}},t);
    float band=r*.05986f,angle=v.seed+i*3.14f-age*(i?10.f:8.f)*(1-.35f*t);
    disc(x,y,r+3,fade(0x379dffff,p*.20f),band+6);
    disc(x,y,r,fade(0x67d9ffff,p*.81f),band);
    for(int j=0;j<3;++j){
     float a=angle+j*2.094395f;
     float u=x+r*cosf(a),z=y+r*sinf(a);
     for(int k=1;k<=10;++k){
      float b=a+k*.16f*p,xx=x+r*cosf(b),yy=y+r*sinf(b);
      line(u,z,xx,yy,band,fade(white,p*(1-k*.085f)));u=xx;z=yy;
     }
    }
   }
  }
  for(int j=0;j<4;j++){
   float t=unit(age/(.6f+j*.032f)),p=1-t,a=v.seed+j*1.571f+.15f*sinf(j+v.seed);
   float r=25+(33+j*4)*ease(t);
   shard(x+cosf(a)*r,y+sinf(a)*r,(6+1.3f*j)*sqrtf(p),a+3*t,fade(j%2?0x55caffff:white,p));
  }
 }
}