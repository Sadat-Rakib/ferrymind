// Ferrymind hero: robotic arm holding a memory key. SDF ray marcher.
// Renders the frames in site/arm/ (no GPU needed).
// Build: gcc -O3 -ffast-math -fopenmp -o render-arm scripts/render-arm.c -lm
// Usage: ./render-arm <yaw radians> <out.rgba> [width height supersample]
// The site uses 49 frames from yaw -0.85 to 0.85 at 660x880, supersample 2,
// converted to WebP (quality 84).
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct{float x,y,z;}v3;
static inline v3 V(float x,float y,float z){v3 r={x,y,z};return r;}
static inline v3 add(v3 a,v3 b){return V(a.x+b.x,a.y+b.y,a.z+b.z);}
static inline v3 sub(v3 a,v3 b){return V(a.x-b.x,a.y-b.y,a.z-b.z);}
static inline v3 mul(v3 a,float s){return V(a.x*s,a.y*s,a.z*s);}
static inline v3 vm(v3 a,v3 b){return V(a.x*b.x,a.y*b.y,a.z*b.z);}
static inline float dot(v3 a,v3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static inline float len(v3 a){return sqrtf(dot(a,a));}
static inline v3 nrm(v3 a){return mul(a,1.0f/len(a));}
static inline v3 cross(v3 a,v3 b){return V(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);}
static inline float clampf(float x,float a,float b){return x<a?a:(x>b?b:x);}
static inline float mixf(float a,float b,float t){return a+(b-a)*t;}
static inline v3 mixv(v3 a,v3 b,float t){return add(mul(a,1-t),mul(b,t));}
static inline float smin(float a,float b,float k){float h=clampf(0.5f+0.5f*(b-a)/k,0,1);return mixf(b,a,h)-k*h*(1-h);}
static inline v3 rotY(v3 p,float a){float c=cosf(a),s=sinf(a);return V(c*p.x+s*p.z,p.y,-s*p.x+c*p.z);}
static inline v3 rotX(v3 p,float a){float c=cosf(a),s=sinf(a);return V(p.x,c*p.y-s*p.z,s*p.y+c*p.z);}
static inline v3 rotZ(v3 p,float a){float c=cosf(a),s=sinf(a);return V(c*p.x-s*p.y,s*p.x+c*p.y,p.z);}
static float sdRoundBox(v3 p,v3 b,float r){v3 q=V(fabsf(p.x)-b.x+r,fabsf(p.y)-b.y+r,fabsf(p.z)-b.z+r);
  v3 m=V(fmaxf(q.x,0),fmaxf(q.y,0),fmaxf(q.z,0));return len(m)+fminf(fmaxf(q.x,fmaxf(q.y,q.z)),0)-r;}
// rounded cone between a and b, radii r1 r2; returns distance, t along
static float sdCapsuleT(v3 p,v3 a,v3 b,float r1,float r2,float*t){v3 pa=sub(p,a),ba=sub(b,a);float h=clampf(dot(pa,ba)/dot(ba,ba),0,1);*t=h;return len(sub(pa,mul(ba,h)))-mixf(r1,r2,h);}
// cylinder along axis (unit) centred at c, half length h, radius r, edge round e
static float sdCyl(v3 p,v3 c,v3 ax,float h,float r,float e){v3 q=sub(p,c);float y=dot(q,ax);float x=len(sub(q,mul(ax,y)));
  float dx=x-r+e,dy=fabsf(y)-h+e;return fminf(fmaxf(dx,dy),0)+sqrtf(fmaxf(dx,0)*fmaxf(dx,0)+fmaxf(dy,0)*fmaxf(dy,0))-e;}
static float sdSeg2(float px,float py,float ax,float ay,float bx,float by,float r){float pax=px-ax,pay=py-ay,bax=bx-ax,bay=by-ay;float h=clampf((pax*bax+pay*bay)/(bax*bax+bay*bay),0,1);float dx=pax-bax*h,dy=pay-bay*h;return sqrtf(dx*dx+dy*dy)-r;}
// five-petal asterisk in 2D
static float sdAst(float x,float y,float R){float d=1e9;for(int i=0;i<5;i++){float a=1.5707963f+i*1.2566371f;float bx=cosf(a)*R,by=sinf(a)*R;
  float tx=x,ty=y;float ca=cosf(a),sa=sinf(a);float lx=tx*ca+ty*sa,ly=-tx*sa+ty*ca;float hh=clampf(lx/(R*0.8f),0,1);float dd=sqrtf((lx-R*0.8f*hh)*(lx-R*0.8f*hh)+ly*ly)-R*mixf(0.07f,0.24f,sqrtf(hh))*(1.0f-0.55f*hh*hh*hh);d=fminf(d,dd);(void)bx;(void)by;}return d;}

/* scene params */
static float YAW=0,PITCH=0.10f;
static v3 W={0.0f,-0.02f,0.0f};      // wrist pivot
static v3 E,B={1.05f,-3.0f,0.55f};    // elbow (set per frame), base (offscreen)
#define KEYC 0.98f
typedef struct{float d;int m;float t;}hit_t;
static inline v3 toLocal(v3 p){return rotX(rotY(sub(p,W),-YAW),-PITCH);}
static hit_t map(v3 p){
  hit_t h={1e9f,0,0};float t,d;
  v3 q=toLocal(p);
  // key: rounded tile
  v3 kp=sub(q,V(0,KEYC,0));
  float dk=sdRoundBox(kp,V(0.5f,0.5f,0.16f),0.2f);
  // engraved asterisk on front face
  float a2=sdAst(kp.x,kp.y,0.17f);
  float eng=fmaxf(a2,-(kp.z-0.135f));
  dk=fmaxf(dk,-eng);
  if(dk<h.d){h.d=dk;h.m=4;
    if(a2<0.004f&&kp.z>0.12f)h.m=5;
    // amber light strip around right and bottom rim, mid-thickness
    if(fabsf(kp.z)<0.055f&&(kp.x>0.30f||kp.y<-0.30f)&&!(kp.x<-0.30f)&&!(kp.y>0.30f))h.m=6;}
  // fingers (graphite) gripping key sides, with rubber pads
  for(int s=-1;s<=1;s+=2){
    v3 fp=sub(q,V(s*0.585f,0.62f,0));
    float df=sdRoundBox(fp,V(0.075f,0.38f,0.13f),0.06f);
    // knuckle bend towards key at top
    v3 tp=sub(q,V(s*0.555f,1.0f,0));
    float dt=sdRoundBox(tp,V(0.06f,0.06f,0.11f),0.05f);
    df=smin(df,dt,0.05f);
    if(df<h.d){h.d=df;h.m=2;}
  }
  // palm block
  float dp=sdRoundBox(sub(q,V(0,0.30f,0)),V(0.66f,0.13f,0.2f),0.1f);
  if(dp<h.d){h.d=dp;h.m=1;}
  // maroon accent band on palm front
  float db=sdRoundBox(sub(q,V(0,0.30f,0.19f)),V(0.42f,0.025f,0.03f),0.02f);
  if(db<h.d){h.d=db;h.m=3;}
  // wrist rotator (vertical cylinder, graphite) + maroon ring
  d=sdCyl(q,V(0,0.10f,0),V(0,1,0),0.1f,0.24f,0.04f);
  if(d<h.d){h.d=d;h.m=2;}
  d=sdCyl(q,V(0,0.02f,0),V(0,1,0),0.025f,0.255f,0.015f);
  if(d<h.d){h.d=d;h.m=3;}
  // forearm shell (white), wrist -> elbow
  d=sdCapsuleT(p,add(W,V(0,-0.05f,0)),E,0.2f,0.25f,&t);
  if(d<h.d){h.d=d;h.m=1;h.t=t;}
  // elbow hinge (graphite cylinder along x-ish) + cap
  v3 ax=nrm(V(1,0,0.35f));
  d=sdCyl(p,E,ax,0.3f,0.3f,0.06f);
  if(d<h.d){h.d=d;h.m=2;}
  d=sdCyl(p,add(E,mul(ax,0.31f)),ax,0.02f,0.2f,0.015f);
  if(d<h.d){h.d=d;h.m=3;}
  // upper arm (white), elbow -> base
  d=sdCapsuleT(p,E,B,0.27f,0.33f,&t);
  if(d<h.d){h.d=d;h.m=1;h.t=t+2;}
  return h;}
static float mapd(v3 p){return map(p).d;}
static v3 normal(v3 p){const float e=0.0008f;
  return nrm(V(mapd(add(p,V(e,0,0)))-mapd(sub(p,V(e,0,0))),mapd(add(p,V(0,e,0)))-mapd(sub(p,V(0,e,0))),mapd(add(p,V(0,0,e)))-mapd(sub(p,V(0,0,e)))));}
static float softshadow(v3 ro,v3 rd,float k){float res=1,t=0.02f;for(int i=0;i<64&&t<8;i++){float h=mapd(add(ro,mul(rd,t)));if(h<0.0005f)return 0;res=fminf(res,k*h/t);t+=clampf(h,0.01f,0.25f);}return clampf(res,0,1);}
static float ao(v3 p,v3 n){float o=0,s=1;for(int i=1;i<=5;i++){float hd=0.03f*i;o+=(hd-mapd(add(p,mul(n,hd))))*s;s*=0.7f;}return clampf(1-2.2f*o,0,1);}
static float srgb(float x){x=clampf(x,0,1);return x<=0.0031308f?12.92f*x:1.055f*powf(x,1/2.4f)-0.055f;}
static float lin(float c){return powf(c/255.f,2.2f);}
static v3 C(int r,int g,int b){return V(lin(r),lin(g),lin(b));}
int main(int argc,char**argv){
  YAW=atof(argv[1]);const char*out=argv[2];
  int Wd=argc>3?atoi(argv[3]):660,Ht=argc>4?atoi(argv[4]):880,SS=argc>5?atoi(argv[5]):2;
  v3 E0=V(0.82f,-1.32f,0.12f);E=add(rotY(sub(E0,W),YAW*0.22f),W);
  v3 ro=V(0,0.25f,7.2f),ta=V(0.1f,0.02f,0);
  v3 fw=nrm(sub(ta,ro)),rt=nrm(cross(fw,V(0,1,0))),up=cross(rt,fw);
  float fov=tanf(0.5f*25.0f*3.14159f/180);
  v3 L=nrm(V(-0.55f,0.75f,0.62f));     // key light
  v3 L2=nrm(V(0.8f,0.25f,-0.55f));     // warm rim from behind right
  unsigned char*img=malloc(Wd*Ht*4);
  #pragma omp parallel for schedule(dynamic,4)
  for(int y=0;y<Ht;y++)for(int x=0;x<Wd;x++){
    float acc[4]={0,0,0,0};
    for(int sy=0;sy<SS;sy++)for(int sx=0;sx<SS;sx++){
      float u=((x+(sx+0.5f)/SS)/Wd*2-1)*fov*Wd/Ht, v=(1-(y+(sy+0.5f)/SS)/Ht*2)*fov;
      v3 rd=nrm(add(add(fw,mul(rt,u)),mul(up,v)));
      float t=4.0f;hit_t h;int got=0;
      for(int i=0;i<200&&t<11;i++){h=map(add(ro,mul(rd,t)));if(h.d<0.0004f*t){got=1;break;}t+=h.d*0.9f;}
      if(!got)continue;
      v3 p=add(ro,mul(rd,t)),n=normal(p);
      v3 alb;float rough=0.5f,spec=0.04f;v3 emi=V(0,0,0);
      switch(h.m){
        case 1:{alb=C(236,230,219);rough=0.35f;spec=0.05f;
          float tt=h.t>=2?h.t-2:h.t;int seg=h.t>=2;
          float s1=seg?0.13f:0.86f;if(fabsf(tt-s1)<0.012f||fabsf(tt-(seg?0.17f:0.82f))<0.004f)alb=C(70,60,56);
          break;}
        case 2:alb=C(44,38,36);rough=0.4f;spec=0.06f;break;
        case 3:alb=C(123,50,55);rough=0.45f;break;
        case 4:alb=C(150,162,140);rough=0.75f;spec=0.035f;break;
        case 5:alb=C(104,116,98);rough=0.85f;break;
        case 6:alb=C(255,170,80);emi=mul(C(255,128,40),2.2f);rough=0.3f;break;
        default:alb=V(1,0,1);}
      float occ=ao(p,n);
      float dif=clampf(dot(n,L),0,1);float sh=dif>0?softshadow(add(p,mul(n,0.002f)),L,10):0;
      v3 hlf=nrm(sub(L,rd));float sp=powf(clampf(dot(n,hlf),0,1),mixf(160,12,rough))*dif*sh;
      float fre=powf(1-clampf(dot(n,mul(rd,-1)),0,1),4);
      float sky=0.5f+0.5f*n.y;
      float rim=clampf(dot(n,L2),0,1);
      // amber bounce near the light strip (right and bottom rim of the key)
      v3 q=toLocal(p);v3 kp=sub(q,V(0,KEYC,0));
      float dR=(kp.y<0.35f)?sqrtf((kp.x-0.5f)*(kp.x-0.5f)+kp.z*kp.z):9;
      float dBt=(kp.x>-0.35f)?sqrtf((kp.y+0.5f)*(kp.y+0.5f)+kp.z*kp.z):9;
      float amb=h.m==6?0:(h.m==2?0.18f:0.4f)*expf(-fminf(dR,dBt)*15);
      v3 col=V(0,0,0);
      col=add(col,mul(vm(alb,C(255,246,232)),2.6f*dif*sh));
      col=add(col,mul(vm(alb,C(232,226,212)),0.55f*sky*occ));
      col=add(col,mul(vm(alb,C(200,185,160)),0.18f*(1-sky)*occ));
      col=add(col,mul(vm(alb,C(255,214,170)),0.55f*rim*occ));
      col=add(col,mul(C(255,170,90),amb*occ*1.4f));
      col=add(col,mul(V(1,0.97f,0.92f),spec*10*sp+fre*0.12f*occ*sky*(h.m==4||h.m==1?1:0.5f)));
      col=add(col,emi);
      // ACES-ish
      float a=2.51f,b=0.03f,c=2.43f,d=0.59f,e=0.14f;
      float rgb[3]={col.x,col.y,col.z};
      for(int k=0;k<3;k++){float X=rgb[k]*0.9f;X=(X*(a*X+b))/(X*(c*X+d)+e);acc[k]+=srgb(X);}
      acc[3]+=1;
    }
    float ns=SS*SS;unsigned char*o=img+4*(y*Wd+x);
    if(acc[3]>0){for(int k=0;k<3;k++)o[k]=(unsigned char)clampf(acc[k]/acc[3]*255+0.5f,0,255);o[3]=(unsigned char)(acc[3]/ns*255+0.5f);}
    else{o[0]=o[1]=o[2]=o[3]=0;}
  }
  FILE*f=fopen(out,"wb");fwrite(img,1,Wd*Ht*4,f);fclose(f);return 0;}
