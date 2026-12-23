// IFONE, adapted for GRIDLOCK FPS from supplied PR 7, bcee06b. See CREDITS.md.
namespace IFone {
// ============================================================================
//  The one shader. aK.x says what a triangle shows (whole part) and carries a
//  small extra number (fraction). Lengths are in screen units; uPx is the size
//  of a real pixel. aP.z from 1 up means perspective.
// ============================================================================
const Str VS = R"GLSL(
layout(location=0) in vec3 aP; layout(location=1) in vec2 aU; layout(location=2) in vec4 aK; layout(location=3) in vec4 aC; layout(location=4) in vec4 aD;
uniform vec2 uScr; out vec2 vU; flat out vec4 vK; out vec4 vC; flat out vec4 vD;
void main(){
  vU=aU; vK=aK; vC=aC; vD=aD; float z=aP.z,w=1.;
  if(z>=1.){ z-=1.; w=1./max(1e-5,1.-z); }
  gl_Position=vec4((aP.x/uScr.x*2.-1.)*w,(1.-aP.y/uScr.y*2.)*w,(z*2.-1.)*w,w);
}
)GLSL";
const Str FS = R"GLSL(
in vec2 vU; flat in vec4 vK; in vec4 vC; flat in vec4 vD; layout(location=0) out vec4 o;
uniform sampler2D uTex; uniform float uPx; uniform float uT;
float cov(float d){ return clamp(d/uPx+.5,0.,1.); }
float box(vec2 p,vec2 h,float r){ vec2 q=abs(p)-h+r; return r-length(max(q,0.))-min(max(q.x,q.y),0.); }
// smoothstep is undefined unless its first edge is the smaller one: this is the falling kind, 1 below lo and 0 above hi, also when lo==hi
float fall(float hi,float lo,float x){ float t=clamp((hi-x)/max(hi-lo,1e-6),0.,1.); return t*t*(3.-2.*t); }
float sq(float x){ return x*x; }                          // pow is undefined below 0
// chance, from a pair of whole numbers. In integers, because it decides which windows are lit and every driver has to agree on that
float h1(vec2 p){ ivec2 q=ivec2(floor(p+.5)); uint n=uint(q.x)*0x9E3779B1u+uint(q.y)*0x85EBCA77u; n^=n>>15; n*=0x2C1B3C6Du; n^=n>>12; n*=0x297A2D39u; n^=n>>15; return float(n>>8)/16777216.; }
float vn(vec2 p){ vec2 i=floor(p),f=fract(p); f=f*f*(3.-2.*f); return mix(mix(h1(i),h1(i+vec2(1,0)),f.x),mix(h1(i+vec2(0,1)),h1(i+vec2(1,1)),f.x),f.y); }
float fbm(vec2 p){ float a=.5,s=0.; for(int i=0;i<4;i++){ s+=a*vn(p); p=mat2(1.6,1.2,-1.2,1.6)*p; a*=.5; } return s; }
vec2 rot(vec2 p,float a){ float c=cos(a),s=sin(a); return vec2(p.x*c-p.y*s,p.x*s+p.y*c); }
// ---- wallpapers: p in screen units, t seconds, e how loud the music is, A and B the two colours of the palette ----
vec3 silk(vec2 p,float t,float e,vec3 A,vec3 B){           // one endless ribbon folding over itself
  vec2 q=(p-vec2(360,420))/420.; q=rot(q,-.5); vec3 c=mix(vec3(.022,.02,.045),B*.16,fall(1.3,-.6,length(q-vec2(-.5,-.6))));
  for(int i=0;i<7;i++){
    float f=float(i),x=q.x*(1.1+.09*f)+f*.21,y=q.y-.34*sin(x*1.5+t*.21+f*.33)-.13*sin(x*3.1-t*.17+f*.8)*(1.+e*.8)-(f-3.)*.105;
    float tw=sin(x*1.2+t*.16+f*.42),w=.055+.15*abs(tw),d=y/w,m=fall(1.,1.-uPx/(420.*w)*1.6,abs(d));
    float n=sqrt(max(0.,1.-d*d*.92)),l=.16+.84*pow(clamp(n*.62+d*.42*sign(tw)+.1,0.,1.),1.6),s=pow(clamp(1.-abs(d-.42*sign(tw))*1.7,0.,1.),7.);
    vec3 k=mix(B,A,smoothstep(-1.1,1.1,sin(f*.62+x*.9+t*.1)))*l*(tw>0.?1.:.62)+vec3(1.,.95,.85)*s*(.34+.5*e);
    c=mix(c*(1.-.5*fall(1.7,.9,abs(d+.22))),k,m*.97);
  }
  return c;
}
vec3 rush(vec2 p,float t,float e,vec3 A,vec3 B){           // tail lights and head lights, shutter left open
  vec2 q=vec2((p.x-430.)/420.,(p.y-300.)/420.); vec3 c=mix(vec3(.05,.035,.09),vec3(.012,.012,.026),smoothstep(-.7,.5,q.y))+B*.22*exp(-5.*abs(q.y))*exp(-1.1*q.x*q.x);
  if(q.y<0.){ float x=q.x*7.+20.,b=floor(x),h=.10+.42*h1(vec2(b,3.))*exp(-.05*(b-20.)*(b-20.)); if(-q.y<h){ vec2 g=vec2(fract(x)*5.,-q.y*44.),i=floor(g); c=vec3(.018,.018,.032)+.0*c; c+=step(.62,h1(i+b*7.))*step(.2,fract(g.x))*step(.35,fract(g.y))*mix(A,vec3(1.,.86,.6),.5)*(.18+.3*h1(i+b)); } }
  else { float z=1./(q.y+.035),x=(q.x+.018*z*sin(z*.16+t*.05))*z; c+=mix(A,B,.6)*.10*exp(-q.y*5.)+vec3(.03,.028,.04)*smoothstep(.02,.5,q.y);
    for(int i=0;i<12;i++){ float f=float(i),s=f<6.?-1.:1.,l=s*(.42+.36*floor(mod(f,6.)/2.))+.07*(mod(f,2.)*2.-1.)+.02*sin(z*.3+f);
      float v=t*(1.6+.5*h1(vec2(f,1.)))*s,u=z*.12*(1.+.0*f)+v*.5,on=smoothstep(.25,.6,vn(vec2(u*1.7,f*9.))),d=abs(x-l),w=.012+.010*z*uPx*.12;
      c+=(s<0.?mix(vec3(1.,.09,.05),A,.25):vec3(1.,.93,.78))*on*(.13*w/(d*d*14.+w)+.62*w*w/(d*d+w*w))*(1.+e)*fall(26.,2.,z); } }
  return c;
}
vec3 relief(vec2 p,float t,float e,vec3 A,vec3 B){         // a surveyor's map of somewhere that will not hold still
  vec2 q=p/300.; float h=fbm(q*.9+vec2(t*.021,-t*.013)+.35*fbm(q*1.3-t*.017))*1.35+e*.05,g=max(fwidth(h),1e-5),l=h*22.,k=abs(fract(l-.5)-.5)/(g*22.),m=abs(fract(l*.2-.5)-.5)/(g*4.4);
  vec2 n=vec2(dFdx(h),-dFdy(h))/(uPx*.012); vec3 c=mix(B*.12+vec3(.012,.018,.026),B*.55,smoothstep(.35,1.,h)); c*=.75+.5*clamp(.5+dot(n,vec2(-.6,.6))*2.2,0.,1.);
  c=mix(c,mix(B,A,h)*.85,clamp(1.1-k,0.,1.)*.42); c=mix(c,A,clamp(1.5-m,0.,1.)*.85);
  vec2 r=abs(fract(p/90.)-.5)*90.; return c+A*.05*step(44.4,max(r.x,r.y));
}
vec3 glass(vec2 p,float t,float e,vec3 A,vec3 B){          // the city through a wet window
  vec2 q=p/110.; vec2 off=vec2(0); float wet=0.,glint=0.;
  for(int i=0;i<3;i++){ float s=1.+float(i)*.8; vec2 g=q*s*vec2(1.,.62)+vec2(float(i)*3.7,0.); float col=h1(vec2(floor(g.x),float(i)));
    g.y-=t*(.05+.09*col)*(i==2?0.:1.); vec2 d=floor(g),f=fract(g)-.5; float r=h1(d+float(i)*17.); vec2 a=vec2((r-.5)*.55+.06*sin(g.y*5.+r*9.),(fract(r*7.)-.5)*.5); float z=(.07+.13*fract(r*31.))*step(.35,fract(r*91.));
    vec2 k=(f-a)*vec2(1.,1.55); float m=fall(z,z*.6,length(k)); off+=m*k/max(z,.01)*.85; wet=max(wet,m); glint=max(glint,m*fall(.5,.1,length(k/max(z,.01)-vec2(-.34,-.42)))); float tr=fall(.035,.0,abs(f.x-a.x))*step(f.y,a.y)*step(.35,fract(r*91.))*smoothstep(-.5,a.y,f.y)*(i==2?0.:1.); wet=max(wet,tr*.45); off.x+=tr*.2; }
  vec2 v=p+off*170.; vec3 c=mix(vec3(.020,.024,.055)+A*.03,B*.42+A*.07,clamp(v.y/900.,0.,1.)); float bl=wet>.3?.6:1.;
  for(int i=0;i<22;i++){ float f=float(i); vec2 a=vec2(h1(vec2(f,2.))*840.-60.+14.*sin(t*.1+f),190.+600.*pow(h1(vec2(f,5.)),.8)); float r=(26.+46.*h1(vec2(f,7.)))*bl,d=length(v-a); vec3 k=h1(vec2(f,9.))<.45?A:h1(vec2(f,9.))<.7?B:h1(vec2(f,9.))<.86?vec3(1.,.2,.12):vec3(1.,.9,.7);
    c+=k*(fall(r,r*.82,d)*.30+fall(r,r-3.,d)*smoothstep(r-9.,r-2.,d)*.16)*(.75+.35*sin(t*.35+f*2.))*(1.+e)*(wet>.3?1.8:1.); }
  return c+wet*vec3(.05,.055,.07)+glint*vec3(.62,.66,.74);
}
vec3 hide(vec2 p,float t,float e,vec3 A,vec3 B){           // the skin of a very large pineapple
  vec2 q=(p-vec2(360,420))/420.; float b=sqrt(max(0.,1.-q.x*q.x*.55)); vec2 u=vec2(asin(clamp(q.x*.74,-1.,1.))*1.35+t*.018,q.y+t*.012)*3.4; vec2 g=rot(u,.785398)*1.06,i=floor(g),f=fract(g)-.5;
  float w=.5+.5*sin(i.x*.7-i.y*.9+t*.8),d=max(abs(f.x),abs(f.y)),s=fall(.5,.40,d),h=(1.-d*2.)*(.8+.5*w*(1.+e)); vec2 n=-sign(f)*vec2(step(abs(f.y),abs(f.x)),step(abs(f.x),abs(f.y))); vec2 m=mix(n,-f*2.,.55);
  float l=clamp(.42+.62*dot(rot(m,-.785398),normalize(vec2(-.55,-.8)))*(-1.)+.18*w,0.,1.3); vec3 k=mix(mix(B*.35,A,.22+.78*l),vec3(1.,.93,.66),pow(max(0.,l-.72),1.4)*1.2);
  float eye=fall(.13,.10,length(f)),ring=fall(.025,.0,abs(length(f)-.15)); k=mix(k,B*.4,eye*.8); k+=vec3(1.,.9,.6)*ring*.16; k*=.35+.65*s; k=mix(B*.10,k,s*.92+.08);
  return k*(.25+.75*b*b)*(1.-.35*smoothstep(.4,1.2,abs(q.y)));
}
vec3 skyline(vec2 p,float t,float hr,vec3 A,vec3 B){       // follows the clock: hr is the hour of the day
  float day=smoothstep(5.5,8.,hr)*fall(20.,17.5,hr),dusk=exp(-sq((hr-6.7)/1.1))+exp(-sq((hr-18.8)/1.3)); float y=p.y/840.;
  vec3 c=mix(mix(vec3(.012,.016,.05),vec3(.05,.05,.13),y),mix(vec3(.16,.40,.72),vec3(.72,.84,.92),y),day); c=mix(c,mix(B*.55,A*1.05,smoothstep(.12,.72,y)),clamp(dusk,0.,1.)*.88);
  float a=(hr-6.)/12.*3.14159; vec2 s=vec2(360.-300.*cos(a),470.-330.*sin(a)); if(sin(a)<0.){ s=vec2(360.+300.*cos(a),470.+330.*sin(a)); } float d=length(p-s); bool moon=sin(a)<0.; c+=moon?vec3(.92,.94,1.)*fall(27.,25.5,d)*smoothstep(20.,23.,length(p-s-vec2(11,-8)))+vec3(.2,.24,.4)*exp(-d*.013)*.4:vec3(1.,.93,.75)*(fall(34.,32.,d)+.5*exp(-d*.012));
  c+=step(.9975,h1(floor(p/2.6)))*(1.-day)*(.4+.6*sin(t+p.x))*fall(.7,.2,y)*(1.-dusk); c=mix(c,mix(vec3(1),A,.3*dusk),smoothstep(.52,.95,fbm(p/vec2(230,64)+vec2(t*.02,3.)))*(.10+.45*day)*fall(.75,.3,y));
  for(int i=0;i<4;i++){ float f=float(i),x=(p.x+t*(1.5+f*2.2)+f*331.)/(46.+f*17.),b=floor(x),r=h1(vec2(b,f+2.)),h=(120.+230.*r*r+(4.-f)*62.)*(r>.93?1.35:1.),top=840.-h; float u=fract(x); if(r>.6&&(u<.16||u>.84)) top+=26.+40.*fract(r*9.); if(r>.86) top-=60.*max(0.,1.-abs(u-.5)*9.);
    if(p.y>top){ vec3 k=mix(mix(vec3(.05,.055,.12),vec3(.012,.013,.03),f/3.),mix(vec3(.60,.68,.76),vec3(.20,.24,.30),f/3.),day); k=mix(k,mix(B*.42,vec3(.05,.03,.07),f/3.),clamp(dusk,0.,1.)*.7); vec2 g=vec2(u*(6.+f),(p.y-top)/(9.+f*2.)),j=floor(g),z=fract(g); float on=step(.55+.35*day,h1(j+vec2(b*13.,f*7.)+floor(t*.05+h1(j)*3.))); k+=on*step(.25,z.x)*step(.3,z.y)*step(1.,g.y)*mix(vec3(1.,.80,.45),A,.35*h1(j.yx+b))*(.5-.38*day)*(.45+.18*f); c=k; } }
  return c;
}
void main(){
  int k=int(floor(vK.x)); float x=fract(vK.x); vec4 c=vC; float a=1.;
  if(k==0) a=clamp(vU.x,0.,1.);
  else if(k==1){ float d=vK.z-texture(uTex,vU).r*vK.y; a=vK.w>0.?smoothstep(-vK.w,vK.w*.5,d):cov(d); }
  else if(k==2) a=cov(box(vU,vK.yz,vK.w));
  else if(k==3){ float d=box(vU,vK.yz,vK.w); a=cov(d)*(1.-cov(d-x*64.)); }
  else if(k==4){ float s=max(x*256.,1e-4); a=smoothstep(-s,s,box(vU,vK.yz,vK.w)); }
  else if(k==5){ float r=length(vU),d=vK.z-abs(r-vK.y),s=x*8.; if(s<6.28){ float q=mod(atan(vU.y,vU.x)-vK.w,6.2831853); vec2 e0=vec2(cos(vK.w),sin(vK.w))*vK.y,e1=vec2(cos(vK.w+s),sin(vK.w+s))*vK.y; if(q>s) d=vK.z-min(length(vU-e0),length(vU-e1)); } a=cov(d); }
  else if(k==6){ a=cov(box((vU*2.-1.)*vK.yz,vK.yz,vK.w)); vec2 q=mix(vD.xy,vD.zw,vU); vec3 t=texture(uTex,vec2(q.x,1.-q.y)).rgb; int f=int(x*16.+.5); float l=dot(t,vec3(.3,.59,.11)); vec2 v=vU-.5;
    if(f==1) t=vec3(smoothstep(.04,.92,l))*vec3(1.02,1.,.97); else if(f==2){ t=mix(vec3(l),t,1.25); t=mix(t*vec3(.75,.85,1.15),t*vec3(1.22,1.03,.72),smoothstep(.1,.8,l)); t*=1.12-1.1*dot(v,v); } else if(f==3){ t=mix(vec3(l),t,.55)*vec3(1.05,1.12,.92)+vec3(.05,.035,.02); t*=1.-1.0*dot(v,v); } else if(f==4){ t=mix(vec3(.08,.02,.22),mix(vec3(.95,.18,.35),vec3(1.,.86,.36),smoothstep(.45,.95,l)),smoothstep(.05,.6,l)); }
    c.rgb*=t; }
  else if(k==7){ float r=clamp(1.-length(vU),0.,1.); a=pow(r,vK.y); }
  else if(k==8){ int w=int(vK.y+.5); float t=vK.z,e=vK.w; vec3 A=vC.rgb,B=vD.rgb,q=w==0?silk(vU,t,e,A,B):w==1?rush(vU,t,e,A,B):w==2?relief(vU,t,e,A,B):w==3?glass(vU,t,e,A,B):w==4?hide(vU,t,e,A,B):skyline(vU,t,e,A,B); c=vec4(q+(h1(gl_FragCoord.xy)-.5)/255.,vC.a); }
  else if(k==9){ vec2 g=vU/vK.yz,i=floor(g),f=fract(g),e=max(fwidth(g),1e-5); vec2 m=smoothstep(vec2(.18,.24)-e*.5,vec2(.18,.24)+e*.5,f)*(1.-smoothstep(vec2(.82,.80)-e*.5,vec2(.82,.80)+e*.5,f)); float s=m.x*m.y,q=fall(.75,.35,max(e.x,e.y)); s=mix(.34,s,q); float on=step(h1(i+floor(x*1024.)),vK.w); vec3 dark=mix(c.rgb*.42,vec3(.20,.27,.36),.55); c.rgb=mix(c.rgb,mix(dark,vD.rgb*(.75+.4*h1(i.yx)),on*vD.a),s*step(0.,g.y)); c.rgb*=1.-.10*step(f.y,.07)*q; }
  else if(k==10){ vec2 q=vU*.16; float w=vn(q*1.7+vec2(vK.y*.5,vK.y*.2))+vn(q*3.9-vec2(vK.y*.3,vK.y*.4))*.5; c.rgb*=.80+.28*w; c.rgb+=vD.rgb*smoothstep(1.12,1.32,w)*.55; }
  else if(k==11){ vec2 g=vU*vec2(2.,4.); int cx=int(g.x),cy=int(g.y),n=cy*2+cx; vec2 f=(fract(g)-.5); int b=int(vK.y+.5); float r=vK.z; a=float((b>>n)&1)*clamp((r-length(f*vec2(1.,1.)))*vK.w/uPx+.5,0.,1.); }
  else if(k==12){ c.rgb*=.90+.12*h1(floor(vU*3.))+.10*(vn(vU*.35)-.5); }
  o=vec4(c.rgb,c.a*a);
}
)GLSL";
// ============================================================================
//  Drawing: everything becomes triangles with a kind and four numbers. Colours
//  are 0xRRGGBB with alpha apart. A shift and a scale (tX, tY, tS) and an
//  opacity (gA) apply to whatever is drawn, so an app can grow out of its icon.
// ============================================================================
const num PI = 3.141592653589793, TAU = 6.283185307179586;
const int INK = 0x0c0b12, PAPER = 0xf6f1e6, PINE = 0xf7b51c, LEAF = 0x46b562, SIGN = 0x0c6b45, STOP = 0xe8412c, COP = 0x3f7dff, WHITE = 0xffffff, BLACK = 0x000000, MUTE = 0x9b97a8, ROSE = 0xff5f8f, SEA = 0x35c9c2;

static inline num clamp(num v, num a, num b) { return v < a ? a : v > b ? b : v; }
static inline num sat(num v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static inline num lerp(num a, num b, num t) { return a + (b - a) * t; }
static inline num ease(num t) {
  t = sat(t);
  return t * t * (3 - 2 * t);
}
static inline num easeOut(num t) {
  t = 1 - sat(t);
  return 1 - t * t * t;
}
static inline num spring(num t) { return t <= 0 ? 0 : t >= 1 ? 1 : 1 - exp(-7 * t) * cos(9 * t) * (1 - t * .2); }
static inline num damp(num v, num to, num k, num dt) { return to + (v - to) * exp(-k * dt); }
static inline num wrapA(num a) {
  a = fmod(a, 6.283185307179586);
  return a > 3.141592653589793 ? a - 6.283185307179586 : a < -3.141592653589793 ? a + 6.283185307179586 : a;
}
static inline int mix(int a, int b, num t) {
  t = sat(t);
  const int r = int(((a >> 16) & 255) * (1 - t) + ((b >> 16) & 255) * t + .5), g = int(((a >> 8) & 255) * (1 - t) + ((b >> 8) & 255) * t + .5), l = int((a & 255) * (1 - t) + (b & 255) * t + .5);
  return (r << 16) | (g << 8) | l;
}
static inline int lit(int c, num k) {
  const int r = imin(255, int(((c >> 16) & 255) * k + .5)), g = imin(255, int(((c >> 8) & 255) * k + .5)), l = imin(255, int((c & 255) * k + .5));
  return (r << 16) | (g << 8) | l;
}
int hsv(num h, num s, num v) {
  h = (h - floor(h)) * 6;
  const int i = imin(5, int(h));
  const num f = h - i, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
  const num r = i == 0 || i == 5 ? v : i == 1 ? q : i == 4 ? t : p, g = i == 1 || i == 2 ? v : i == 0 ? t : i == 3 ? q : p, b = i == 3 || i == 4 ? v : i == 2 ? t : i == 5 ? q : p;
  return (int(r * 255 + .5) << 16) | (int(g * 255 + .5) << 8) | int(b * 255 + .5);
}

num tX = 0, tY = 0, tS = 1, gA = 1;  // what is applied to everything
int cX = 0, cY = 0, cW = 720, cH = 840;
num K0 = 0, K1 = 0, K2 = 0, K3 = 0, CA = 1, DA = 1;
int CC = 0, DC = 0;
//#native
static Frame F;
static bool bDepth = false, bClear = false;
static int bTex = 0;
static inline void vput(num x, num y, num z, num u, num v) {
  Vtx q;
  q.x = float(x);
  q.y = float(y);
  q.z = float(z);
  q.u = float(u);
  q.v = float(v);
  q.k[0] = float(K0);
  q.k[1] = float(K1);
  q.k[2] = float(K2);
  q.k[3] = float(K3);
  q.c[0] = (uint8_t)(CC >> 16);
  q.c[1] = (uint8_t)(CC >> 8);
  q.c[2] = (uint8_t)CC;
  q.c[3] = (uint8_t)(sat(CA * gA) * 255 + .5);
  q.d[0] = (uint8_t)(DC >> 16);
  q.d[1] = (uint8_t)(DC >> 8);
  q.d[2] = (uint8_t)DC;
  q.d[3] = (uint8_t)(sat(DA) * 255 + .5);
  F.v.push_back(q);
}
static Vec<float> floats(int n) { return Vec<float>(size_t(n)); }  // zeroes in single precision, which rounds alike in both editions
static void vcell(num x0, num y0, num x1, num y1) {  // two triangles, u and v from 0 to 1; the same as six vput, but packed once
  vput(x0, y0, 0, 0, 0);
  Vtx a = F.v.back(), b = a, c = a, d = a;
  b.x = c.x = float(x1);
  c.y = d.y = float(y1);
  b.u = c.u = c.v = d.v = 1;
  F.v.push_back(b);
  F.v.push_back(c);
  F.v.push_back(a);
  F.v.push_back(c);
  F.v.push_back(d);
}
static void batch(int tex) {  // starts a new run of triangles when something about it differs
  if (!F.b.empty()) {
    Batch &l = F.b.back();
    l.count = int(F.v.size()) - l.first;
    if (l.tex == tex && l.depth == bDepth && !bClear && l.sx == cX && l.sy == cY && l.sw == cW && l.sh == cH) return;
    if (!l.count) F.b.pop_back();
  }
  Batch b;
  b.first = int(F.v.size());
  b.tex = tex;
  b.depth = bDepth;
  b.clearDepth = bClear;
  b.sx = cX;
  b.sy = cY;
  b.sw = cW;
  b.sh = cH;
  F.b.push_back(b);
  bClear = false;
  bTex = tex;
}
static void frameBegin() {
  if (F.v.capacity() < 48000) F.v.reserve(48000);  // the fullest frame has about half of that
  F.v.clear();
  F.b.clear();
  bDepth = bClear = false;
  bTex = 0;
}
static void frameEnd() {
  if (!F.b.empty()) F.b.back().count = int(F.v.size()) - F.b.back().first;
}
static void depthMode(bool on, bool clear) {
  bDepth = on;
  bClear = clear;
  batch(bTex);
}
//#end
void clip(num x, num y, num w, num h) {  // in the units of whatever is being drawn; stays inside the glass
  const num a = clamp(x * tS + tX, 0, 720), b = clamp(y * tS + tY, 0, 840), c = clamp((x + w) * tS + tX, 0, 720), d = clamp((y + h) * tS + tY, 0, 840);
  cX = int(a);
  cY = int(b);
  cW = imax(0, int(ceil(c)) - cX);
  cH = imax(0, int(ceil(d)) - cY);
  batch(0);
}
void unclip() {
  cX = cY = 0;
  cW = 720;
  cH = 840;
  batch(0);
}
void tint(int c, num a) {
  CC = c;
  CA = a;
}
void kind(num k0, num k1, num k2, num k3) {
  K0 = k0;
  K1 = k1;
  K2 = k2;
  K3 = k3;
}
// A box in its own coordinates, for the kinds that measure distances. c0 at the top, c1 at the bottom.
void local(num x, num y, num hx, num hy, num grow, int c0, int c1, num a) {
  if (a * gA < .003) return;
  const num Xx = hx + grow, Y = hy + grow, s = tS, x0 = (x - Xx) * s + tX, x1 = (x + Xx) * s + tX, y0 = (y - Y) * s + tY, y1 = (y + Y) * s + tY, u = Xx * s, v = Y * s;
  tint(c0, a);
  vput(x0, y0, 0, -u, -v);
  vput(x1, y0, 0, u, -v);
  CC = c1;
  vput(x1, y1, 0, u, v);
  CC = c0;
  vput(x0, y0, 0, -u, -v);
  CC = c1;
  vput(x1, y1, 0, u, v);
  vput(x0, y1, 0, -u, v);
}
void grad(num x, num y, num w, num h, num r, int c0, int c1, num a = 1) {
  r = fmin(r, fmin(w, h) * .5);
  kind(2, w * .5 * tS, h * .5 * tS, r * tS);
  local(x + w * .5, y + h * .5, w * .5, h * .5, 1, c0, c1, a);
}
void rr(num x, num y, num w, num h, num r, int c, num a = 1) { grad(x, y, w, h, r, c, c, a); }
void edge(num x, num y, num w, num h, num r, num t, int c, num a = 1) {
  r = fmin(r, fmin(w, h) * .5);
  kind(3 + fmin(.99, t * tS / 64), w * .5 * tS, h * .5 * tS, r * tS);
  local(x + w * .5, y + h * .5, w * .5, h * .5, 1, c, c, a);
}
void shade(num x, num y, num w, num h, num r, num soft, int c, num a = 1) {
  kind(4 + fmin(.99, soft * tS / 256), w * .5 * tS, h * .5 * tS, fmin(r, fmin(w, h) * .5) * tS);
  local(x + w * .5, y + h * .5, w * .5, h * .5, soft, c, c, a);
}
void disc(num x, num y, num r, int c, num a = 1) { rr(x - r, y - r, r * 2, r * 2, r, c, a); }
void arc(num x, num y, num r, num t, num a0, num a1, int c, num a = 1) {  // clockwise from +x, round ends
  if (a1 - a0 < .002) return;
  kind(5 + fmin(.99, fmin(a1 - a0, 6.4) / 8), r * tS, t * .5 * tS, fmod(fmod(a0, TAU) + TAU, TAU));
  local(x, y, r + t, r + t, 1, c, c, a);
}
void ring(num x, num y, num r, num t, int c, num a = 1) { arc(x, y, r, t, 0, 6.4, c, a); }
void glow(num x, num y, num r, int c, num a = 1, num p = 2) {
  if (a * gA < .003) return;
  kind(7, p, 0, 0);
  tint(c, a);
  const num x0 = (x - r) * tS + tX, x1 = (x + r) * tS + tX, y0 = (y - r) * tS + tY, y1 = (y + r) * tS + tY;
  vput(x0, y0, 0, -1, -1);
  vput(x1, y0, 0, 1, -1);
  vput(x1, y1, 0, 1, 1);
  vput(x0, y0, 0, -1, -1);
  vput(x1, y1, 0, 1, 1);
  vput(x0, y1, 0, -1, 1);
}
void ln(num x0, num y0, num x1, num y1, num t, int c, num a = 1) {  // round ends
  if (a * gA < .003) return;
  const num dx = x1 - x0, dy = y1 - y0, L = hypot(dx, dy), h = t * .5, g = h + 1, ux = L > 1e-6 ? dx / L : 1, uy = L > 1e-6 ? dy / L : 0, mx = (x0 + x1) * .5, my = (y0 + y1) * .5, Xx = L * .5 + g, s = tS;
  kind(2, (L * .5 + h) * s, h * s, h * s);
  tint(c, a);
  const num ax = ux * Xx, ay = uy * Xx, bx = -uy * g, by = ux * g, u = Xx * s, v = g * s;
  const num px0 = (mx - ax - bx) * s + tX, py0 = (my - ay - by) * s + tY, px1 = (mx + ax - bx) * s + tX, py1 = (my + ay - by) * s + tY, px2 = (mx + ax + bx) * s + tX, py2 = (my + ay + by) * s + tY, px3 = (mx - ax + bx) * s + tX, py3 = (my - ay + by) * s + tY;
  vput(px0, py0, 0, -u, -v);
  vput(px1, py1, 0, u, -v);
  vput(px2, py2, 0, u, v);
  vput(px0, py0, 0, -u, -v);
  vput(px2, py2, 0, u, v);
  vput(px3, py3, 0, -u, v);
}
void tri(num x0, num y0, num x1, num y1, num x2, num y2, int c, num a = 1) {  // no soft edge; lay a line over it where that shows
  kind(0, 0, 0, 0);
  tint(c, a);
  vput(x0 * tS + tX, y0 * tS + tY, 0, 1, 0);
  vput(x1 * tS + tX, y1 * tS + tY, 0, 1, 0);
  vput(x2 * tS + tX, y2 * tS + tY, 0, 1, 0);
}
void quad(num x0, num y0, num x1, num y1, num x2, num y2, num x3, num y3, int c, num a = 1) {
  tri(x0, y0, x1, y1, x2, y2, c, a);
  tri(x0, y0, x2, y2, x3, y3, c, a);
}
void poly(const Vec<num> &p, int c, num a = 1, num soft = 1) {  // convex, x y x y ...; the outline is feathered
  const int n = idiv(len(p), 2);
  num mx = 0, my = 0;
  for (int i = 0; i < n; i++) {
    mx += p[i * 2] / n;
    my += p[i * 2 + 1] / n;
  }
  for (int i = 0; i < n; i++) {
    const int j = (i + 1) % n;
    tri(mx, my, p[i * 2], p[i * 2 + 1], p[j * 2], p[j * 2 + 1], c, a);
    if (soft > 0) ln(p[i * 2], p[i * 2 + 1], p[j * 2], p[j * 2 + 1], soft, c, a);
  }
}
// tex with corners rounded. The crop is in 0..1 from the top left; how: colour treatment 0..4.
void image(int tex, num x, num y, num w, num h, num r, num u0, num v0, num u1, num v1, int how = 0, num a = 1, int c = 0xffffff) {
  if (a * gA < .003) return;
  batch(tex);
  kind(6 + how / 16.0, w * .5 * tS, h * .5 * tS, r * tS);
  tint(c, a);
  DC = (int(sat(u0) * 255 + .5) << 16) | (int(sat(v0) * 255 + .5) << 8) | int(sat(u1) * 255 + .5);
  DA = sat(v1);
  const num X0 = x * tS + tX, Y0 = y * tS + tY, X1 = (x + w) * tS + tX, Y1 = (y + h) * tS + tY;
  vput(X0, Y0, 0, 0, 0);
  vput(X1, Y0, 0, 1, 0);
  vput(X1, Y1, 0, 1, 1);
  vput(X0, Y0, 0, 0, 0);
  vput(X1, Y1, 0, 1, 1);
  vput(X0, Y1, 0, 0, 1);
  batch(0);
}
void cover(int tex, num x, num y, num w, num h, num r, num aspect, num zoom = 1, int how = 0, num a = 1) {  // fills the box, cropping what sticks out
  const num box = w / h, k = 1 / zoom, uw = (aspect > box ? box / aspect : 1) * k, vh = (aspect > box ? 1 : aspect / box) * k;
  image(tex, x, y, w, h, r, .5 - uw * .5, .5 - vh * .5, .5 + uw * .5, .5 + vh * .5, how, a);
}
void wall(int id, num t, num e, int A, int B, num x, num y, num w, num h, num a = 1) {  // the part of a wallpaper that lies under a box
  kind(8, id, t, e);
  tint(A, a);
  DC = B;
  DA = 1;
  const num X0 = x * tS + tX, Y0 = y * tS + tY, X1 = (x + w) * tS + tX, Y1 = (y + h) * tS + tY;
  vput(X0, Y0, 0, x, y);
  vput(X1, Y0, 0, x + w, y);
  vput(X1, Y1, 0, x + w, y + h);
  vput(X0, Y0, 0, x, y);
  vput(X1, Y1, 0, x + w, y + h);
  vput(X0, Y1, 0, x, y + h);
}

// ---- lettering -------------------------------------------------------------
// Ominous Round: every letter is a few pen strokes. l: a line through points, a: an arc (cx cy rx ry from to, degrees, y up).
// Hundredths of an em, baseline 0, capitals 70, small letters 50. Weight is chosen when drawing. From 128 on: symbols.
const Str GLYPHS[] = {
    "28", "22l11 70 11 23a11 3 1 1 0 360", "32l10 72 10 54l22 72 22 54", "64l24 66 16 4l46 66 38 4l8 46 56 46l6 24 54 24", "60a30 51 19 16 35 270a30 19 21 16 90 -145l30 78 30 -8", "82a20 54 13 15 0 360a62 16 13 15 0 360l62 70 20 0",
    "70l62 0 22 48a32 57 13 13 220 -45l41 48 22 38a27 19 19 19 105 330l44 9 60 34", "20l10 72 10 54", "34a42 32 32 46 120 240", "34a-8 32 32 46 60 -60", "44l22 70 22 42l10 63 34 49l34 63 10 49", "60l10 32 50 32l30 52 30 12",
    "22l12 4 7 -10", "42l8 28 34 28", "22a11 3 1 1 0 360", "38l5 -6 33 76",
    "60a30 35 21 35 0 360", "60l15 56 33 70 33 0", "60a29 50 20 20 160 -32l46 39 9 0 52 0", "60a28 52.5 18 17.5 150 -90a28 17.5 21 17.5 90 -150", "60l42 0 42 70 7 20 54 20", "60l48 70 16 70 13 39a29 22.5 21 22.5 132 -145",
    "60a30 22 21 22 0 360a41 24 32 46 180 100", "60l8 70 52 70 24 0", "60a30 53 17.5 17 0 360a30 18 21 18 0 360", "60a30 48 21 22 0 360a19 46 32 46 0 -80", "22a11 4 1 1 0 360a11 42 1 1 0 360", "22a12 42 1 1 0 360l12 4 7 -10",
    "60l50 54 10 32 50 10", "60l10 42 50 42l10 22 50 22", "60l10 54 50 32 10 10", "50a25 53 16 17 165 -48l35 40 25 30 25 21a25 3 1 1 0 360", "92a46 27 38 42 -50 240a45 28 16 17 0 360l61 45 61 22a69 22 8 11 180 330a48 27 36 42 -30 60",
    "62l6 0 31 70 56 0l15 23 47 23", "61l10 0 10 70 32 70a32 53.5 17 16.5 90 -90l32 37 10 37l32 37 34 37a34 18.5 18 18.5 90 -90l34 0 10 0", "66a36 35 28 35 48 312", "68l10 0 10 70 28 70a28 35 31 35 90 -90l28 0 10 0", "55l48 70 10 70 10 0 48 0l10 36 43 36",
    "52l47 70 10 70 10 0l10 35 42 35", "70a36 35 28 35 48 360l64 35 42 35", "68l10 0 10 70l58 0 58 70l10 36 58 36", "22l11 0 11 70", "50l40 70 40 18a23 18 17 18 0 -165", "60l10 0 10 70l52 70 10 28l24 42 54 0", "51l10 70 10 0 46 0",
    "82l10 0 10 70 41 20 72 70 72 0", "70l10 0 10 70 60 0 60 70", "74a37 35 30 35 0 360", "59l10 0 10 70 33 70a33 51 19 19 90 -90l33 32 10 32", "74a37 35 30 35 0 360l45 16 66 -5", "61l10 0 10 70 33 70a33 51.5 19 18.5 90 -90l33 33 10 33l32 33 54 0",
    "58a29 52.5 19 17.5 35 270a29 17.5 21 17.5 90 -145", "56l4 70 52 70l28 70 28 0", "68l10 70 10 24a34 24 24 24 180 360l58 24 58 70", "60l5 70 30 0 55 70", "88l5 70 24 0 44 60 64 0 83 70", "60l7 70 53 0l53 70 7 0", "58l5 70 29 34 53 70l29 34 29 0",
    "58l8 70 50 70 8 0 52 0", "34l26 78 10 78 10 -12 26 -12", "38l5 76 33 -6", "34l8 78 24 78 24 -12 8 -12", "50l8 44 25 68 42 44", "52l4 -10 48 -10", "30l8 74 20 62",
    "55a27 25 19 25 0 360l46 50 46 0", "56l10 74 10 0a29 25 19 25 0 360", "49a28 25 20 25 52 308", "56l46 74 46 0a27 25 19 25 0 360", "54l8 27 47 27a27.5 25 19.5 25 6 315", "33a29 60 13 14 80 180l16 60 16 0l5 48 29 48", "56a27 25 19 25 0 360l46 50 46 -4a28 -4 18 16 0 -145",
    "55l10 74 10 0a27.5 32 17.5 18 180 0l45 32 45 0", "22l11 50 11 0a11 68 1 1 0 360", "24l13 50 13 -8a3 -8 10 12 0 -85a13 68 1 1 0 360", "50l10 74 10 0l42 50 10 20l21 30 44 0", "22l11 74 11 0", "82l10 50 10 0a25.5 33 15.5 17 180 0l41 33 41 0a56.5 33 15.5 17 180 0l72 33 72 0",
    "55l10 50 10 0a27.5 32 17.5 18 180 0l45 32 45 0", "56a28 25 20 25 0 360", "56l10 50 10 -20a29 25 19 25 0 360", "56l46 50 46 -20a27 25 19 25 0 360", "36l10 50 10 0a27 31 17 19 180 80", "46a23 37.5 14.5 12.5 35 270a23 12.5 16 12.5 90 -145",
    "36l16 66 16 12a28 12 12 12 180 280l5 50 30 50", "55l10 50 10 18a27.5 18 17.5 18 180 360l45 50 45 0", "50l5 50 25 0 45 50", "74l5 50 21 0 37 43 53 0 69 50", "50l6 50 44 0l44 50 6 0", "50l5 50 25 2l45 50 21 -12 15 -18 7 -19", "48l7 50 41 50 7 0 42 0",
    "36a26 60 10 18 100 180l16 60 16 40 8 33 16 26 16 6a26 6 10 18 180 260", "22l11 80 11 -14", "36a10 60 10 18 80 0l20 60 20 40 28 33 20 26 20 6a10 6 10 18 0 -80", "60a20 32 10 9 180 0a40 32 10 9 180 360", "28",
    // 128 TM, copyright, degree, middle dot, times, divide, minus, right, left, up, down, root, pi, apostrophe, dash, ellipsis, bullet, tick, erase
    "80l4 70 30 70l17 70 17 36l40 36 40 70 55 46 70 70 70 36", "84a42 35 34 35 0 360a43 35 15 17 50 310", "36a18 58 10 11 0 360", "22a11 28 1.4 1.4 0 360", "60l14 48 46 16l46 48 14 16", "60l10 32 50 32a30 52 1.5 1.5 0 360a30 12 1.5 1.5 0 360", "60l10 32 50 32",
    "70l8 32 62 32l42 52 62 32 42 12", "70l62 32 8 32l28 52 8 32 28 12", "60l30 4 30 64l11 45 30 64 49 45", "60l30 64 30 4l11 23 30 4 49 23", "62l5 30 14 34 26 4 38 70 58 70", "62l6 50 56 50l18 50 15 0l43 50 43 10a50 10 7 10 180 290", "20l12 72 8 56", "62l8 28 54 28",
    "72a12 3 1 1 0 360a36 3 1 1 0 360a60 3 1 1 0 360", "36a18 30 4 4 0 360a18 30 1.5 1.5 0 360", "66l10 34 26 14 57 58", "84l28 62 74 62 74 6 28 6 8 34 28 62l40 46 60 22l60 46 40 22"};
const int GN = 95 + 1 + 19, AW = 1024, CELL = 78, EM = 64, GX = 9, GY = 58;  // texels per em; where the pen starts inside a cell
const num SPREAD = .16;                                                    // of an em: how far distances are kept
struct GlyphAt {
  num adv = 0, w = 0;
  int x = 0, y = 0;
};
Vec<GlyphAt> glyphs;
Atlas ATLAS;
const int CELLH = 80;
Vec<num> strokes(const Str &g, int from) {  // line pieces x0 y0 x1 y1 in ems, y down
  Vec<num> out, v;
  int i = from, n = len(g);
  while (i < n) {
    const int op = ord(g, i);
    i++;
    v.clear();
    while (i < n && ord(g, i) != 108 && ord(g, i) != 97) {
      int j = i;
      while (j < n && ord(g, j) != 32 && ord(g, j) != 108 && ord(g, j) != 97) j++;
      v.push_back(numOf(sub(g, i, j - i)));
      i = j < n && ord(g, j) == 32 ? j + 1 : j;
    }
    if (op == 108) {
      for (int k = 0; k + 3 < len(v); k += 2) {
        out.push_back(v[k] / 100);
        out.push_back(-v[k + 1] / 100);
        out.push_back(v[k + 2] / 100);
        out.push_back(-v[k + 3] / 100);
      }
    } else {
      const int m = v[2] < 5 ? 6 : 22;
      for (int k = 0; k < m; k++) {
        const num a = (v[4] + (v[5] - v[4]) * k / m) * PI / 180, b = (v[4] + (v[5] - v[4]) * (k + 1) / m) * PI / 180;
        out.push_back((v[0] + v[2] * cos(a)) / 100);
        out.push_back(-(v[1] + v[3] * sin(a)) / 100);
        out.push_back((v[0] + v[2] * cos(b)) / 100);
        out.push_back(-(v[1] + v[3] * sin(b)) / 100);
      }
    }
  }
  return out;
}
void bakeFont() {
  if (len(glyphs)) return;
  const int cols = idiv(AW, CELL), rows = idiv(GN + cols - 1, cols);
  ATLAS.w = AW;
  ATLAS.h = rows * CELLH;
  ATLAS.px.resize(ATLAS.w * ATLAS.h);
  for (int g = 0; g < GN; g++) {
    const Str s = GLYPHS[g];
    int d = 0;
    while (d < len(s) && ord(s, d) < 58) d++;
    GlyphAt q;
    q.adv = numOf(sub(s, 0, d)) / 100;
    q.x = (g % cols) * CELL;
    q.y = idiv(g, cols) * CELLH;
    q.w = d < len(s) ? 1 : 0;
    const Vec<num> k = strokes(s, d);
    glyphs.push_back(q);
    for (int y = 0; y < CELLH; y++)
      for (int x = 0; x < CELL; x++) {
        const num px = (x + .5 - GX) / EM, py = (y + .5 - GY) / EM;
        num best = 9;
        for (int i = 0; i < len(k); i += 4) {
          const num ex = k[i + 2] - k[i], ey = k[i + 3] - k[i + 1], qx = px - k[i], qy = py - k[i + 1], L = ex * ex + ey * ey, t = L > 0 ? clamp((qx * ex + qy * ey) / L, 0, 1) : 0, dx = qx - ex * t, dy = qy - ey * t, dd = dx * dx + dy * dy;
          if (dd < best) best = dd;
        }
        ATLAS.px[(q.y + y) * AW + q.x + x] = int(sat(sqrt(best) / SPREAD) * 255 + .5);
      }
  }
}
int glyphOf(int c) { return c >= 128 && c < 147 ? c - 128 + 96 : c < 32 || c > 126 ? 31 : c - 32; }
num tw(const Str &s, num size, num track = 0) {  // width of a line
  num w = 0;
  for (int i = 0; i < len(s); i++) w += (glyphs[glyphOf(ord(s, i))].adv + track) * size;
  return w - (len(s) ? track * size : 0);
}
// y is the middle of the capitals. align -1 left, 0 centred, 1 right. weight: stroke in hundredths of an em (7 thin, 10 text, 14 bold). Returns the width.
num txt(const Str &s, num x, num y, num size, num weight, int c, int align = -1, num a = 1, num track = 0, num soft = 0) {
  const num w = tw(s, size, track);
  if (a * gA < .003 || !len(s)) return w;
  if (align == 0) x -= w * .5;
  if (align == 1) x -= w;
  const num z = size * tS;
  kind(1, SPREAD * z, weight * .005 * z, soft * tS);
  tint(c, a);
  const num base = (y + size * .35) * tS + tY, h = weight * .005 + .03 + soft / size, l = fmin(GX * 1.0 / EM - .01, h), up = .80 + fmin(.08, h), dn = .20 + fmin(.10, h);
  num Xx = x * tS + tX;
  for (int i = 0; i < len(s); i++) {
    const GlyphAt &g = glyphs[glyphOf(ord(s, i))];
    if (g.w > 0) {
      const num r = fmin((CELL - GX - 1) * 1.0 / EM, g.adv + l), x0 = Xx - l * z, x1 = Xx + r * z, y0 = base - up * z, y1 = base + dn * z;
      if (x1 > 0 && x0 < 720 && y1 > 0 && y0 < 840) {
        const num u0 = (g.x + GX - l * EM) / AW, u1 = (g.x + GX + r * EM) / AW, v0 = (g.y + GY - up * EM) / ATLAS.h, v1 = (g.y + GY + dn * EM) / ATLAS.h;
        vput(x0, y0, 0, u0, v0);
        vput(x1, y0, 0, u1, v0);
        vput(x1, y1, 0, u1, v1);
        vput(x0, y0, 0, u0, v0);
        vput(x1, y1, 0, u1, v1);
        vput(x0, y1, 0, u0, v1);
      }
    }
    Xx += (g.adv + track) * z;
  }
  return w;
}
void txtTurned(const Str &s, num x, num y, num size, num weight, int c, num turn, num a = 1, num soft = 0) {  // centred, turned clockwise
  if (a * gA < .003) return;
  const num z = size * tS, cs = cos(turn), sn = sin(turn), cx = x * tS + tX, cy = y * tS + tY;
  kind(1, SPREAD * z, weight * .005 * z, soft * tS);
  tint(c, a);
  num Xx = -tw(s, z) * .5;
  for (int i = 0; i < len(s); i++) {
    const GlyphAt &g = glyphs[glyphOf(ord(s, i))];
    if (g.w > 0) {
      const num l = .11, r = g.adv + .11, x0 = Xx - l * z, x1 = Xx + r * z, y0 = -.52 * z, y1 = .61 * z, u0 = (g.x + GX - l * EM) / AW, u1 = (g.x + GX + r * EM) / AW, v0 = (g.y + GY - .87 * EM) / ATLAS.h, v1 = (g.y + GY + .26 * EM) / ATLAS.h;
      vput(cx + x0 * cs - y0 * sn, cy + x0 * sn + y0 * cs, 0, u0, v0);
      vput(cx + x1 * cs - y0 * sn, cy + x1 * sn + y0 * cs, 0, u1, v0);
      vput(cx + x1 * cs - y1 * sn, cy + x1 * sn + y1 * cs, 0, u1, v1);
      vput(cx + x0 * cs - y0 * sn, cy + x0 * sn + y0 * cs, 0, u0, v0);
      vput(cx + x1 * cs - y1 * sn, cy + x1 * sn + y1 * cs, 0, u1, v1);
      vput(cx + x0 * cs - y1 * sn, cy + x0 * sn + y1 * cs, 0, u0, v1);
    }
    Xx += g.adv * z;
  }
}
Str fitTxt(const Str &s, num size, num room) {  // cut short with an ellipsis
  if (tw(s, size) <= room) return s;
  int n = len(s);
  while (n > 0 && tw(sub(s, 0, n), size) + .72 * size > room) n--;
  while (n > 0 && ord(s, n - 1) == 32) n--;
  return sub(s, 0, n) + "\217";
}
Vec<Str> wrapTxt(const Str &s, num size, num room) {  // newline is \n
  Vec<Str> out;
  Str line, word;
  for (int i = 0; i <= len(s); i++) {
    const int c = i < len(s) ? ord(s, i) : 10;
    if (c == 32 || c == 10) {
      if (len(line) && tw(line + " " + word, size) > room) {
        out.push_back(line);
        line = word;
      } else
        line = len(line) ? line + " " + word : word;
      word = "";
      if (c == 10) {
        out.push_back(line);
        line = "";
      }
    } else
      word += sub(s, i, 1);
  }
  return out;
}
num para(const Str &s, num x, num y, num size, num weight, int c, num room, num lead, num a = 1) {  // returns the height
  const Vec<Str> l = wrapTxt(s, size, room);
  for (int i = 0; i < len(l); i++) txt(l[i], x, y + lead * i + lead * .5, size, weight, c, -1, a);
  return lead * len(l);
}
Str ascii(const Str &s) {  // UTF-8 folded to what the typeface has
  const Str from = "AAAAAAACEEEEIIIIDNOOOOO\204OUUUUYPsaaaaaaaceeeeiiiidnooooo\205ouuuuypy";
  Str o;
  for (int i = 0; i < len(s); i++) {
    const int c = ord(s, i);
    if (c < 127) o += c < 32 ? Str(" ") : sub(s, i, 1);
    else if (c == 0xC3 && i + 1 < len(s)) {
      const int d = ord(s, i + 1) - 128;
      o += d >= 0 && d < 64 ? sub(from, d, 1) : Str("?");
      i++;
    } else if (c >= 0xC0) {
      while (i + 1 < len(s) && ord(s, i + 1) >= 128 && ord(s, i + 1) < 0xC0) i++;
    }
  }
  return o;
}

// ---- solids: a camera, and triangles with a depth --------------------------
struct V3 {
  num x = 0, y = 0, z = 0;
};
static inline V3 v3(num x, num y, num z) {
  V3 r;
  r.x = x;
  r.y = y;
  r.z = z;
  return r;
}
static inline V3 add(const V3 &a, const V3 &b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline V3 less(const V3 &a, const V3 &b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline V3 mul(const V3 &a, num k) { return v3(a.x * k, a.y * k, a.z * k); }
static inline V3 mad(const V3 &a, const V3 &b, num k) { return v3(a.x + b.x * k, a.y + b.y * k, a.z + b.z * k); }
static inline V3 mix3(const V3 &a, const V3 &b, num k) { return v3(a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k, a.z + (b.z - a.z) * k); }
static inline num dot(const V3 &a, const V3 &b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V3 cross(const V3 &a, const V3 &b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline V3 unit(const V3 &a) {
  const num l = sqrt(a.x * a.x + a.y * a.y + a.z * a.z);
  return l > 1e-9 ? v3(a.x / l, a.y / l, a.z / l) : v3(0, 1, 0);
}
// The camera. Flat (iso): f is screen units per metre, depth runs over 2 * far. Perspective: f is the focal length in screen units.
bool camFlat = true;
num camF = 8, camCX = 360, camCY = 420, camFar = 400;
V3 camE, camR, camU, camD;  // eye, right, up, forward
void look(const V3 &eye, const V3 &at, const V3 &up) {
  camE = cp(eye);
  camD = unit(less(at, eye));
  camR = unit(cross(camD, up));
  camU = cross(camR, camD);
}
num sX = 0, sY = 0, sZ = 0;  // where the last point landed
bool toScreen(num x, num y, num z) {
  const num dx = x - camE.x, dy = y - camE.y, dz = z - camE.z, a = dx * camR.x + dy * camR.y + dz * camR.z, b = dx * camU.x + dy * camU.y + dz * camU.z, c = dx * camD.x + dy * camD.y + dz * camD.z;
  if (camFlat) {
    sX = (camCX + a * camF) * tS + tX;
    sY = (camCY - b * camF) * tS + tY;
    sZ = clamp(.5 + c / (2 * camFar), 0, .9999);
    return true;
  }
  if (c < .25) return false;
  sX = (camCX + a * camF / c) * tS + tX;
  sY = (camCY - b * camF / c) * tS + tY;
  sZ = 2 - .25 / c;
  return true;
}
num light(num nx, num ny, num nz) {  // sun from the upper left, sky from above
  const num d = nx * -.48 + ny * .78 + nz * .40;
  return .52 + .50 * fmax(0, d) + .10 * ny;
}
void tri3(num ax, num ay, num az, num bx, num by, num bz, num cx, num cy, num cz, num ua, num va, num ub, num vb, num uc, num vc) {
  if (!toScreen(ax, ay, az)) return;
  const num x0 = sX, y0 = sY, z0 = sZ;
  if (!toScreen(bx, by, bz)) return;
  const num x1 = sX, y1 = sY, z1 = sZ;
  if (!toScreen(cx, cy, cz)) return;
  vput(x0, y0, z0, ua, va);
  vput(x1, y1, z1, ub, vb);
  vput(sX, sY, sZ, uc, vc);
}
// Four corners in order. The kind and colours are whatever is set; u v run from 0 to U, V.
void face(num ax, num ay, num az, num bx, num by, num bz, num cx, num cy, num cz, num dx, num dy, num dz, num U = 1, num V = 0) {
  if (K0 < 1) {
    tri3(ax, ay, az, bx, by, bz, cx, cy, cz, 1, 0, 1, 0, 1, 0);
    tri3(ax, ay, az, cx, cy, cz, dx, dy, dz, 1, 0, 1, 0, 1, 0);
  } else {
    tri3(ax, ay, az, bx, by, bz, cx, cy, cz, 0, 0, U, 0, U, V);
    tri3(ax, ay, az, cx, cy, cz, dx, dy, dz, 0, 0, U, V, 0, V);
  }
}
void plain(int c, num a = 1) {
  kind(0, 0, 0, 0);
  tint(c, a);
}
// An upright box turned by yaw about its middle. l along the heading, w across, from y0 to y1. taper shrinks the top.
void block3(num x, num z, num yaw, num l, num w, num y0, num y1, int c, num taperL = 1, num taperW = 1, num shift = 0, int top = -1, num a = 1) {
  const num cs = cos(yaw), sn = sin(yaw), hl = l * .5, hw = w * .5, tl = hl * taperL, tw_ = hw * taperW;
  num bx[4], bz[4], tx[4], tz[4];
  for (int i = 0; i < 4; i++) {
    const num p = i == 0 || i == 3 ? 1 : -1, q = i < 2 ? 1 : -1;
    bx[i] = x + cs * p * hl - sn * q * hw;
    bz[i] = z + sn * p * hl + cs * q * hw;
    tx[i] = x + cs * (p * tl + shift) - sn * q * tw_;
    tz[i] = z + sn * (p * tl + shift) + cs * q * tw_;
  }
  kind(0, 0, 0, 0);
  for (int i = 0; i < 4; i++) {
    const int j = (i + 1) % 4;
    const num ex = bx[j] - bx[i], ez = bz[j] - bz[i], L = hypot(ex, ez), nx = L > 0 ? ez / L : 0, nz = L > 0 ? -ex / L : 0;
    if (camFlat && nx * camD.x + nz * camD.z > .02 && taperL > .95 && taperW > .95) continue;  // faces away
    tint(lit(c, light(nx, .15, nz)), a);
    face(bx[i], y0, bz[i], bx[j], y0, bz[j], tx[j], y1, tz[j], tx[i], y1, tz[i]);
  }
  tint(lit(top < 0 ? c : top, light(0, 1, 0)), a);
  face(tx[0], y1, tz[0], tx[1], y1, tz[1], tx[2], y1, tz[2], tx[3], y1, tz[3]);
}
void flat3(num x0, num z0, num x1, num z1, num y) { face(x0, y, z0, x1, y, z0, x1, y, z1, x0, y, z1, x1 - x0, z1 - z0); }
void ground3(num x0, num z0, num x1, num z1, num y) {  // like flat3, but its texture stays put when the piece moves with the camera
  if (x1 <= x0 || z1 <= z0) return;
  tri3(x0, y, z0, x1, y, z0, x1, y, z1, x0, z0, x1, z0, x1, z1);
  tri3(x0, y, z0, x1, y, z1, x0, y, z1, x0, z0, x1, z1, x0, z1);
}
void disc3(num x, num y, num z, num r, int n, num ratio = 1, num yaw = 0) {  // on the ground
  const num cs = cos(yaw), sn = sin(yaw);
  for (int i = 0; i < n; i++) {
    const num a = TAU * i / n, b = TAU * (i + 1) / n, ax = cos(a) * r, az = sin(a) * r * ratio, bx = cos(b) * r, bz = sin(b) * r * ratio;
    tri3(x, y, z, x + ax * cs - az * sn, y, z + ax * sn + az * cs, x + bx * cs - bz * sn, y, z + bx * sn + bz * cs, 1, 0, K1, 0, K1, 0);
  }
}
void ball3(const V3 &p, num r, int c, int n = 8, num squash = 1, num a = 1) {  // shaded per corner
  kind(0, 0, 0, 0);
  const int m = idiv(n, 2);
  for (int i = 0; i < m; i++)
    for (int j = 0; j < n; j++) {
      const num a0 = PI * i / m, a1 = PI * (i + 1) / m, b0 = TAU * j / n, b1 = TAU * (j + 1) / n;
      const num s0 = sin(a0), s1 = sin(a1), c0 = cos(a0), c1 = cos(a1), x0 = cos(b0), z0 = sin(b0), x1 = cos(b1), z1 = sin(b1);
      for (int t = 0; t < 6; t++) {
        const int q = t == 0 || t == 3 ? 0 : t == 1 ? 1 : t == 2 || t == 4 ? 2 : 3;
        const num s = q == 0 || q == 1 ? s0 : s1, y = q == 0 || q == 1 ? c0 : c1, x = q == 0 || q == 3 ? x0 : x1, z = q == 0 || q == 3 ? z0 : z1;
        if (!toScreen(p.x + s * x * r, p.y + y * r * squash, p.z + s * z * r)) return;
        const num h = pow(fmax(0, s * x * -.40 + y * .80 + s * z * .45), 18) * .45;
        tint(mix(lit(c, light(s * x, y, s * z)), WHITE, h), a);
        vput(sX, sY, sZ, 1, 0);
      }
    }
}
// ============================================================================
//  The system: pointer and keys, widgets, the boot sequence, the home screen,
//  icons, and The Strip, which carries things from any app into any other.
// ============================================================================
enum { A_MINI = 0, A_SNAKE, A_CAM, A_MAPS, A_MAIL, A_CALC, A_SUB, A_WALLS, A_STRIP, A_GUIDE, A_N };
const Str APP_ID[] = {"mini", "snake", "camera", "maps", "mail", "calc", "sublevel", "walls", "strip", "guide"};
const Str APP_NAME[] = {"Gridlock Mini", "Snake Cubed", "Camera", "OOrwell Maps", "Mail", "Calculator", "Sublevel", "Walls", "The Strip", "Read Me"};

struct Ev {
  int phase = 0;
  num x = 0, y = 0;
};
struct Ptr {
  bool down = false, hit = false, up = false, drag = false;
  num x = 0, y = 0, sx = 0, sy = 0, dx = 0, dy = 0, t = 0, vy = 0;
};
// Something on The Strip: sixteen numbers that any app can read, and what it was to begin with.
struct Item {
  int kind = 0, tint = 0xf7b51c, a = 0;
  Str name, data;
  num loop[16] = {};
  num x = 0, z = 0;
};
enum { IT_PHOTO = 0, IT_BEAT, IT_PLACE, IT_NUMBER, IT_MAIL, IT_RUN, IT_SLITHER, IT_WALL };
const Str ITEM_NAME[] = {"photo", "beat", "place", "number", "letter", "drive", "slither", "wallpaper"};
struct Sys {
  int app = -1, wall = 0, pal = 0, act = -1;
  num open = 0, fold = 0, bootT = 0, unlock = 0, t = 0, wallT = 0, speed = 1, drawer = 0, sayT = 0, energy = 0, homeT = 0, shake = 0, grab = -1;
  bool ready = false, react = true, closing = false, drawerOn = false, clockHour = true;
  Str say;
  Clock clk;
  num askClock = 0;
};
Sys S;
Ptr P;
Vec<Ev> events;
Vec<int> pressed;  // keys since the last frame, oldest first
bool keyOn[16] = {};
Str typed;
bool uiOn = true, wantClose = false;
num wheelY = 0, dtNow = 1 / 60.0;
Vec<Item> strip;
//#native
static Host *H = nullptr;
//#end

// ---- what the apps provide ----
bool editingText();
void miniTick(num dt);
void miniDraw();
void miniEnter();
bool miniGive(Item &it);
Str miniTake(const Item &it);
void snakeTick(num dt);
void snakeDraw();
bool snakeGive(Item &it);
Str snakeTake(const Item &it);
void camDraw();
void camTick(num dt);
bool camGive(Item &it);
void mapsDraw();
void mapsWidget(num x, num y, num w, num h);
bool mapsGive(Item &it);
Str mapsTake(const Item &it);
void mailTick(num dt);
void mailDraw();
int mailUnread();
bool mailGive(Item &it);
Str mailTake(const Item &it);
void calcDraw();
bool calcGive(Item &it);
Str calcTake(const Item &it);
void subDraw();
void subWidget(num x, num y, num w, num h);
bool subGive(Item &it);
Str subTake(const Item &it);
void subPost();
void wallsDraw();
void stripDraw();
void guideDraw();

void blip(int id, num gain = 1) { synth().blip(id, gain); }
void say(const Str &s) {
  S.say = s;
  S.sayT = 2.6;
}
bool hasKey(int k) {  // takes a key press if there is one
  for (int i = 0; i < len(pressed); i++)
    if (pressed[i] == k) {
      cut(pressed, i);
      return true;
    }
  return false;
}

// ---- touch -----------------------------------------------------------------
bool within(num px, num py, num x, num y, num w, num h) { return px >= x && py >= y && px < x + w && py < y + h; }
bool gestureInside(num x, num y, num w, num h) {
  return within(P.sx, P.sy, x, y, w, h) && within(P.x, P.y, x, y, w, h);
}
bool tap(num x, num y, num w, num h) {
  if (!uiOn || !P.up || P.drag || !gestureInside(x, y, w, h)) return false;
  P.up = false;
  return true;
}
bool held(num x, num y, num w, num h) { return uiOn && P.down && within(P.sx, P.sy, x, y, w, h); }
bool struck(num x, num y, num w, num h) { return uiOn && P.hit && within(P.x, P.y, x, y, w, h); }
bool button(num x, num y, num w, num h, const Str &s, int c, int ink, num size = 19, num r = 14) {
  const bool d = held(x, y, w, h) && within(P.x, P.y, x, y, w, h);
  grad(x, y, w, h, r, lit(c, d ? .82 : 1.08), lit(c, d ? .78 : .94));
  edge(x, y, w, h, r, 1, WHITE, .12);
  txt(s, x + w * .5, y + h * .5, size, 13, ink, 0);
  if (!tap(x, y, w, h)) return false;
  blip(BL_TAP);
  return true;
}
bool chip(num x, num y, num w, num h, const Str &s, bool on, int c = 0xf7b51c, num size = 16) {
  const bool d = held(x, y, w, h);
  rr(x, y, w, h, h * .5, on ? c : WHITE, on ? 1 : d ? .18 : .09);
  txt(s, x + w * .5, y + h * .5, size, 12, on ? INK : PAPER, 0, on ? 1 : .86);
  if (!tap(x, y, w, h)) return false;
  blip(BL_TAP);
  return true;
}
num slider(num v, num x, num y, num w, int c) {  // 0..1
  if (held(x - 12, y - 18, w + 24, 36)) v = sat((P.x - x) / w);
  rr(x, y - 3, w, 6, 3, WHITE, .14);
  rr(x, y - 3, fmax(6, w * v), 6, 3, c);
  shade(x + w * v - 11, y - 9, 22, 22, 11, 5, BLACK, .5);
  disc(x + w * v, y, 11, PAPER);
  return v;
}
num knob(num v, num x, num y, num r, const Str &label, int c, num rest = .5) {  // 0..1, drag up and down
  const bool h = held(x - r - 6, y - r - 6, r * 2 + 12, r * 2 + 26);
  if (h && !P.hit) v = sat(v - P.dy * .0055 + P.dx * .0025);
  if (h) S.grab = 1;
  const num a = PI * .75 + v * PI * 1.5, z = PI * .75 + rest * PI * 1.5;
  shade(x - r + 2, y - r + 5, r * 2 - 4, r * 2 - 4, r, 7, BLACK, .55);
  grad(x - r + 5, y - r + 5, r * 2 - 10, r * 2 - 10, r, 0x4a4656, 0x23212c);
  disc(x, y - 1, r - 9, 0x34313e);
  arc(x, y, r, 3.4, PI * .75, PI * 2.25, WHITE, .12);
  arc(x, y, r, 3.4, fmin(a, z), fmax(a, z) + .01, c, h ? 1 : .92);
  ln(x + cos(a) * (r - 17), y + sin(a) * (r - 17), x + cos(a) * (r - 9), y + sin(a) * (r - 9), 3.2, PAPER);
  txt(label, x, y + r + 9, 12.5, 11, h ? c : MUTE, 0);
  return v;
}
struct Scroll {
  num y = 0, v = 0;
  bool on = false;
};
void scroll(Scroll &s, num x, num y, num w, num h, num total) {  // call before drawing the list
  const num top = fmax(0, total - h);
  if (uiOn && P.hit && within(P.x, P.y, x, y, w, h)) {
    s.on = true;
    s.v = 0;
  }
  if (!P.down) s.on = false;
  if (s.on && P.drag) {
    s.y -= P.dy * (s.y < 0 || s.y > top ? .4 : 1);
    s.v = -P.vy;
  } else if (!s.on) {
    s.y += s.v * dtNow;
    s.v *= exp(-3.2 * dtNow);
    if (s.y < 0) s.y = damp(s.y, 0, 14, dtNow);
    if (s.y > top) s.y = damp(s.y, top, 14, dtNow);
  }
  if (uiOn && wheelY != 0 && within(P.x, P.y, x, y, w, h)) {
    s.y = clamp(s.y + wheelY, 0, top);
    wheelY = 0;
  }
}
void scrollBar(const Scroll &s, num x, num y, num h, num total) {
  if (total > h + 1) rr(x, y + h * clamp(s.y / total, 0, 1), 4, h * h / total, 2, WHITE, .22);
}
// A keyboard for the finger. Letters go where typed ones go.
int kbMode = 0;
Str padTyped;  // from the glass; read with the next frame, like any other key
Vec<int> padPressed;
void keyboard(num y) {
  // Four rows end at y + 220, clear of the Home gesture below.
  const num keyH = 48, pitch = 54;
  const Str rows[] = {"qwertyuiop", "asdfghjkl", "zxcvbnm", "1234567890", "@#$%&*()-", "!?'\":;/"};
  rr(0, y, 720, 840 - y, 0, 0x17151f, .97);
  ln(0, y, 720, y, 1, WHITE, .10);
  for (int r = 0; r < 3; r++) {
    const Str q = rows[r + (kbMode == 2 ? 3 : 0)];
    const int n = len(q);
    const num kw = 66, x0 = 360 - n * kw * .5 - .0;
    for (int i = 0; i < n; i++) {
      Str c = sub(q, i, 1);
      if (kbMode == 1) c = chr(ord(c, 0) - 32);
      const num x = x0 + i * kw + 3, ky = y + 10 + r * pitch;
      const bool d = held(x, ky, kw - 6, keyH);
      rr(x, ky + 2, kw - 6, keyH, 9, BLACK, .5);
      rr(x, ky, kw - 6, keyH, 9, d ? PINE : 0x3a3745);
      txt(c, x + kw * .5 - 3, ky + keyH * .5, 23, 9.5, d ? INK : PAPER, 0);
      if (tap(x, ky, kw - 6, keyH)) {
        padTyped += c;
        blip(BL_KEY);
        if (kbMode == 1) kbMode = 0;
      }
    }
  }
  const num b = y + 10 + 2 * pitch;
  if (button(12, b, 100, keyH, kbMode == 1 ? "SHIFT" : "Shift", kbMode == 1 ? PINE : 0x2a2833, kbMode == 1 ? INK : PAPER, 15, 9)) kbMode = kbMode == 1 ? 0 : 1;
  if (button(608, b, 100, keyH, "\222", 0x2a2833, PAPER, 24, 9)) padPressed.push_back(KEY_BKSP);
  const num l = y + 10 + 3 * pitch;
  if (button(12, l, 100, keyH, kbMode == 2 ? "abc" : "123", 0x2a2833, PAPER, 16, 9)) kbMode = kbMode == 2 ? 0 : 2;
  if (button(118, l, 60, keyH, ",", 0x3a3745, PAPER, 22, 9)) padTyped += ",";
  if (button(184, l, 352, keyH, "space", 0x3a3745, PAPER, 16, 9)) padTyped += " ";
  if (button(542, l, 60, keyH, ".", 0x3a3745, PAPER, 22, 9)) padTyped += ".";
  if (button(608, l, 100, keyH, "return", PINE, INK, 16, 9)) padPressed.push_back(KEY_ENTER);
}

// ---- time ------------------------------------------------------------------
const Str DAYS[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
const Str MONTHS[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
Str two(int n) { return (n < 10 ? "0" : "") + str(n); }
Str timeText() { return S.clk.h24 ? two(S.clk.hour) + ":" + two(S.clk.min) : str((S.clk.hour + 11) % 12 + 1) + ":" + two(S.clk.min); }
Str dateText() { return len(S.clk.date) ? ascii(S.clk.date) : DAYS[S.clk.wday % 7] + ", " + MONTHS[(S.clk.mon + 11) % 12] + " " + str(S.clk.day); }

// ---- the emblem: a pineapple with a bite taken out -------------------------
void leaf(num x, num y, num a, num L, num w, int c, num k) {
  const num ux = sin(a), uy = -cos(a), bend = a * .35, tx = x + sin(a + bend) * L, ty = y - cos(a + bend) * L, mx = x + ux * L * .45, my = y + uy * L * .45;
  Vec<num> p = {x - uy * w * .30, y + ux * w * .30, mx - uy * w * .5, my + ux * w * .5, tx, ty, mx + uy * w * .5, my - ux * w * .5, x + uy * w * .30, y - ux * w * .30};
  poly(p, lit(c, k), 1, w * .06);
}
void pineapple(num x, num y, num s, int c0 = 0xffd23f, int c1 = 0xe8781c, int green = 0x46b562, num a = 1) {  // s: height with the crown
  const num was = gA, cy = y + s * .165, rx = s * .245, ry = s * .335;
  gA *= a;
  const num T[] = {-1.05, 1.05, -.68, .68, -.33, .33, 0}, G[] = {.20, .20, .28, .28, .34, .34, .39}, K[] = {.70, .74, .82, .88, .98, 1.04, 1.16};
  for (int i = 0; i < 7; i++) leaf(x, cy - ry * .84, T[i], s * G[i], s * .13, green, K[i]);
  const num d = s * .083;  // half a scale
  for (int j = -5; j <= 5; j++)
    for (int i = -4; i <= 4; i++) {
      if ((i + j) & 1) continue;
      const num mx = i * d, my = j * d * 1.08;
      if (mx * mx / (rx * rx * 1.25) + my * my / (ry * ry * 1.2) > 1) continue;
      if (hypot(mx - rx * 1.02, my + ry * .30) < s * .105 || hypot(mx - rx * 1.10, my - ry * .10) < s * .115) continue;
      Vec<num> p;
      for (int k = 0; k < 16; k++) {
        const num t = k / 4.0, q = t - int(t);
        const int e = int(t);
        num px = mx + (e == 0 ? q : e == 1 ? 1 - q : e == 2 ? -q : q - 1) * d * .93, py = my + (e == 0 ? q - 1 : e == 1 ? q : e == 2 ? 1 - q : -q) * d * 1.0;
        const num r = sqrt(px * px / (rx * rx) + py * py / (ry * ry));
        if (r > 1) {
          px /= r;
          py /= r;
        }
        for (int b = 0; b < 2; b++) {  // two teeth
          const num bx = b ? rx * 1.10 : rx * 1.02, by = b ? ry * .10 : -ry * .30, br = b ? s * .115 : s * .105, h = hypot(px - bx, py - by);
          if (h < br && h > 1e-6) {
            px = bx + (px - bx) * br / h;
            py = by + (py - by) * br / h;
          }
        }
        p.push_back(x + px);
        p.push_back(cy + py);
      }
      const num v = my / ry * .5 + .5, side = 1.06 - .30 * sat(mx / rx * .6 + .4);
      poly(p, lit(mix(c0, c1, v), side), 1, 0);
      if (s > 60) disc(x + mx, cy + my, d * .15, mix(c1, 0x7a3208, .5), .55);
    }
  gA = was;
}

// ---- the boot sequence: a Moebius strip in braille, 256 colours, shaded ----
const int DW = 240, DH = 280, BC = 120, BR = 70;  // dots, then cells of 2 x 4 dots
const int NU = 880, NV = 84;                      // points along the band and across it, at most
const num HALFW = .38;
// First points of the band are placed, as many as there are dots to fill, which is linear across the band and cheap. Then only what
// is in front is lit. What never moves is worked out once.
// The dots of a cell lie next to each other in memory: the band runs down through many rows, and this is twice as fast.
static inline int dotAt(int x, int y) { return ((y >> 2) * BC + (x >> 1)) * 8 + (y & 3) * 2 + (x & 1); }
Vec<float> dotZ, dotL, dotH, dotS;          // of each dot: how near, how light, hue, saturation
Vec<int> dotI;                              // the point of the band in it, or -1
Vec<num> floorS;                            // where the band's shadow falls
Vec<num> colF, colD, colC, colM, colN;      // of each slice: how far along, how fast it turns, cosine of its angle, step across, two directions
Vec<int> wordInk, colInk, rowInk;                 // which texel of the letters: along, on either side, and across
Vec<num> floorF, floorH;                    // the floor's dots
Vec<int> floorG, floorQ;
struct Ink {
  int q = 0, i = 0, at = 0;
  num v = 0;
  bool on = false;
};
Vec<Ink> inks;                              // the dots of the two lines of lettering, with their shadows
Vec<num> sweepL, hueC, hueS, darkL, riseL;
int cube(num v) {  // the steps of the terminal's 6 x 6 x 6 colours
  return v < .19 ? 0 : v < .45 ? 95 : v < .61 ? 135 : v < .765 ? 175 : v < .92 ? 215 : 255;
}
int term256(num h, num s, num v) {
  const int c = hsv(h, s, v);
  return (cube((c >> 16) / 255.0) << 16) | (cube(((c >> 8) & 255) / 255.0) << 8) | cube((c & 255) / 255.0);
}
num angleOf(num y, num x) {  // atan2 in turns, to a ten thousandth of a turn
  const num a = fabs(x), b = fabs(y), q = fmin(a, b) / fmax(fmax(a, b), 1e-9), s = q * q;
  num r = (((-.0464964749 * s + .15931422) * s - .327622764) * s * q + q) / TAU;
  if (b > a) r = .25 - r;
  if (x < 0) r = .5 - r;
  return y < 0 ? -r : r;
}
int inkCol(const Str &s, num u) {  // the column of the letters' picture that is u ems along the line, or -1
  const int n = len(s);
  num x = u;
  for (int i = 0; i < n; i++) {
    const GlyphAt &g = glyphs[glyphOf(ord(s, i))];
    if (x < g.adv) {
      const int px = int(GX + x * EM);
      return px < 0 || px >= CELL ? -1 : g.y * AW + g.x + px;
    }
    x -= g.adv;
  }
  return -1;
}
int inkRow(num v) {  // and the row: v 0..1 from the top of the capitals to the baseline
  const int py = int(GY - (.70 - v * .70) * EM);
  return py < 0 || py >= CELLH ? -1 : py * AW;
}
bool inkAt(const Str &s, num u, num v, num w) {  // is there a letter here?
  const int a = inkCol(s, u), b = inkRow(v);
  return a >= 0 && b >= 0 && ATLAS.px[a + b] / 255.0 * SPREAD < w;
}
const Str BANDTEXT = "OMINOUS INDUSTRIES \204 ";
num bandW = 1;
void moebius(num t, num scale, num cx, num cy, num bright) {  // into the dots
  // The half turn is not spread evenly: most of the band stands up and the twist is one clear fold that travels across the front.
  const num yaw = t * 1.15, pit = .46 + .12 * sin(t * .9), fold = PI * .5 - yaw + 1.35 - t * .80, h0 = 1.22 + .16 * sin(t * 1.3), ca = cos(yaw), sa = sin(yaw), cb = cos(pit), sb = sin(pit);
  const num W = bandW, la = t * 2.0, lx = -.55 * cos(la * .4), ly = .74, lz = .55 + .2 * sin(la * .4);
  const num ll = sqrt(lx * lx + ly * ly + lz * lz), sx = lx / ly, sz = lz / ly;
  num u = 0;
  int n = 0;
  while (u < TAU && n < NU) {
    const int i = n++;
    const num cu = cos(u), su = sin(u), f0 = (u - fold) / TAU + 40.5, f = f0 - floor(f0), q0 = sat((f - .27) / .46), h = h0 + PI * (.22 * f + .78 * q0 * q0 * (3 - 2 * q0)), ch = cos(h), sh = sin(h);
    colF[i] = f;
    colD[i] = .5 * (.22 + .78 * 6 * q0 * (1 - q0) / .46);
    colC[i] = ch;
    // the middle of the slice and the way across it, both already turned
    const num x0 = cu * ca - su * sa, z1 = cu * sa + su * ca, y0 = z1 * sb, z0 = z1 * cb;
    const num xv = ch * x0, zv1 = ch * z1, yv = sh * cb + zv1 * sb, zv = zv1 * cb - sh * sb;
    // The way along the middle and the way across are at right angles, so the normal is r * (a,b,c) - v * turn * (d,e,f), its length known
    colN[i * 6] = -sh * x0;
    colN[i * 6 + 1] = ch * cb - sh * z1 * sb;
    colN[i * 6 + 2] = -ch * sb - sh * z1 * cb;
    colN[i * 6 + 3] = -z1;
    colN[i * 6 + 4] = x0 * sb;
    colN[i * 6 + 5] = x0 * cb;
    // as many points across as there are dots to fill: fewer where it is far away or seen from its edge
    const num near_ = fmax(z0 + zv * HALFW, z0 - zv * HALFW), wide = sqrt(xv * xv + yv * yv) + fabs(zv) * .5;
    const num big = scale * 3.6 / (3.6 - near_);
    const int m = imax(3, imin(NV, int(wide * 2 * HALFW * big * 1.15) + 1));
    // and the next slice one dot further along, measured at the edge that moves most
    num most = 0;
    for (int e = -1; e <= 1; e += 2) {
      const num v = e * HALFW, a = 1 + v * ch, b = v * colD[i], dx = b * colN[i * 6] + a * colN[i * 6 + 3], dy = b * colN[i * 6 + 1] + a * colN[i * 6 + 4], dz = b * colN[i * 6 + 2] + a * colN[i * 6 + 5];
      most = fmax(most, sqrt(dx * dx + dy * dy) + fabs(dz) * .5);
    }
    u += clamp(.92 / (most * big), TAU / NU, .03);
    const num dv = 2 * HALFW / m;
    colM[i] = dv;
    // off the glass on one side altogether, as most of it is while it flies apart
    const num ka = scale * 3.6 / (3.6 - z0 + HALFW * zv), kb = scale * 3.6 / (3.6 - z0 - HALFW * zv), xa = (x0 - HALFW * xv) * ka, xb = (x0 + HALFW * xv) * kb, ya = (y0 - HALFW * yv) * ka, yb = (y0 + HALFW * yv) * kb;
    const bool gone = fmax(xa, xb) < -cx || fmin(xa, xb) > DW - cx || fmax(ya, yb) < cy - DH || fmin(ya, yb) > cy;
    for (int j = 0; j < m && !gone; j++) {
      const num v = (j + .5) * dv - HALFW, z = z0 + v * zv, k = scale * 3.6 / (3.6 - z);
      const int ix = int(cx + (x0 + v * xv) * k), iy = int(cy - (y0 + v * yv) * k);
      if (ix < 0 || iy < 0 || ix >= DW || iy >= DH) continue;
      const int q = dotAt(ix, iy);
      if (z <= dotZ[q]) continue;
      dotZ[q] = float(z);
      dotI[q] = i * 128 + j;
    }
    for (int j = 0; j < 24; j++) {  // its shadow on the floor, whose squares are much larger
      const num v = ((j + .5) / 12 - 1) * HALFW, s = y0 + v * yv + 1.02;
      const int gx = int((x0 + v * xv - sx * s + 2.4) * 20), gz = int((z0 + v * zv - sz * s + 2.4) * 20);
      if (gx >= 0 && gx < 96 && gz >= 0 && gz < 96) floorS[gz * 96 + gx] = 1;
    }
  }
  // One side: a second lap comes back on what looked like the other face. Colours and words need two laps to close.
  for (int i = 0; i < n; i++)
    for (int b = 0; b < 2; b++) {
      const num w = (colF[i] + b) * 1.5 + t * 1.2 / W;
      colInk[i * 2 + b] = wordInk[int((w - floor(w)) * len(wordInk))];
    }
  const num hn = 1 / sqrt((lx * lx + ly * ly) / ll / ll + (lz / ll + 1) * (lz / ll + 1)), l1 = lx / ll, l2 = ly / ll, l3 = lz / ll, inkMax = .075 / SPREAD * 255;
  for (int q = 0; q < DW * DH; q++) {
    const int who = dotI[q];
    if (who < 0) continue;
    const int i = who >> 7, j = who & 127;
    const num v = (j + .5) * colM[i] - HALFW, ro = 1 + v * colC[i], vh = v * colD[i], nl = 1 / sqrt(ro * ro + vh * vh), ra = ro * nl, va = vh * nl;
    const num mx = ra * colN[i * 6] - va * colN[i * 6 + 3], my = ra * colN[i * 6 + 1] - va * colN[i * 6 + 4], mz = ra * colN[i * 6 + 2] - va * colN[i * 6 + 5];
    const int back = mz < 0 ? 1 : 0;
    const num az2 = fabs(mz), l = (mx * l1 + my * l2 + mz * l3) * (back ? -1 : 1), g = fmax(0, (l + az2) * hn), g2 = g * g, g4 = g2 * g2, g8 = g4 * g4, g16 = g8 * g8, sp = g16 * g16 * g2, rim = 1 - az2;
    const int a = colInk[i * 2 + back], b = rowInk[int((v + HALFW) * (.5 / HALFW * NV)) * 2 + back];
    const bool letter = a >= 0 && b >= 0 && ATLAS.px[a + b] < inkMax;
    num lum = .10 + .70 * fmax(0, l) + rim * rim * rim * .30 + (fabs(v) > .92 * HALFW ? .42 : 0);
    lum *= letter ? .22 : 1;
    dotL[q] = (lum + sp * .9) * bright;
    dotH[q] = (colF[i] + back) * .5 + t * .12;
    dotS[q] = letter ? .3 : clamp(1 - sp * 1.2, .05, 1);
  }
}
void asciiLine(const Str &s, num x, num y, num size, num weight, int at) {  // lettering made of dots; x y in dots, size too
  const num w = tw(s, size);
  const int x0 = int(x - w * .5);
  for (int j = -3; j < size * .75 + 3; j++)
    for (int i = -2; i < w + 3; i++) {
      const int px = x0 + i, py = int(y) + j;
      if (px < 0 || px >= DW || py < 0 || py >= DH) continue;
      Ink k;
      k.q = dotAt(px, py);
      k.i = i;
      k.at = at + i + 2;
      k.v = j / (size * .70);
      k.on = k.v >= 0 && k.v <= 1.02 && i >= 0 && inkAt(s, (i + .5) / size, k.v, weight);
      if (k.on || inkAt(s, (i - 1.5) / size, (j - 1.7) / (size * .70), weight)) inks.push_back(k);
    }
}
void asciiLight(num w, int at, num hue, num t, num shown) {  // what of a line changes: a light runs along it
  const num run = fmod(t * .55, 1.5) - .25;
  for (int i = -2; i < w + 3; i++) {
    const num e = (i / w - run) * 9;
    sweepL[at + i + 2] = i > w * shown ? -1 : exp(-e * e);
    sweepL[at + i + 2 + 512] = hue + i / w * .55;
  }
}
const num BAYER[] = {.0625, .5625, .8125, .3125, .1875, .6875, .9375, .4375};
const Str BOOTLOG[] = {"hinge ............ moving", "glass ............ both halves", "one side ......... confirmed", "pineapple ........ bitten", "mail ............. sorted", "tempo ............ locked", "city ............. still there"};
void bootMake() {  // once
  dotZ = floats(DW * DH);
  dotL = floats(DW * DH);
  dotH = floats(DW * DH);
  dotS = floats(DW * DH);
  dotI.resize(DW * DH);
  floorS.resize(96 * 96);
  colF.resize(NU);
  colD.resize(NU);
  colC.resize(NU);
  colM.resize(NU);
  colN.resize(NU * 6);
  bandW = tw(BANDTEXT, 1);
  for (int i = 0; i < int(bandW * EM); i++) wordInk.push_back(inkCol(BANDTEXT, (i + .5) / EM));
  colInk.resize(NU * 2);
  sweepL.resize(1024);
  for (int j = 0; j < NV; j++) {
    const num v = ((j + .5) / NV * 2 - 1) * HALFW;
    for (int b = 0; b < 2; b++) rowInk.push_back(fabs(v) < .60 * HALFW ? inkRow(v * (b ? 1 : -1) / .23 * .5 + .5) : -1);
  }
  for (int py = 146; py < 206; py++)
    for (int px = 0; px < DW; px++) {
      const num z = 3.6 - 1.02 * 66 * 3.6 / (py - 98), x = (px - 120) * (3.6 - z) / (66 * 3.6);  // where this dot meets the floor
      const int gx = int((x + 2.4) * 20), gz = int((z + 2.4) * 20);
      const num lx = fabs(fmod(fabs(x) + .25, .5) - .25), lz = fabs(fmod(fabs(z) + .25, .5) - .25);
      floorF.push_back(exp(-(x * x + z * z) * .30) * (fmin(lx, lz * .8) < .026 ? .40 : .17));
      floorG.push_back(gx > 0 && gx < 95 && gz > 0 && gz < 95 ? gz * 96 + gx : -1);
      floorH.push_back(.74 + x * .10);
      floorQ.push_back(dotAt(px, py));
    }
  asciiLine("LOADING", 120, 209, 15, .062, 0);
  asciiLine("Ominous Industries", 120, 225, 24, .055, 256);
  for (int i = 0; i < 1024; i++) {
    hueC.push_back(cos((i + .5) / 1024 * TAU));
    hueS.push_back(sin((i + .5) / 1024 * TAU));
  }
  for (int i = 0; i < 720; i++) riseL.push_back(fmin(1, .36 + pow((i + .5) / 1024, .8) * .85));
  for (int i = 0; i < 8; i++) darkL.push_back(pow(BAYER[i] / 1.12, 1 / .75));
}
void bootDraw() {
  const num t = S.bootT, out = ease(S.unlock), a = gA;
  for (int i = 0; i < DW * DH; i++) {
    dotZ[i] = -9;
    dotL[i] = 0;
    dotI[i] = -1;
  }
  for (int i = 0; i < 96 * 96; i++) floorS[i] = 0;
  const num in_ = easeOut(t / .55), done = sat((t - .05) / 2.1);
  gA = a * (1 - out);
  rr(0, 0, 720, 840, 0, 0x05050a);
  glow(360, 330, 460, 0x3a1d6e, .34 * in_);
  glow(360, 330, 250, 0x0f6b6b, .30 * in_);
  moebius(t * 1.25, 70 * (.35 + .65 * in_) * (1 + out * 2.2), 120, 98, in_);
  for (int i = 0; i < 60 * DW; i++) {  // floor
    const int q = floorQ[i], g = floorG[i];
    if (dotI[q] >= 0) continue;
    const num sh = g >= 0 ? (floorS[g] + floorS[g + 1] + floorS[g + 96] + floorS[g - 96] + floorS[g - 1]) / 5 : 0;
    dotL[q] = floorF[i] * in_ * (1 - sh * .93);
    dotH[q] = floorH[i];
    dotS[q] = .75;
  }
  asciiLight(tw("LOADING", 15), 0, .10 + t * .1, t, ease(t / .35));
  asciiLight(tw("Ominous Industries", 24), 256, .48 + t * .1, t, ease((t - .1) / .5));
  for (const Ink &k : inks) {
    const num sweep = sweepL[k.at];
    if (sweep < 0 || (!k.on && dotZ[k.q] >= 9)) continue;
    dotL[k.q] = k.on ? .72 + .20 * (1 - k.v) + sweep : .15;
    dotH[k.q] = sweepL[k.at + 512];
    dotS[k.q] = k.on ? .80 - sweep * .7 : 1;
    dotZ[k.q] = k.on ? 9 : 8;
  }
  // the bar
  for (int j = 0; j < 5; j++)
    for (int i = 0; i < 188; i++) {
      const int q = dotAt(26 + i, 249 + j);
      const bool rim = j == 0 || j == 4 || i == 0 || i == 187, on = i < 188 * done;
      dotL[q] = rim ? .34 : on ? .60 + .4 * exp(-(188 * done - i) * .10) : (i + j) % 4 == 0 ? .13 : 0;
      dotH[q] = i / 188.0 * .8 + t * .15;
      dotS[q] = rim ? .25 : .85;
    }
  // dots to cells
  const num e = out * out * 260, w = 6 * tS, h = 12 * tS;
  for (int r = 0; r < BR; r++)
    for (int c = 0; c < BC; c++) {
      int bits = 0, n = 0;
      num L = 0, hs = 0, hc = 0, sa = 0, top = 0;
      for (int d = 0; d < 8; d++) {
        const int q = (r * BC + c) * 8 + d;
        const num l = dotL[q];
        if (l <= .004) continue;
        const int k = int(dotH[q] * 1024) & 1023;
        n++;
        L += l;
        hs += hueS[k];
        hc += hueC[k];
        sa += dotS[q];
        top = fmax(top, l);
        bits |= int(l > darkL[(d + (c & 1) * 3 + r * 5) & 7]) << d;
      }
      if (!bits) continue;
      const num m = fmax(L / n, top * .7);
      tint(term256(angleOf(hs, hc), sa / n, m > .7014 ? 1 : riseL[int(m * 1024)]), 1);
      kind(11, bits, .40, 3);
      const num x = c * 6, y = r * 12, X0 = (x + (x - 360) / 360 * e) * tS + tX, Y0 = (y + (y - 300) / 420 * e) * tS + tY;
      vcell(X0, Y0, X0 + w, Y0 + h);
    }
  txt("Ominous Industries OS\200", 360, 792, 23, 10, PAPER, 0, .94 * in_);
  txt(str(int(done * 100)) + "%", 642, 742, 0.1, 9, PAPER, 1, 0);
  const int k = imin(6, int(done * 7));
  txt(BOOTLOG[k], 360, 819, 13.5, 9.5, MUTE, 0, .8 * in_);
  gA = a;
}

// ---- icons, 92 across ------------------------------------------------------
void plate(num x, num y, num s, int c0, int c1) {
  shade(x + s * .04, y + s * .09, s * .92, s * .94, s * .25, s * .10, BLACK, .42);
  grad(x, y, s, s, s * .245, c0, c1);
}
void iconArt(int app, num x, num y, num s) {
  const num u = s / 92, was = tS, wx = tX, wy = tY;
  if (app == A_MINI) plate(x, y, s, 0x2b2147, 0x120d20);
  else if (app == A_SNAKE) plate(x, y, s, 0x2f8f4e, 0x0d4630);
  else if (app == A_CAM) plate(x, y, s, 0x4a4754, 0x1c1a22);
  else if (app == A_MAPS) plate(x, y, s, 0xffffff, 0xf2f1ec);
  else if (app == A_MAIL) plate(x, y, s, 0x5b8dff, 0x2450cf);
  else if (app == A_CALC) plate(x, y, s, 0x33303c, 0x131218);
  else if (app == A_SUB) plate(x, y, s, 0xe9e2cf, 0xcfc5ab);
  else if (app == A_WALLS) plate(x, y, s, 0x1b2a55, 0x0b1026);
  else if (app == A_STRIP) plate(x, y, s, 0x18161f, 0x060509);
  else plate(x, y, s, 0xffd35a, 0xf09a1a);
  // the rest in units of a 92 square
  tX += x * tS;
  tY += y * tS;
  tS *= u;
  if (app == A_MINI) {  // a corner of the city from above, with a cab
    glow(46, 30, 44, 0xff5f8f, .5);
    const Vec<num> road = {46, 84, 84, 63, 46, 42, 8, 63};
    poly(road, 0x37333f, 1, 2);
    ln(27, 52.5, 65, 73.5, 1.6, PINE, .9);
    const num bx[] = {46, 66, 27, 46}, by[] = {32, 43, 43, 54}, hh[] = {25, 17, 30, 9}, bw = 14;
    const int bc[] = {0x7a5cff, 0xff7a4a, 0x35c9c2, 0xe8467c};
    for (int i = 0; i < 3; i++) {
      const num Xx = bx[i], Y = by[i] + 4, h = hh[i];
      quad(Xx - bw, Y - h, Xx, Y + 7.7 - h, Xx, Y + 7.7, Xx - bw, Y, lit(bc[i], .92));
      quad(Xx, Y + 7.7 - h, Xx + bw, Y - h, Xx + bw, Y, Xx, Y + 7.7, lit(bc[i], .58));
      quad(Xx - bw, Y - h, Xx, Y - 7.7 - h, Xx + bw, Y - h, Xx, Y + 7.7 - h, lit(bc[i], 1.25));
      for (int k = 0; k < idiv(int(h), 7); k++)
        for (int j = 0; j < 2; j++) quad(Xx - bw + 2.5 + j * 6, Y - h + 5 + k * 7 + j * 3.3, Xx - bw + 6 + j * 6, Y - h + 7 + k * 7 + j * 3.3, Xx - bw + 6 + j * 6, Y - h + 10 + k * 7 + j * 3.3, Xx - bw + 2.5 + j * 6, Y - h + 8 + k * 7 + j * 3.3, 0xffe6a0, .9);
    }
    ln(52, 68, 62, 62.5, 11, 0x15121a, .6);
    ln(50, 65, 61, 59, 11, PINE);
    ln(53, 61.5, 58, 58.8, 7, 0x2a2430);
    disc(65.5, 58.5, 1.7, WHITE);
  } else if (app == A_SNAKE) {  // round a cube
    const Vec<num> top = {46, 26, 74, 41, 46, 56, 18, 41}, le = {18, 41, 46, 56, 46, 84, 18, 69}, ri = {74, 41, 74, 69, 46, 84, 46, 56};
    poly(top, 0x9be36a, 1, 2);
    poly(le, 0xe2b45c, 1, 2);
    poly(ri, 0xb0543c, 1, 2);
    const num px[] = {30, 38, 48, 58, 58, 58}, py[] = {41, 46, 41, 46.5, 58, 68};
    for (int k = 0; k < 2; k++)
      for (int i = 0; i < 5; i++) ln(px[i], py[i] + (k ? -5 : -3.5), px[i + 1], py[i + 1] + (k ? -5 : -3.5), k ? 9 : 11.5, k ? (i & 1 ? 0xffc93c : 0xff7a2f) : 0x5a2410);
    disc(29, 34, 8.4, 0x5a2410);
    disc(29, 34, 7.2, 0xff7a2f);
    disc(26, 31.5, 2.5, WHITE);
    disc(32, 31.5, 2.5, WHITE);
    disc(26, 32, 1.3, INK);
    disc(32, 32, 1.3, INK);
    pineapple(66, 24, 25);
  } else if (app == A_CAM) {
    rr(12, 25, 68, 46, 11, 0xe9e6de);
    rr(12, 38, 68, 20, 0, 0xe8412c);
    rr(20, 19, 22, 10, 4, 0xe9e6de);
    disc(48, 48, 21, 0x24222b);
    disc(48, 48, 16.5, 0x0f1020);
    grad(35, 35, 26, 26, 13, 0x4b3fa8, 0x0b2f4a);
    disc(48, 48, 7, 0x0a0a16);
    disc(42.5, 42, 3.6, WHITE, .8);
    disc(53, 54, 1.8, 0x7fe0ff, .8);
    disc(71, 32, 2.6, PINE);
  } else if (app == A_MAPS) {  // white, with a crossing, the way through it and a marker
    rr(9, 9, 29, 25, 5, 0xe3e6df);
    rr(9, 58, 29, 25, 5, 0xe3e6df);
    rr(58, 9, 25, 25, 5, 0xcfe8c4);
    rr(58, 58, 25, 25, 5, 0xe3e6df);
    ln(48, 1.5, 48, 90.5, 12, 0xc9ccd4);
    ln(1.5, 46, 90.5, 46, 12, 0xc9ccd4);
    ln(48, 5, 48, 87, 9.4, 0xffffff);
    ln(5, 46, 87, 46, 9.4, 0xffffff);
    for (int i = 0; i < 4; i++) {
      ln(47.99, 8 + i * 8, 48, 11 + i * 8, 1.2, 0xc9ccd4);
      ln(57 + i * 8, 46, 60 + i * 8, 46, 1.2, 0xc9ccd4);
    }
    ln(10, 78, 82, 14, 5, 0xf7d774, .0);
    ln(48, 84, 48, 46, 6.4, 0x1f6fff);
    ln(48, 46, 68, 46, 6.4, 0x1f6fff);
    disc(48, 78, 8, WHITE);
    disc(48, 78, 5.6, 0x1f6fff);
    shade(63, 41, 14, 7, 3.5, 4, BLACK, .4);
    const Vec<num> tip = {60.5, 29, 81.5, 29, 71, 46.5};
    poly(tip, 0xe8412c, 1, 1);
    disc(71, 24.5, 12.5, 0xe8412c);
    disc(71, 24.5, 5, WHITE);
  } else if (app == A_MAIL) {
    shade(14, 27, 64, 44, 7, 7, 0x0a1f60, .6);
    grad(13, 23, 66, 46, 7, 0xffffff, 0xe4eafb);
    ln(17, 28, 46, 50, 3, 0x9fb4e8);
    ln(75, 28, 46, 50, 3, 0x9fb4e8);
    ln(17, 65, 36, 47, 2, 0xc5d2f2);
    ln(75, 65, 56, 47, 2, 0xc5d2f2);
    disc(46, 47, 8.5, 0xe8412c);
    pineapple(46, 46, 12, 0xffe9c0, 0xffd9a0, 0xffe9c0);
  } else if (app == A_CALC) {
    rr(14, 13, 64, 18, 5, 0xb9d3a6);
    txt("2002", 73, 22.5, 14, 12, 0x24301f, 1);
    for (int r = 0; r < 3; r++)
      for (int c = 0; c < 4; c++) grad(14 + c * 16.6, 37 + r * 14.6, 14.2, 12, 3.5, c == 3 ? 0xffb63a : 0x5d5968, c == 3 ? 0xf08a18 : 0x454250);
    txt("+", 71, 43.5, 11, 14, INK, 0);
    txt("\206", 71, 58, 11, 14, INK, 0);
    txt("=", 71, 72.6, 11, 14, INK, 0);
  } else if (app == A_SUB) {
    const int c[] = {0xe8412c, 0xf08a18, 0xf7d43a, 0xf6f1e6};
    rr(11, 12, 70, 27, 6, 0x211f27);
    for (int i = 0; i < 17; i++) {
      const num h = 3 + 16 * fabs(sin(i * 1.27) * sin(i * .19 + .1));
      ln(15.5 + i * 3.8, 25.5 - h * .5, 15.5 + i * 3.8, 25.5 + h * .5, 2, i < 9 ? 0xff7a2f : 0x6d6878);
    }
    for (int i = 0; i < 4; i++) {
      disc(20 + i * 17.4, 51, 6.4, 0x2b2932);
      ln(20 + i * 17.4, 51, 20 + i * 17.4 + cos(i * 1.4 + 3.4) * 4.6, 51 + sin(i * 1.4 + 3.4) * 4.6, 1.8, PAPER);
      grad(12.5 + i * 17.2, 63, 15.2, 17, 3, lit(c[i], 1.1), lit(c[i], .86));
      if (i == 0 || i == 2) disc(20 + i * 17.2, 67, 1.7, i ? 0x8a2010 : 0xffd9d0);
    }
  } else if (app == A_WALLS) {
    disc(60, 32, 11, 0xffc861);
    glow(60, 32, 32, 0xffa04a, .7);
    for (int i = 0; i < 4; i++) {
      Vec<num> q;
      const int col = mix(0xff5f8f, 0x3b2fb8, i / 3.0);
      for (int k = 0; k < 12; k++) {
        const num a = 7 + k * 6.5, b = a + 6.6, ya = 46 + i * 9 + sin(k * .55 + i * 1.7) * 6, yb = 46 + i * 9 + sin((k + 1) * .55 + i * 1.7) * 6, lo = i == 3 ? 83 : 62 + i * 9;
        quad(a, ya, b, yb, b, lo, a, lo, lit(col, 1 - .0 * k));
      }
      if (i == 3) rr(7, 76, 78, 9, 4, col);
    }
  } else if (app == A_STRIP) {
    for (int pass = 0; pass < 2; pass++)
      for (int i = 0; i < 48; i++) {
        const num a = TAU * i / 48, b = TAU * (i + 1) / 48, za = sin(a), h = 13;
        if ((za > 0) != (pass == 1)) continue;
        const num x0 = 46 + cos(a) * 29, y0 = 46 + za * 13, x1 = 46 + cos(b) * 29, y1 = 46 + sin(b) * 13, wa = a * .5 + .5, wb = b * .5 + .5;
        quad(x0 - sin(wa) * h * .35, y0 - cos(wa) * h, x1 - sin(wb) * h * .35, y1 - cos(wb) * h, x1 + sin(wb) * h * .35, y1 + cos(wb) * h, x0 + sin(wa) * h * .35, y0 + cos(wa) * h, hsv(i / 48.0 + .05, .72, .55 + .45 * fabs(cos(wa))));
      }
  } else {
    pineapple(46, 45, 72, 0xfff3d0, 0xffe2a0, 0x1c5a34);
  }
  tS = was;
  tX = wx;
  tY = wy;
  edge(x, y, s, s, s * .245, 1.2 * u, WHITE, app == A_MAPS ? .7 : .16);
}

// ---- wallpapers ------------------------------------------------------------
const Str WALL_NAME[] = {"One-Sided Silk", "Rush Hour", "Relief", "Wet Glass", "Pineapple Hide", "Skyline"};
const Str WALL_WHAT[] = {"Ribbons that fold and never end", "Head lights in, tail lights out", "A map of moving ground", "The city through rain", "Up close, very close", "Follows your clock, sun and moon"};
const Str PAL_NAME[] = {"Cab", "Rose", "Lagoon", "Signal", "Violet", "Bone"};
const int PAL_A[] = {0xffb52e, 0xff7d9c, 0x4fe3c9, 0xff5a36, 0xb79bff, 0xf3e7cf}, PAL_B[] = {0x7a2f8f, 0x3a3fd0, 0x1546a0, 0x0c6b45, 0x2b1fa0, 0x7d6a58};
num hourNow() { return S.clk.hour + S.clk.min / 60.0; }
void wallpaper(num x, num y, num w, num h, num a = 1) { wall(S.wall, S.wallT, S.wall == 5 ? hourNow() : S.react ? S.energy : 0, PAL_A[S.pal], PAL_B[S.pal], x, y, w, h, a); }
void glassPanel(num x, num y, num w, num h, num r, num dark = .50) {
  shade(x, y + 6, w, h, r, 22, BLACK, .30);
  grad(x, y, w, h, r, 0x1d1a26, 0x100e16, dark + .16);
  edge(x, y, w, h, r, 1, WHITE, .13);
}

// ---- the home screen -------------------------------------------------------
num iconX(int i) { return 42 + (i % 5) * 136; }
num iconY(int i) { return i < 5 ? 452 : 610; }
void loopArt(const Item &it, num x, num y, num w, num h, num a = 1) {  // sixteen bars round a middle line
  const num p = w / 16;
  for (int i = 0; i < 16; i++) {
    const num v = fmax(.06, it.loop[i]) * h;
    rr(x + i * p + p * .16, y + h * .5 - v * .5, p * .68, v, p * .34, it.tint, a * (.55 + .45 * it.loop[i]));
  }
}
void ribbon3(num cx, num cy, num s, num t, const Item &it, bool any, num a = 1) {  // The Strip as a small solid
  camFlat = false;
  camF = s * 3.2;
  camCX = cx;
  camCY = cy;
  look(v3(0, 1.55, 3.0), v3(0, 0, 0), v3(0, 1, 0));
  depthMode(true, true);
  kind(0, 0, 0, 0);
  const int N = 64;
  for (int i = 0; i < N; i++)
    for (int j = 0; j < 4; j++) {
      num px[4], py[4], pz[4];
      for (int k = 0; k < 4; k++) {
        const num u = TAU * (i + (k == 1 || k == 2 ? 1 : 0)) / N, q = (j + (k > 1 ? 1 : 0)) / 4.0 * 2 - 1, wv = any ? .20 + .28 * it.loop[(i >> 2) & 15] : .34, v = q * wv, h = u * .5 + t * .6, r = 1 + v * cos(h), A = u + t * .5;
        px[k] = r * cos(A);
        py[k] = v * sin(h);
        pz[k] = r * sin(A);
      }
      const V3 n = unit(cross(v3(px[1] - px[0], py[1] - py[0], pz[1] - pz[0]), v3(px[3] - px[0], py[3] - py[0], pz[3] - pz[0])));
      const num l = .35 + .75 * fabs(n.x * -.4 + n.y * .8 + n.z * .45);
      const int c = any ? mix(it.tint, WHITE, .12 * (i & 1)) : hsv(i / num(N) + t * .04, .62, 1);
      tint(lit(c, l), a);
      face(px[0], py[0], pz[0], px[1], py[1], pz[1], px[2], py[2], pz[2], px[3], py[3], pz[3]);
    }
  depthMode(false, false);
}
void homeDraw() {
  const num in_ = easeOut(S.homeT / .7), k = 1 - .0 * in_;
  wallpaper(0, 0, 720, 840, k);
  grad(0, 0, 720, 200, 0, BLACK, BLACK, .10);
  const num was = gA;
  gA *= in_;
  // the time
  const num ty = 118 - (1 - in_) * 30;
  const Str tt = timeText();
  txt(tt, 40, ty + 3, 112, 7.4, BLACK, -1, .35, 0, 9);
  const num w = txt(tt, 40, ty, 112, 7.4, PAPER);
  if (!S.clk.h24) txt(S.clk.hour < 12 ? "AM" : "PM", 52 + w, ty + 27, 24, 11, PAPER);
  txt(dateText(), 44, ty + 69, 24, 10, BLACK, -1, .5, 0, 5);
  txt(dateText(), 44, ty + 67, 24, 10, PAPER);
  // three live panels
  const num wy = 238 + (1 - in_) * 30;
  mapsWidget(40, wy, 206, 172);
  subWidget(257, wy, 206, 172);
  glassPanel(474, wy, 206, 172, 26);
  Item none;
  const bool any = len(strip) > 0;
  ribbon3(577, wy + 76, 34, S.t, any ? strip[len(strip) - 1] : none, any, 1);
  txt("The Strip", 492, wy + 146, 16, 12, PAPER);
  txt(any ? str(len(strip)) + " on it" : "empty", 662, wy + 146, 15, 10, MUTE, 1);
  if (tap(474, wy, 206, 172)) {
    blip(BL_OPEN);
    S.act = A_STRIP;
  }
  for (int i = 0; i < A_N; i++) {
    const num pop = spring((S.homeT - .10 - i * .028) / .55), s = 92 * pop, x = iconX(i) + 46, y = iconY(i) + 46;
    if (s < 2) continue;
    const bool d = held(x - 60, y - 52, 120, 134);
    const num z = d ? s * .93 : s;
    iconArt(i, x - z * .5, y - z * .5, z);
    if (d) rr(x - z * .5, y - z * .5, z, z, z * .245, BLACK, .25);
    txt(APP_NAME[i], x, y + 67, 15.5, 11, BLACK, 0, .7 * pop, 0, 4);
    txt(APP_NAME[i], x, y + 65.5, 15.5, 11, PAPER, 0, pop);
    if (i == A_MAIL && mailUnread() > 0) {
      disc(x + 42, y - 42, 15, STOP);
      txt(str(mailUnread()), x + 42, y - 42, 17, 13, WHITE, 0);
    }
    if (i == A_SUB && synth().playing()) disc(x + 42, y - 42, 7 + 3 * S.energy, LEAF);
    if (tap(x - 62, y - 52, 124, 134)) {
      blip(BL_OPEN);
      S.act = i;
    }
  }
  gA = was;
}

// ---- The Strip: give and take ----------------------------------------------
bool giveNow(Item &it) {
  if (S.app == A_MINI) return miniGive(it);
  if (S.app == A_SNAKE) return snakeGive(it);
  if (S.app == A_CAM) return camGive(it);
  if (S.app == A_MAPS) return mapsGive(it);
  if (S.app == A_MAIL) return mailGive(it);
  if (S.app == A_CALC) return calcGive(it);
  if (S.app == A_SUB) return subGive(it);
  it.kind = IT_WALL;
  it.name = WALL_NAME[S.wall];
  it.tint = PAL_A[S.pal];
  it.a = S.wall * 8 + S.pal;
  for (int i = 0; i < 16; i++) it.loop[i] = .5 + .42 * sin(i * TAU / 16 * (1 + S.wall % 3) + S.pal) * cos(i * .4 + S.wall);
  return true;
}
Str takeNow(const Item &it) {
  if (S.app == A_MINI) return miniTake(it);
  if (S.app == A_SNAKE) return snakeTake(it);
  if (S.app == A_MAPS) return mapsTake(it);
  if (S.app == A_MAIL) return mailTake(it);
  if (S.app == A_CALC) return calcTake(it);
  if (S.app == A_SUB) return subTake(it);
  if (S.app == A_CAM) return "The camera only gives";
  if (it.kind == IT_WALL) {
    S.wall = int(clamp(idiv(it.a, 8), 0, 5));
    S.pal = int(clamp(it.a % 8, 0, 5));
    return "Wallpaper: " + it.name;
  }
  num best = 0, sum = 0;
  int at = 0;
  for (int i = 0; i < 16; i++) {
    sum += it.loop[i];
    if (it.loop[i] > best) {
      best = it.loop[i];
      at = i;
    }
  }
  S.wall = at % 6;
  S.pal = int(sum * 3) % 6;
  return "Wallpaper from a " + ITEM_NAME[it.kind] + ": " + WALL_NAME[S.wall] + ", " + PAL_NAME[S.pal];
}
void putOnStrip(const Item &it) {
  if (len(strip) >= 8) cut(strip, 0);
  strip.push_back(it);
  blip(BL_STRIP);
}
Str takes(int app) {  // what taking will do here
  return app == A_MINI ? "Tap one: it becomes an eight-gate race" : app == A_SNAKE ? "Tap one: its shape becomes hedges" : app == A_MAPS ? "Tap one: go to its place" : app == A_MAIL ? "Tap one: attach it to a letter" : app == A_CALC ? "Tap one: use its number" : app == A_SUB ? "Tap one: a beat loads, anything else becomes a bassline" : app == A_CAM ? "The camera gives photos, it takes nothing" : "Tap one: it picks a wallpaper";
}
void drawerDraw() {
  const num d = easeOut(S.drawer), y = -236 * (1 - d);
  if (S.drawer <= 0) return;
  rr(0, 0, 720, 840, 0, BLACK, .45 * d);
  shade(0, y, 720, 240, 0, 30, BLACK, .6);
  grad(0, y, 720, 236, 0, 0x1b1824, 0x0d0c13);
  ln(0, y + 236, 720, y + 236, 2, PINE, .8);
  Item it;
  const bool can = giveNow(it), was = uiOn;
  uiOn = S.drawer > .95 && S.open >= 1;
  txt("THE STRIP", 24, y + 26, 17, 14, PINE, -1, 1, .06);
  txt(takes(S.app), 142, y + 26, 15.5, 10, PAPER, -1, .8);
  if (button(650, y + 8, 56, 36, "Close", 0x34313f, PAPER, 14, 12)) S.drawerOn = false;
  // what this app has to give
  rr(24, y + 54, 158, 162, 18, WHITE, .06);
  edge(24, y + 54, 158, 162, 18, 1.5, PINE, can ? .8 : .2);
  if (can) {
    loopArt(it, 38, y + 68, 130, 56);
    txt(fitTxt(it.name, 15, 134), 103, y + 142, 15, 11, PAPER, 0);
    if (button(38, y + 162, 130, 40, "Put it on", PINE, INK, 16, 12)) {
      putOnStrip(it);
      say("On The Strip: " + it.name);
    }
  } else
    para(S.app == A_CAM ? "Take or open a photo first" : S.app == A_MAPS ? "Pick a place first" : S.app == A_MAIL ? "Open a letter first" : S.app == A_CALC ? "Work something out first" : "Play a round first", 40, y + 96, 15, 10, MUTE, 126, 22);
  if (!len(strip)) para("Nothing here yet. Whatever one app makes, every other app can use. A Moebius strip has only one side.", 210, y + 86, 17, 10, MUTE, 440, 26);
  for (int i = 0; i < len(strip); i++) {
    const int k = len(strip) - 1 - i;
    const num x = 196 + (i % 4) * 128, yy = y + 54 + idiv(i, 4) * 84;
    const Item &q = strip[k];
    const bool hot = held(x, yy, 120, 76);
    rr(x, yy, 120, 76, 14, hot ? q.tint : WHITE, hot ? .35 : .09);
    loopArt(q, x + 10, yy + 9, 100, 32);
    txt(fitTxt(q.name, 13.5, 104), x + 60, yy + 53, 13.5, 11, PAPER, 0);
    txt(ITEM_NAME[q.kind], x + 60, yy + 67, 11, 10, MUTE, 0);
    if (tap(x, yy, 120, 76)) {
      const Item c = cp(q);
      blip(BL_STRIP);
      say(takeNow(c));
      if (S.app != A_CAM) S.drawerOn = false;
      break;
    }
  }
  if (P.up && uiOn && P.y > y + 240) {
    S.drawerOn = false;
    P.up = false;
  }
  uiOn = was;
}

// ---- the bars, top and bottom ----------------------------------------------
void bars() {
  const bool pale = false;
  const int c = pale ? INK : PAPER;
  if (S.app >= 0) txt(timeText(), 28, 22, 17, 13, c);
  else txt("IFONE", 28, 22, 15, 14, c, -1, .9, .12);
  // the strip handle
  const num on = S.app >= 0 ? 1 : 0;
  if (on > 0) {
    const bool h = held(290, 0, 140, 44);
    rr(296, 6, 128, 31, 15.5, BLACK, .82);
    edge(296, 6, 128, 31, 15.5, 1, h ? PINE : WHITE, h ? .9 : .18);
    for (int i = 0; i < 22; i++) {
      const num a = TAU * i / 22 + S.t * .8, w = a * .5;
      ln(318 + cos(a) * 11, 21.5 + sin(a) * 4 - cos(w) * 4, 318 + cos(a) * 11 + sin(w) * 1.5, 21.5 + sin(a) * 4 + cos(w) * 4, 2.2, hsv(i / 22.0 + S.t * .1, .65, 1));
    }
    txt("Strip", 340, 21.5, 14.5, 12, PAPER);
    if (len(strip)) txt(str(len(strip)), 404, 21.5, 14, 13, PINE, 0);
    if (tap(280, 0, 160, 46)) {
      blip(BL_STRIP, .7);
      S.drawerOn = !S.drawerOn;
    }
  }
  for (int i = 0; i < 4; i++) rr(610 + i * 6.5, 27 - i * 3.6, 4.4, 4 + i * 3.6, 1.6, c);
  edge(646, 14, 36, 16, 5, 1.6, c, .75);
  rr(649, 17, 25, 10, 2.6, c);
  rr(684, 19, 2.6, 6, 1.3, c, .75);
  // home
  if (S.app >= 0) {
    const bool h = held(200, 812, 320, 28);
    rr(268, 824, 184, 6, 3, c, h ? 1 : .62);
    if (uiOn && P.up && within(P.sx, P.sy, 200, 806, 320, 34) && (P.y < P.sy - 26 || !P.drag)) {
      P.up = false;
      S.act = -2;
      blip(BL_BACK);
    }
  }
}
void toast() {
  if (S.sayT <= 0) return;
  const num a = fmin(1, fmin(S.sayT * 4, (2.6 - S.sayT) * 7)), w = fmin(640, tw(S.say, 17) + 44), y = 754 + (1 - a) * 14;
  shade(360 - w * .5, y + 5, w, 42, 21, 16, BLACK, .5 * a);
  rr(360 - w * .5, y, w, 42, 21, 0x24212d, .97 * a);
  edge(360 - w * .5, y, w, 42, 21, 1, WHITE, .16 * a);
  txt(fitTxt(S.say, 17, 600), 360, y + 21, 17, 11, PAPER, 0, a);
}
void appDraw() {
  if (S.app == A_MINI) miniDraw();
  if (S.app == A_SNAKE) snakeDraw();
  if (S.app == A_CAM) camDraw();
  if (S.app == A_MAPS) mapsDraw();
  if (S.app == A_MAIL) mailDraw();
  if (S.app == A_CALC) calcDraw();
  if (S.app == A_SUB) subDraw();
  if (S.app == A_WALLS) wallsDraw();
  if (S.app == A_STRIP) stripDraw();
  if (S.app == A_GUIDE) guideDraw();
}
void camPower(bool on) { H->camOpen(on); }
void clearKeys() {
  if (H) H->resetKeys();
  pressed.clear();
  padPressed.clear();
  typed = "";
  padTyped = "";
  for (int i = 0; i < 16; i++) keyOn[i] = false;
}
void openApp(int a) {
  clearKeys();
  S.app = a;
  S.open = 0;
  S.closing = false;
  S.drawerOn = false;
  P.down = P.hit = P.up = false;
  if (a == A_CAM) camPower(true);
  if (a == A_MINI) miniEnter();
}
void goHome() {
  if (S.app < 0) return;
  // Drawing continues through the close. Input belongs to neither app during that transition.
  clearKeys();
  S.closing = true;
  S.drawerOn = false;
  synth().engine(0, 0);
}
void sysTick(num dt) {
  dt = clamp(dt, 0, .05);
  dtNow = dt;
  S.t += dt;
  S.askClock -= dt;
  if (S.askClock <= 0) {
    H->clock(S.clk);
    S.askClock = .5;
  }
  // pointer: at most one press or release a frame, so that quick ones are not lost
  P.hit = P.up = false;
  P.dx = P.dy = 0;
  while (len(events)) {
    const Ev e = cp(events[0]);
    if (e.phase != 1 && (P.hit || P.up)) break;
    cut(events, 0);
    if (e.phase == 0) {
      P.down = P.hit = true;
      P.drag = false;
      P.sx = P.x = e.x;
      P.sy = P.y = e.y;
      P.t = 0;
      P.vy = 0;
    } else {
      P.dx += e.x - P.x;
      P.dy += e.y - P.y;
      P.x = e.x;
      P.y = e.y;
      if (P.down && hypot(P.x - P.sx, P.y - P.sy) > 11) P.drag = true;
      if (e.phase == 2 && P.down) {
        P.up = true;
        P.down = false;
      }
      if (e.phase == 3) P.down = false;
    }
  }
  if (P.down) {
    P.t += dt;
    if (dt > 0) P.vy = damp(P.vy, P.dy / dt, 18, dt);
  }
  // the hinge drives the boot; a phone that is shut starts over
  if (S.fold <= .001) {
    if (S.ready && S.app == A_CAM) camPower(false);
    if (S.ready) synth().engine(0, 0);
    S.ready = false;
    S.bootT = S.unlock = 0;
    S.homeT = 0;
    clearKeys();
    return;
  }
  if (!S.ready) {
    const num cap = S.fold >= .999 ? 9 : .12 + S.fold * 2.0;
    S.bootT = fmin(S.bootT + dt, fmax(S.bootT, cap));
    if (S.bootT > 2.2 && S.fold >= .999) {
      if (S.unlock <= 0) blip(BL_UNLOCK);
      S.unlock = sat(S.unlock + dt / .25);
      if (S.unlock >= 1) {
        S.ready = true;
        if (S.app == A_CAM) camPower(true);
      }
    }
  }
  S.energy = damp(S.energy, synth().level(), 12, dt);
  S.wallT += dt * S.speed * (1 + (S.react ? S.energy * .6 : 0));
  if (S.sayT > 0) S.sayT -= dt;
  S.drawer = clamp(S.drawer + (S.drawerOn ? dt : -dt) / .26, 0, 1);
  mailTick(dt);
  if (S.unlock > 0) S.homeT += dt;
  if (S.app >= 0) {
    if (S.closing) {
      S.open -= dt / .24;
      if (S.open <= 0) {
        if (S.app == A_CAM) camPower(false);
        S.app = -1;
        S.closing = false;
        S.open = 0;
      }
    } else
      S.open = fmin(1, S.open + dt / .32);
  }
  if (!S.ready) return;
  if (hasKey(KEY_HOME)) goHome();
  if (S.app >= 0 && !S.closing && !editingText() && hasKey(KEY_TAB)) S.drawerOn = !S.drawerOn;
  const bool back = hasKey(KEY_BACK);
  if (back) {
    if (S.drawerOn) S.drawerOn = false;
    else if (S.app >= 0) pressed.push_back(KEY_BACK);  // the app may use it; otherwise it leads home, below
    else wantClose = true;
  }
  if (S.open >= 1 && !S.drawerOn && !S.closing) {
    if (S.app == A_MINI) miniTick(dt);
    if (S.app == A_SNAKE) snakeTick(dt);
    if (S.app == A_CAM) camTick(dt);
  } else if (S.app == A_MINI)
    synth().engine(0, 0);
}
void sysDraw() {
  frameBegin();
  tX = tY = 0;
  tS = gA = 1;
  unclip();
  uiOn = false;
  S.act = -1;
  S.grab = -1;
  if (S.fold > .001) {
    if (S.unlock < 1) {
      if (S.unlock > 0) {
        if (S.app < 0) homeDraw();
        else appDraw();
        bars();
        tX = tY = 0;
        tS = 1;
        unclip();
      }
      bootDraw();
    } else {
      const bool full = S.app >= 0 && S.open >= 1 && !S.closing;
      if (!full) {
        uiOn = S.app < 0;
        homeDraw();
        if (S.app < 0) bars();
      }
      if (S.app >= 0) {
        const num e = easeOut(S.open);
        if (!full) {  // out of the icon
          const num x = lerp(iconX(S.app), 0, e), y = lerp(iconY(S.app), 0, e), s = lerp(92 / 720.0, 1, e);
          tX = x;
          tY = y;
          tS = s;
          gA = sat(S.open * 3);
          clip(0, 0, 720, 840);
        }
        uiOn = full && !S.drawerOn && S.drawer <= 0;
        appDraw();
        uiOn = full && !S.drawerOn;
        bars();
        gA = 1;
        tX = tY = 0;
        tS = 1;
        unclip();
        if (full) drawerDraw();
        if (S.open < 1) {
          uiOn = false;
          gA = 1 - sat(S.open * 3);
          if (gA > .01) iconArt(S.app, lerp(iconX(S.app), 0, e), lerp(iconY(S.app), 0, e), lerp(92, 720, e));
          gA = 1;
        }
      }
      toast();
    }
  }
  if (S.app >= 0 && hasKey(KEY_BACK)) goHome();
  if (S.act >= 0) openApp(S.act);
  if (S.act == -2) goHome();
  pressed = cp(padPressed);
  typed = padTyped;
  padPressed.clear();
  padTyped = "";
  wheelY = 0;
  frameEnd();
}
// ============================================================================
//  GRIDLOCK MINI: the city as a toy on a table. An island of nine by seven
//  blocks with its own streets, people, jobs and trouble. Own code, own map;
//  only the cast is borrowed, from the game this phone lives in.
//  x east, z south, metres. The camera looks north-west from above.
// ============================================================================
const int NX = 9, NZ = 7;  // blocks; streets are one more each way
const num PX = 64, PZ = 52, RW = 7, LANE = 3.3, WALKW = 3.2;
enum { BK_ROWS = 0, BK_TOWER, BK_PARKLAND, BK_PLAZA, BK_LOT, BK_DOCK, BK_ARENA, BK_SPRAY, BK_CLINIC, BK_COPS, BK_TOW, BK_PIZZA, BK_CABS };
const int PLAN[] = {5, 0, 1, 2, 2, 1, 0, 9, 0, 5, 7, 0, 2, 2, 0, 1, 0, 4, 5, 0, 4, 1, 1, 0, 8, 0, 0, 3, 0, 12, 1, 1, 1, 0, 0, 4, 3, 0, 0, 0, 1, 0, 6, 6, 0, 5, 11, 0, 4, 0, 1, 6, 6, 0, 5, 10, 0, 0, 1, 0, 0, 0, 4};
struct Bld {
  num x0 = 0, z0 = 0, x1 = 0, z1 = 0, h = 0, cut = 0, lit = .5, wx = 2.4, wy = 3.2;
  int c = 0, trim = 0, top = 0, seed = 0;
  Str sign;
};
struct CarDef {
  Str name;
  num l = 0, w = 0, h = 0, acc = 0, top = 0, grip = 0, hp = 0;
};
const CarDef CARS[] = {{"Cab", 4.7, 1.9, 1.5, 13, 27, 5.2, 100}, {"Senator", 5.0, 1.95, 1.45, 12, 26, 4.8, 110}, {"Vesper GT", 4.3, 1.9, 1.2, 20, 38, 6.4, 90}, {"Box van", 5.6, 2.2, 2.6, 9, 22, 4.4, 160}, {"Pickup", 5.0, 2.0, 1.6, 12, 26, 4.2, 130}, {"Patrol", 4.8, 1.95, 1.5, 17, 33, 5.8, 130}, {"Limousine", 7.4, 2.0, 1.45, 14, 29, 5.0, 260}};
const int PAINT[] = {0xc9c5bb, 0x3a3a8c, 0x24486e, 0x3c5a44, 0xd9d3c4, 0x2b2b33, 0x8a5a34, 0x5b6470, 0x7a4f9c, 0x2f7f86};
enum { CS_AI = 0, CS_PARKED, CS_HERO, CS_COP, CS_LOTT, CS_WRECK };
struct Car {
  num x = 0, z = 0, yaw = 0, vx = 0, vz = 0, spin = 0, hp = 100, tx = 0, tz = 0, wait = 0, stuck = 0, fire = 0, horn = 0, loose = 0, back = 0;
  int kind = 0, c = 0, st = 0, dir = 0, ni = 0, nj = 0, leg = 0, out = 0, id = 0;
};
struct Ped {
  num x = 0, z = 0, yaw = 0, ph = 0, t = 0, sp = 1.3, y = 0, vy = 0, vx = 0, vz = 0;
  int st = 0, c1 = 0, c2 = 0, skin = 0, bi = 0, bj = 0, side = 0, turn = 1;
};
struct Puff {
  num x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0, t = 0, life = 1, r = .5;
  int c = 0, kind = 0;
};
struct Cone3 {
  num x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0, t = 0, spin = 0;
};
struct Skid {
  num x0 = 0, z0 = 0, x1 = 0, z1 = 0, a = .5;
};
struct Tree {
  num x = 0, z = 0, r = 1.6;
  int c = 0;
};
struct Line {
  int who = 0;
  Str s;
};
enum { W_MINA = 0, W_MURRAY, W_MO, W_LORRAINE, W_VIC, W_LOTT, W_DEX };
const Str WHO[] = {"MINA", "MURRAY", "MO", "LORRAINE", "VIC LAZLO", "PRESTON LOTT", "DEX"};
const int WHO_C[] = {0xe8467c, 0xf2b21a, 0x1a9a8a, 0xb0407a, 0xc8b080, 0xe8e2d0, 0x5b8dff}, WHO_SKIN[] = {0xb07a54, 0xd8a888, 0x6a4430, 0xe0b494, 0xdcb090, 0xecc4a8, 0xc89878};
struct Job {
  Str name, brief, goal;
  int who = 0, bi = 0, bj = 0, pay = 0, time = 0;
};
const Job JOBS[] = {{"HOT SLICES", "Four pies, four doors, ninety seconds. If the cheese sets, we are finished.", "Deliver the pizzas", 0, 1, 5, 400, 95},
                    {"BRING HER HOME", "They towed Number Nine, kid. She is in the yard. She does not like it in the yard.", "Get Murray's cab out of the tow yard", 1, 2, 3, 700, 0},
                    {"SIX ENVELOPES", "Six envelopes blew off my rack. They are all over midtown. Do not read them. OK, read one.", "Collect the envelopes", 2, 4, 2, 600, 110},
                    {"GENTLY", "Take the Vesper round the island. Mother is in the back. Not one scratch, darling. Well. One.", "Drive the gates without wrecking the Vesper", 3, 6, 1, 900, 130},
                    {"ONE TAKE", "I want speed! I want smoke! I want hydrants! We have film for seventy seconds.", "Slide, race and smash for the camera", 4, 4, 5, 800, 70},
                    {"THE LOT IN LOTT", "He has the deed to our block in his limousine. Go and ask him for it. With a bumper.", "Stop Preston Lott's limousine", 0, 1, 4, 1500, 0}};
const int JOB_N = 6;
struct Mini {
  bool made = false, inCar = false, touch = false, over = false;
  num t = 0, day = .30, camX = 0, camZ = 0, zoom = 8, x = 0, z = 0, yaw = 0, sp = 0, ph = 0, hp = 100, heat = 0, seen = 0, busted = 0, msgT = 0, bigT = 0, throwT = 0, hurtT = 0, lineT = 0, jobT = 0, enterT = 0, stickX = 0, stickY = 0, recT = 0, spawnT = 0, copT = 0, score = 0, shake = 0, sirenT = 0, slide = 0, fade = 0, hitT = 0;
  int cash = 0, car = -1, job = -1, stage = 0, done = 0, best = 0, cones = 12, race = 0, got = 0, special = -1, races = 0, smashed = 0, nextId = 1;
  Str msg, big, big2;
  num rec[16] = {};
};
Mini M;
Vec<Bld> blds;
Vec<int> bldAt;  // where each block's buildings begin; one more at the end
Vec<Tree> trees;
Vec<Car> cars;
Vec<Ped> peds;
Vec<Puff> puffs;
Vec<Cone3> cones;
Vec<Skid> skids;
Vec<Pt> gates;
Vec<Pt> hydrants;
Vec<Pt> fallen;
Vec<Line> lines;
const num DXS[] = {1, 0, -1, 0}, DZS[] = {0, 1, 0, -1};
const num ISLE_X0 = -13, ISLE_Z0 = -13, ISLE_X1 = 589, ISLE_Z1 = 377;

int planAt(int i, int j) { return i < 0 || j < 0 || i >= NX || j >= NZ ? 0 : PLAN[j * NX + i]; }
void addBld(num x0, num z0, num x1, num z1, num h, int c, const Str &sign = "") {
  Bld b;
  b.x0 = x0;
  b.z0 = z0;
  b.x1 = x1;
  b.z1 = z1;
  b.h = h;
  b.seed = len(blds);
  b.c = c;
  b.trim = lit(c, .72);
  b.top = int(rnd() * 4);
  b.lit = .25 + .5 * rnd();
  b.wx = h > 40 ? 2.0 + rnd() : 2.6 + rnd() * .8;
  b.wy = h > 40 ? 3.4 : 3.1;
  b.sign = sign;
  blds.push_back(b);
}
void miniMake() {
  const int brick[] = {0x9a5540, 0xb06a4c, 0x7f4a40, 0xc49a6c, 0xb7a07c, 0x8d7f76, 0xa3483c, 0xcbb08a}, glass_[] = {0x6f8fa6, 0x8aa0a8, 0x5c7890, 0xa9b4b0, 0x7d8a9c, 0xb09a86};
  const Str names[] = {"DELI", "SHOES", "NAILS", "BAGELS", "TV", "FISH", "KEYS", "PAWN", "NOODLES", "DISCO", "BOOKS", "HATS"};
  const int keep = int(rnd() * 1000000);
  seed(4702);
  blds.clear();
  bldAt.clear();
  trees.clear();
  hydrants.clear();
  for (int j = 0; j < NZ; j++)
    for (int i = 0; i < NX; i++) {
      bldAt.push_back(len(blds));
      const num x0 = i * PX + RW + WALKW, x1 = (i + 1) * PX - RW - WALKW, z0 = j * PZ + RW + WALKW, z1 = (j + 1) * PZ - RW - WALKW, w = x1 - x0, d = z1 - z0;
      const int k = planAt(i, j);
      if (k == BK_ROWS) {
        for (int side = 0; side < 2; side++) {
          num x = x0;
          while (x < x1 - 4) {
            num q = 8 + rnd() * 7;
            if (x + q > x1 - 5) q = x1 - x;
            const num h = 9 + floor(rnd() * 5) * 3.1, dd = d * (.36 + rnd() * .10);
            addBld(x, side ? z1 - dd : z0, x + q, side ? z1 : z0 + dd, h, brick[int(rnd() * 8)], rnd() < .62 ? names[int(rnd() * 12)] : Str(""));
            x += q + (rnd() < .2 ? 1.6 : 0);
          }
        }
      } else if (k == BK_TOWER) {
        const num g = 3 + rnd() * 4, h = 34 + rnd() * 44;
        const int c = glass_[int(rnd() * 6)];
        if (rnd() < .5) {
          addBld(x0 + g, z0 + g, x0 + w * .58, z1 - g, h, c);
          addBld(x0 + w * .64, z0 + 2, x1 - 1, z1 - 2, 14 + rnd() * 16, brick[int(rnd() * 8)], names[int(rnd() * 12)]);
        } else {
          addBld(x0 + 2, z0 + 2, x1 - 2, z1 - 2, 11, lit(c, .85));
          addBld(x0 + g + 5, z0 + g + 1, x1 - g - 5, z1 - g - 1, h, c);
        }
      } else if (k == BK_PARKLAND) {
        for (int n = 0; n < 15; n++) {
          Tree t;
          t.x = x0 + 1 + rnd() * (w - 2);
          t.z = z0 + 1 + rnd() * (d - 2);
          t.r = 1.7 + rnd() * 1.4;
          t.c = mix(0xc8682a, 0x4f8f3a, rnd());
          if (fabs(t.x - (x0 + x1) * .5) > 3 && fabs(t.z - (z0 + z1) * .5) > 3) trees.push_back(t);
        }
      } else if (k == BK_PLAZA) {
        addBld(x0 + 2, z0 + 1, x0 + 15, z0 + 11, 7, 0xd8c8a0, "SKATE");
        for (int n = 0; n < 6; n++) {
          Tree t;
          t.x = x0 + 4 + n * (w - 8) / 5;
          t.z = z1 - 1.5;
          t.c = 0xd08a2a;
          trees.push_back(t);
        }
      } else if (k == BK_DOCK) {
        addBld(x0 + 1, z0 + 1, x1 - 14, z0 + 14, 8, 0x8c8f8a, "PIER " + str(70 + j));
        for (int n = 0; n < 5; n++) addBld(x0 + 2 + n * 8, z1 - 4 - (n & 1) * 5, x0 + 9 + n * 8, z1 - 1.2 - (n & 1) * 5, 2.7 + (n % 3 == 0 ? 2.7 : 0), PAINT[(n * 3 + j) % 10]);
      } else if (k == BK_ARENA) {
        if (planAt(i - 1, j) != BK_ARENA && planAt(i, j - 1) != BK_ARENA) addBld(x0 + 3, z0 + 3, x1 - 1, z1 - 1, 15, 0xb8a890, "THE GARDEN");
        else if (planAt(i - 1, j) == BK_ARENA && planAt(i, j - 1) != BK_ARENA) addBld(x0 + 1, z0 + 3, x1 - 3, z1 - 1, 19, 0xa89880);
        else addBld(x0 + 2, z0 + 1, x1 - 3, z1 - 3, 12, 0xc4b49c);
      } else if (k == BK_SPRAY) {
        addBld(x0 + 2, z0 + 1, x0 + 22, z1 - 1, 7, 0x3f7f7a, "NO QUESTIONS");
        addBld(x0 + 25, z0 + 1, x1 - 1, z0 + 14, 13, brick[2]);
      } else if (k == BK_CLINIC) {
        addBld(x0 + 2, z0 + 2, x1 - 2, z1 - 8, 17, 0xe4e0d4, "GENERAL");
      } else if (k == BK_COPS) {
        addBld(x0 + 2, z0 + 2, x1 - 6, z1 - 9, 12, 0x8a9ab0, "PRECINCT");
      } else if (k == BK_TOW) {
        addBld(x0 + 1, z0 + 1, x0 + 11, z0 + 9, 4.5, 0xc8a020, "TOW YARD");
      } else if (k == BK_PIZZA) {
        addBld(x0 + 1, z0 + 1, x0 + 15, z0 + 13, 6.5, 0xc23a2a, "MINA'S PIES");
        addBld(x0 + 18, z0 + 1, x1 - 1, z0 + 14, 15, brick[5]);
        addBld(x0 + 1, z1 - 12, x1 - 1, z1, 12, brick[1], "RECORDS");
      } else if (k == BK_CABS) {
        addBld(x0 + 1, z0 + 1, x1 - 16, z0 + 13, 7.5, 0xe2a71a, "MURRAY'S CABS");
      }
      if (k != BK_PARKLAND && k != BK_DOCK)
        for (int n = 0; n < 3; n++)
          if (rnd() < .7) {
            Tree t;
            t.x = x0 + 6 + n * (w - 12) / 2;
            t.z = rnd() < .5 ? z0 - 2.1 : z1 + 2.1;
            t.r = 1.2 + rnd() * .5;
            t.c = mix(0xd08a2a, 0x5a8f3a, rnd());
            trees.push_back(t);
          }
      Pt h;
      h.x = x0 - 2.3;
      h.z = z0 + d * (.3 + rnd() * .4);
      hydrants.push_back(h);
    }
  bldAt.push_back(len(blds));
  seed(keep);
  M.made = true;
  M.x = 1 * PX + 14;
  M.z = 5 * PZ + 9;
  M.camX = M.x;
  M.camZ = M.z;
  for (int i = 0; i < 26; i++) {
    Ped p;
    peds.push_back(p);
    last(peds).st = 9;
  }
}
void miniLine(int who, const Str &s) {
  Line l;
  l.who = who;
  l.s = s;
  lines.push_back(l);
  if (len(lines) == 1) M.lineT = 1.6 + len(s) * .052;
}
void miniMsg(const Str &s) {
  M.msg = s;
  M.msgT = 3;
}
void miniBig(const Str &a, const Str &b) {
  M.big = a;
  M.big2 = b;
  M.bigT = 3.2;
}
void puff(num x, num y, num z, num vx, num vy, num vz, num life, num r, int c, int kindOf = 0) {
  if (len(puffs) > 160) cut(puffs, 0);
  Puff p;
  p.x = x;
  p.y = y;
  p.z = z;
  p.vx = vx;
  p.vy = vy;
  p.vz = vz;
  p.life = life;
  p.r = r;
  p.c = c;
  p.kind = kindOf;
  puffs.push_back(p);
}
void sparks(num x, num z, int n, int c) {
  for (int i = 0; i < n; i++) puff(x, .8, z, (rnd() - .5) * 12, 2 + rnd() * 6, (rnd() - .5) * 12, .4 + rnd() * .4, .10 + rnd() * .16, c, 1);
}
// Lights: the avenues (z) go first, then the streets (x). 0 red 1 amber 2 green
int lightFor(int i, int j, bool alongX) {
  num q = fmod(M.t + (i * 3 + j * 5) * 1.0, 18);
  if (alongX) q = fmod(q + 9, 18);
  return q < 7 ? 2 : q < 8.4 ? 1 : 0;
}
int addCar(int kindOf, num x, num z, num yaw, int st) {
  Car c;
  c.kind = kindOf;
  c.x = x;
  c.z = z;
  c.yaw = yaw;
  c.st = st;
  c.hp = CARS[kindOf].hp;
  c.id = M.nextId;
  M.nextId++;
  c.c = kindOf == 0 ? 0xf7b51c : kindOf == 2 ? (rnd() < .5 ? 0xd99a1e : 0x1f7f8f) : kindOf == 5 ? 0xe9ebf0 : kindOf == 6 ? 0xf4f0e4 : PAINT[int(rnd() * 10)];
  cars.push_back(c);
  return len(cars) - 1;
}
void aimAt(Car &c) {  // next corner to reach: leg 0 the stop line ahead, leg 1 out of the crossing
  const int d = c.leg ? c.out : c.dir;
  const num s = c.leg ? 11 : -11.5;
  c.tx = c.ni * PX + DXS[d] * s - DZS[d] * LANE;
  c.tz = c.nj * PZ + DZS[d] * s + DXS[d] * LANE;
}
bool nodeOk(int i, int j) { return i >= 0 && j >= 0 && i <= NX && j <= NZ; }
void laneFrom(Car &c) {  // take up the traffic rules again from wherever the car is
  const num a = wrapA(c.yaw);
  int d = a > -.785 && a <= .785 ? 0 : a > .785 && a <= 2.356 ? 1 : a <= -.785 && a > -2.356 ? 3 : 2;
  int i = int(floor(c.x / PX + .5)), j = int(floor(c.z / PZ + .5));
  if (DXS[d] > 0) i = int(floor(c.x / PX)) + 1;
  if (DXS[d] < 0) i = int(floor(c.x / PX));
  if (DZS[d] > 0) j = int(floor(c.z / PZ)) + 1;
  if (DZS[d] < 0) j = int(floor(c.z / PZ));
  c.ni = int(clamp(i, 0, NX));
  c.nj = int(clamp(j, 0, NZ));
  c.dir = d;
  c.leg = 0;
  aimAt(c);
}
void spawnTraffic(num near_) {
  for (int k = 0; k < 14; k++) {
    const int d = int(rnd() * 4), i = int(rnd() * (NX + 1)), j = int(rnd() * (NZ + 1));
    if (!nodeOk(i - int(DXS[d]), j - int(DZS[d]))) continue;
    const num back = 16 + rnd() * 20, x = i * PX - DXS[d] * back - DZS[d] * LANE, z = j * PZ - DZS[d] * back + DXS[d] * LANE, D = hypot(x - M.x, z - M.z);
    if (D < near_ || D > 150) continue;
    bool free_ = true;
    for (const Car &q : cars)
      if (hypot(q.x - x, q.z - z) < 11) free_ = false;
    if (!free_) continue;
    const num r = rnd();
    const int n = addCar(r < .34 ? 0 : r < .60 ? 1 : r < .68 ? 2 : r < .82 ? 3 : 4, x, z, atan2(DZS[d], DXS[d]), CS_AI);
    Car &c = cars[n];
    c.dir = d;
    c.ni = i;
    c.nj = j;
    c.vx = DXS[d] * 7;
    c.vz = DZS[d] * 7;
    aimAt(c);
    return;
  }
}
void placePed(Ped &p, num near_, num far_) {
  for (int k = 0; k < 12; k++) {
    const int i = int(rnd() * NX), j = int(rnd() * NZ);
    const num o = RW + WALKW * .5, u = rnd();
    const int s = int(rnd() * 4);
    const num x = s == 0 ? i * PX + o + u * (PX - 2 * o) : s == 1 ? (i + 1) * PX - o : s == 2 ? i * PX + o + u * (PX - 2 * o) : i * PX + o, z = s == 0 ? j * PZ + o : s == 1 ? j * PZ + o + u * (PZ - 2 * o) : s == 2 ? (j + 1) * PZ - o : j * PZ + o + u * (PZ - 2 * o);
    const num D = hypot(x - M.x, z - M.z);
    if (D < near_ || D > far_) continue;
    const int top[] = {0xe8467c, 0x3f7dff, 0xf7b51c, 0x46b562, 0xf6f1e6, 0x7a5cff, 0xe8781c, 0x2b2b33}, skin[] = {0xf0c8a8, 0xd8a888, 0xb07a54, 0x8a5a3c, 0x6a4430};
    p.x = x;
    p.z = z;
    p.bi = i;
    p.bj = j;
    p.side = s;
    p.turn = rnd() < .5 ? 1 : -1;
    p.st = 0;
    p.sp = 1.1 + rnd() * .6;
    p.c1 = top[int(rnd() * 8)];
    p.c2 = rnd() < .5 ? 0x2a3142 : 0x4a4238;
    p.skin = skin[int(rnd() * 5)];
    p.y = p.vy = p.vx = p.vz = p.t = 0;
    return;
  }
}
// Pushes a circle out of the buildings and off the edge of the island. Returns how hard it was stopped (0 not at all); sets hitNX, hitNZ.
num hitNX = 0, hitNZ = 0, outX = 0, outZ = 0;
bool pushOut(num x, num z, num r) {
  bool hit = false;
  hitNX = hitNZ = 0;
  const int i = int(floor(x / PX)), j = int(floor(z / PZ));
  if (i >= 0 && j >= 0 && i < NX && j < NZ)
    for (int k = bldAt[j * NX + i]; k < bldAt[j * NX + i + 1]; k++) {
      const Bld &b = blds[k];
      const num qx = clamp(x, b.x0, b.x1), qz = clamp(z, b.z0, b.z1), dx = x - qx, dz = z - qz, d = hypot(dx, dz);
      if (d >= r) continue;
      hit = true;
      if (d > 1e-6) {
        hitNX = dx / d;
        hitNZ = dz / d;
        x = qx + hitNX * r;
        z = qz + hitNZ * r;
      } else {
        const num a = x - b.x0, c = b.x1 - x, e = z - b.z0, f = b.z1 - z, m = fmin(fmin(a, c), fmin(e, f));
        hitNX = m == a ? -1 : m == c ? 1 : 0;
        hitNZ = hitNX != 0 ? 0 : m == e ? -1 : 1;
        if (m == a) x = b.x0 - r;
        else if (m == c) x = b.x1 + r;
        else if (m == e) z = b.z0 - r;
        else z = b.z1 + r;
      }
    }
  const num x0 = ISLE_X0 + 1.2 + r, x1 = ISLE_X1 - 1.2 - r, z0 = ISLE_Z0 + 1.2 + r, z1 = ISLE_Z1 - 1.2 - r;
  if (x < x0 || x > x1 || z < z0 || z > z1) {
    hit = true;
    hitNX = x < x0 ? 1 : x > x1 ? -1 : 0;
    hitNZ = z < z0 ? 1 : z > z1 ? -1 : 0;
    x = clamp(x, x0, x1);
    z = clamp(z, z0, z1);
  }
  outX = x;
  outZ = z;
  return hit;
}
void crime(num n) {
  M.heat = fmin(5, M.heat + n);
  M.seen = 0;
}
void wreck(Car &c) {
  if (c.st == CS_WRECK) return;
  c.st = CS_WRECK;
  c.fire = 0;
  blip(BL_BOOM, clamp(1.2 - hypot(c.x - M.x, c.z - M.z) / 70, .1, 1));
  M.shake = 1;
  for (int i = 0; i < 26; i++) puff(c.x, 1, c.z, (rnd() - .5) * 13, 3 + rnd() * 9, (rnd() - .5) * 13, .5 + rnd() * .8, .5 + rnd() * 1.1, i % 3 ? 0xff8a2a : 0x3a3438, i % 3 ? 2 : 0);
  for (Car &o : cars) {
    const num d = hypot(o.x - c.x, o.z - c.z);
    if (d < 9 && o.id != c.id) {
      o.hp -= 45;
      o.vx += (o.x - c.x) / fmax(1, d) * 9;
      o.vz += (o.z - c.z) / fmax(1, d) * 9;
      o.loose = 1.5;
    }
  }
  for (Ped &p : peds)
    if (p.st < 2 && hypot(p.x - c.x, p.z - c.z) < 8) {
      p.st = 2;
      p.t = 0;
      p.vy = 5;
      p.vx = (p.x - c.x) * .9;
      p.vz = (p.z - c.z) * .9;
    }
  if (!M.inCar && hypot(M.x - c.x, M.z - c.z) < 8) M.hp -= 40;
}
// One step of a car as a body: thr -1..1, steer -1..1 (right), hand the brake that lets it slide.
void drive(Car &c, num thr, num steer, bool hand, num dt, num boost = 1) {
  const CarDef &d = CARS[c.kind];
  const num ch = cos(c.yaw), sh = sin(c.yaw);
  num f = c.vx * ch + c.vz * sh, s = -c.vx * sh + c.vz * ch;
  if (thr > 0) f += d.acc * boost * thr * dt * (f < 0 ? 2.2 : fmax(0, 1 - f / (d.top * boost)));
  else if (thr < 0) f += thr * dt * (f > .5 ? 26 : 9 * fmax(0, 1 + f / 9));
  f *= exp(-(thr == 0 ? .7 : .12) * dt);
  if (hand) f *= exp(-1.1 * dt);
  const num g = hand ? 1.1 : fabs(steer) > .1 && fabs(f) > 18 ? d.grip * .55 : d.grip, before = s;
  s *= exp(-g * dt);
  f += fabs(before - s) * .25 * (f > 0 ? 1 : -1) * (hand ? 1 : .4);
  const num rate = steer * clamp(fabs(f) / 6, 0, 1) * (hand ? 3.3 : 2.5 - clamp(fabs(f) / 60, 0, 1) * 1.1) * (f < 0 ? -1 : 1);
  c.spin = damp(c.spin, rate, 10, dt);
  c.yaw = wrapA(c.yaw + c.spin * dt);
  c.vx = f * ch - s * sh;
  c.vz = f * sh + s * ch;
  c.x += c.vx * dt;
  c.z += c.vz * dt;
  const num L = d.l * .30;
  num hard = 0;
  for (int e = -1; e <= 1; e += 2) {
    const num px = c.x + cos(c.yaw) * L * e, pz = c.z + sin(c.yaw) * L * e;
    if (!pushOut(px, pz, d.w * .52)) continue;
    c.x += outX - px;
    c.z += outZ - pz;
    const num vn = c.vx * hitNX + c.vz * hitNZ;
    if (vn < 0) {
      c.vx -= hitNX * vn * 1.35;
      c.vz -= hitNZ * vn * 1.35;
      c.vx *= .94;
      c.vz *= .94;
      c.spin += (cos(c.yaw) * hitNZ - sin(c.yaw) * hitNX) * e * fmin(3, -vn * .14);
      hard = fmax(hard, -vn);
    }
  }
  if (hard > 4) {
    c.hp -= (hard - 3) * 1.5;
    if (hypot(c.x - M.x, c.z - M.z) < 60) {
      blip(BL_CRASH, clamp(hard / 22, .12, .8));
      sparks(c.x + cos(c.yaw) * L, c.z + sin(c.yaw) * L, int(hard * .6), 0xffc860);
    }
    if (c.st == CS_HERO) M.shake = fmax(M.shake, clamp(hard / 24, 0, 1));
  }
  if ((fabs(s) > 3.4 || (hand && fabs(f) > 6)) && fabs(f) > 4) {
    if (c.st == CS_HERO) M.slide = fabs(s);
    for (int e = -1; e <= 1; e += 2) {
      Skid k;
      const num rx = c.x - cos(c.yaw) * d.l * .32 - sin(c.yaw) * d.w * .40 * e, rz = c.z - sin(c.yaw) * d.l * .32 + cos(c.yaw) * d.w * .40 * e;
      k.x1 = rx;
      k.z1 = rz;
      k.x0 = rx - c.vx * dt * 1.15;
      k.z0 = rz - c.vz * dt * 1.15;
      k.a = clamp(fabs(s) / 14, .15, .6);
      if (len(skids) > 420) cut(skids, 0);
      skids.push_back(k);
      if (rnd() < .5) puff(rx, .2, rz, c.vx * .1, .8, c.vz * .1, .7, .5 + rnd() * .5, 0xd8d4cc);
    }
  }
}
void leaveCar() {
  Car &c = cars[M.car];
  c.st = CS_PARKED;
  c.wait = 0;
  M.inCar = false;
  for (int k = 0; k < 4; k++) {
    const num a = c.yaw + (k == 0 ? -1.57 : k == 1 ? 1.57 : k == 2 ? 3.14 : 0), r = k < 2 ? 1.9 : 3.6, x = c.x + cos(a) * r, z = c.z + sin(a) * r;
    M.x = x;
    M.z = z;
    if (!pushOut(x, z, .4)) break;
    M.x = outX;
    M.z = outZ;
  }
  M.car = -1;
  synth().engine(0, 0);
}
int nearCar(num r) {
  int best = -1;
  for (int i = 0; i < len(cars); i++) {
    if (cars[i].st == CS_WRECK || cars[i].st == CS_LOTT) continue;
    const num d = hypot(cars[i].x - M.x, cars[i].z - M.z);
    if (d < r) {
      r = d;
      best = i;
    }
  }
  return best;
}
void miniEnter() {
  if (!M.made) miniMake();
}
void respawn(const Str &a, const Str &b, bool jail) {
  if (M.inCar) leaveCar();
  const int fee = imin(M.cash, jail ? idiv(M.cash, 5) : 100);
  M.cash -= fee;
  miniBig(a, b + (fee ? "  -$" + str(fee) : Str("")));
  blip(BL_FAIL);
  const int want = jail ? BK_COPS : BK_CLINIC;
  for (int k = 0; k < NX * NZ; k++)
    if (PLAN[k] == want) {
      M.x = (k % NX) * PX + 30;
      M.z = (idiv(k, NX) + 1) * PZ - RW - WALKW * .5;
    }
  M.hp = 100;
  M.heat = 0;
  M.busted = 0;
  M.fade = 1;
  for (int i = len(cars) - 1; i >= 0; i--)
    if (cars[i].st == CS_COP) cut(cars, i);
  if (M.job >= 0) {
    M.job = -1;
    M.race = 0;
    gates.clear();
    M.special = -1;
  }
}
// ---- jobs ------------------------------------------------------------------
num jobX(int n) { return JOBS[n].bi * PX + (n == 5 ? 34 : 22); }
num jobZ(int n) { return (JOBS[n].bj + 1) * PZ - RW - WALKW * .5; }
void addGate(int i, int j, num ox, num oz) {
  Pt p;
  p.x = i * PX + ox;
  p.z = j * PZ + oz;
  gates.push_back(p);
}
int carById(int id) {
  for (int i = 0; i < len(cars); i++)
    if (cars[i].id == id) return i;
  return -1;
}
void startJob(int n) {
  M.job = n;
  M.stage = 0;
  M.got = 0;
  M.score = 0;
  M.jobT = JOBS[n].time;
  M.race = 0;
  gates.clear();
  lines.clear();
  miniBig(JOBS[n].name, "a job for " + WHO[JOBS[n].who]);
  miniLine(JOBS[n].who, JOBS[n].brief);
  blip(BL_BITE);
  if (n == 0) {
    addGate(3, 5, 0, 26);
    addGate(4, 3, 30, 0);
    addGate(6, 4, 0, 24);
    addGate(5, 6, 30, 0);
  } else if (n == 1) {
    const int k = addCar(0, 1 * PX + 38, 6 * PZ + 34, -1.57, CS_PARKED);
    M.special = cars[k].id;
    miniLine(W_MURRAY, "Ninth cab I ever bought. I call her Number Nine. I am not a creative man.");
  } else if (n == 2) {
    addGate(3, 1, 0, 25);
    addGate(5, 1, 32, 0);
    addGate(6, 2, 0, 26);
    addGate(6, 4, 32, 0);
    addGate(4, 4, 0, 26);
    addGate(3, 3, 30, 0);
  } else if (n == 3) {
    const int k = addCar(2, 6 * PX + 34, 2 * PZ - LANE, 3.14159, CS_PARKED);
    cars[k].c = 0x6a3fb0;
    M.special = cars[k].id;
    addGate(5, 1, 0, 0);
    addGate(1, 1, 0, 0);
    addGate(1, 4, 0, 0);
    addGate(4, 6, 0, 0);
    addGate(8, 6, 0, 0);
    addGate(8, 2, 0, 0);
    addGate(7, 2, -10, 0);
  } else if (n == 5) {
    const int k = addCar(6, 4 * PX + 30, 4 * PZ - LANE, 3.14159, CS_LOTT);
    laneFrom(cars[k]);
    M.special = cars[k].id;
    miniLine(W_LOTT, "You again! This limousine is parked legally in SIX places!");
  }
}
void endJob(bool won, const Str &why) {
  const int n = M.job;
  M.job = -1;
  gates.clear();
  M.special = -1;
  if (won) {
    M.cash += JOBS[n].pay;
    if (n == M.done) M.done++;
    miniBig("JOB DONE", "+$" + str(JOBS[n].pay));
    blip(BL_WIN);
    if (n == 0) miniLine(W_MINA, "Still bubbling! Dex, you beautiful maniac.");
    if (n == 1) miniLine(W_MURRAY, "Look at her. LOOK at her. Did you feed her premium?");
    if (n == 2) miniLine(W_MO, "All six! One of them was a birthday card. You just saved a marriage, or ended one.");
    if (n == 3) miniLine(W_LORRAINE, "Mother slept the whole way. From her, that is a standing ovation.");
    if (n == 4) miniLine(W_VIC, "CUT! Print it! Somebody call the hydrant's family!");
    if (n == 5) {
      miniLine(W_LOTT, "Fine! FINE! Take the deed! I never liked the curb there!");
      miniLine(W_MINA, "The block is ours again, Dex. Come home. There is pizza.");
    }
  } else {
    miniBig("JOB FAILED", why);
    blip(BL_FAIL);
  }
}
void tickJob(num dt) {
  if (M.race) {  // a race made on The Strip
    M.jobT += dt;
    if (len(gates) && hypot(gates[0].x - M.x, gates[0].z - M.z) < 9) {
      cut(gates, 0);
      blip(BL_COIN);
      if (!len(gates)) {
        const int pay = imax(50, 900 - int(M.jobT * 6));
        M.cash += pay;
        M.race = 0;
        M.races++;
        miniBig("STRIP RACE " + fix(M.jobT, 1) + " s", "+$" + str(pay));
        blip(BL_WIN);
      }
    }
    return;
  }
  if (M.job < 0) {
    if (M.done < JOB_N && hypot(jobX(M.done) - M.x, jobZ(M.done) - M.z) < 4 && M.heat < 1) startJob(M.done);
    return;
  }
  const int n = M.job;
  if (JOBS[n].time > 0) {
    M.jobT -= dt;
    if (M.jobT <= 0 && n != 4) {
      endJob(false, "Too slow");
      return;
    }
  }
  if (n == 0 || n == 2) {
    for (int i = 0; i < len(gates); i++)
      if (hypot(gates[i].x - M.x, gates[i].z - M.z) < 5.5) {
        if (n == 0 && i > 0) continue;
        cut(gates, i);
        M.got++;
        blip(BL_COIN);
        miniMsg(n == 0 ? str(M.got) + " of 4 delivered" : str(M.got) + " of 6 envelopes");
        break;
      }
    if (!len(gates)) endJob(true, "");
  } else if (n == 1) {
    const int k = carById(M.special);
    if (k < 0 || cars[k].st == CS_WRECK) {
      endJob(false, "Number Nine is no more");
      return;
    }
    if (M.stage == 0 && M.inCar && cars[M.car].id == M.special) {
      M.stage = 1;
      crime(1.6);
      miniLine(W_MURRAY, "You got her! Now lose the badges and bring her to Tenth. Mind the paint!");
    }
    if (M.stage == 1 && M.inCar && cars[M.car].id == M.special && hypot(jobX(1) - M.x, jobZ(1) - M.z) < 9) {
      if (M.heat >= 1) {
        if (M.msgT <= 0) miniMsg("Lose the police first");
      } else
        endJob(true, "");
    }
  } else if (n == 3) {
    const int k = carById(M.special);
    if (k < 0 || cars[k].hp < CARS[2].hp * .55) {
      endJob(false, "Mother felt that one");
      return;
    }
    if (M.inCar && cars[M.car].id == M.special && len(gates) && hypot(gates[0].x - M.x, gates[0].z - M.z) < 10) {
      cut(gates, 0);
      blip(BL_COIN);
      if (!len(gates)) endJob(true, "");
    }
  } else if (n == 4) {
    if (M.inCar) M.score += (M.slide > 3 ? M.slide * 14 : 0) * dt + fmax(0, hypot(cars[M.car].vx, cars[M.car].vz) - 20) * 5 * dt;
    if (M.score >= 2600) endJob(true, "");
    else if (M.jobT <= 0) endJob(false, "Out of film");
  } else if (n == 5) {
    const int k = carById(M.special);
    if (k < 0 || cars[k].st == CS_WRECK || cars[k].hp <= 0) endJob(true, "");
  }
}
// ---- one step --------------------------------------------------------------
void tickCars(num dt) {
  for (int i = 0; i < len(cars); i++) {
    Car &c = cars[i];
    const CarDef &d = CARS[c.kind];
    const num D = hypot(c.x - M.x, c.z - M.z), v = hypot(c.vx, c.vz);
    if (c.hp < d.hp * .35 && rnd() < dt * 9) puff(c.x + cos(c.yaw) * d.l * .36, d.h * .7, c.z + sin(c.yaw) * d.l * .36, 0, 2.2, 0, 1.2, .5 + rnd() * .5, c.hp < d.hp * .15 ? 0x2a262c : 0x8a8688);
    if (c.hp <= 0 && c.st != CS_WRECK) {
      c.fire += dt;
      if (rnd() < dt * 26) puff(c.x + (rnd() - .5) * 2, 1, c.z + (rnd() - .5) * 2, 0, 3, 0, .5, .6, 0xff8a2a, 2);
      if (c.fire > 2.6) wreck(c);
    }
    if (c.st == CS_HERO) continue;
    if (c.loose > 0 || c.st == CS_PARKED || c.st == CS_WRECK) {
      c.loose -= dt;
      if (v > .05 || c.loose > 0) drive(c, 0, 0, c.loose > 0, dt);
      c.vx *= exp(-1.6 * dt);
      c.vz *= exp(-1.6 * dt);
      if (c.loose <= 0 && c.st == CS_AI) laneFrom(c);
      continue;
    }
    if (c.st == CS_AI || c.st == CS_LOTT) {
      num want = c.st == CS_LOTT ? 17 : 9.5;
      const num dx = c.tx - c.x, dz = c.tz - c.z, T = hypot(dx, dz);
      if (T < 2.6 || (dx * cos(c.yaw) + dz * sin(c.yaw) < 0 && T < 9)) {
        if (c.leg == 0) {
          const int g = lightFor(c.ni, c.nj, c.dir % 2 == 0);
          if (g == 2 || c.st == CS_LOTT || c.wait > 14) {
            int pick = -1;
            const int o = int(rnd() * 4);
            for (int k = 0; k < 4; k++) {
              const int e = k == 0 && rnd() < .55 ? c.dir : (o + k) % 4;
              if (e == (c.dir + 2) % 4 || !nodeOk(c.ni + int(DXS[e]), c.nj + int(DZS[e]))) continue;
              pick = e;
              break;
            }
            if (pick < 0)
              for (int e = 0; e < 4; e++)
                if (e != (c.dir + 2) % 4 && nodeOk(c.ni + int(DXS[e]), c.nj + int(DZS[e]))) pick = e;
            c.out = pick < 0 ? (c.dir + 2) % 4 : pick;
            c.leg = 1;
            c.wait = 0;
          } else {
            want = 0;
            c.wait += dt;
          }
        } else {
          c.dir = c.out;
          c.ni += int(DXS[c.dir]);
          c.nj += int(DZS[c.dir]);
          c.leg = 0;
        }
        aimAt(c);
      } else if (c.leg == 0 && T < 14 && c.st == CS_AI && lightFor(c.ni, c.nj, c.dir % 2 == 0) != 2)
        want = fmin(want, fmax(0, T - 2) * .8);
      if (c.leg == 1) want = fmin(want, c.st == CS_LOTT ? 12 : c.out == c.dir ? 9 : 6);
      // mind what is ahead
      const num ch = cos(c.yaw), sh = sin(c.yaw);
      bool blocked = false;
      for (int k = 0; k < len(cars) && c.st == CS_AI; k++) {
        if (k == i) continue;
        const num ex = cars[k].x - c.x, ez = cars[k].z - c.z, f = ex * ch + ez * sh, s = -ex * sh + ez * ch;
        if (f > 0 && f < 6.5 + v * .9 && fabs(s) < 1.9) {
          want = fmin(want, fmax(0, f - 6.3) * .9);
          blocked = true;
        }
      }
      if (!M.inCar && c.st == CS_AI) {
        const num ex = M.x - c.x, ez = M.z - c.z, f = ex * ch + ez * sh, s = -ex * sh + ez * ch;
        if (f > 0 && f < 5 + v && fabs(s) < 1.6) {
          want = 0;
          blocked = true;
        }
      }
      if (blocked && v < .5) {
        c.stuck += dt;
        if (c.stuck > 3.5 && c.horn <= 0 && D < 30) {
          blip(BL_HORN, .35);
          c.horn = 3 + rnd() * 5;
        }
      } else
        c.stuck = fmax(0, c.stuck - dt);
      c.horn -= dt;
      const num a = wrapA(atan2(c.tz - c.z, c.tx - c.x) - c.yaw), nv = damp(v, want, want < v ? 5 : 1.5, dt);
      c.yaw = wrapA(c.yaw + clamp(a, -1, 1) * fmin(1, nv * .42) * 3.4 * dt);
      c.vx = cos(c.yaw) * nv;
      c.vz = sin(c.yaw) * nv;
      c.x += c.vx * dt;
      c.z += c.vz * dt;
      continue;
    }
    if (c.st == CS_COP) {
      const num gx = M.x - c.x, gz = M.z - c.z;
      num tx = M.x, tz = M.z;
      const int hi = int(floor(M.x / PX + .5)), hj = int(floor(M.z / PZ + .5)), ci = int(floor(c.x / PX + .5)), cj = int(floor(c.z / PZ + .5));
      const bool sameZ = fabs(gz) < RW + 2, sameX = fabs(gx) < RW + 2, onZ = fabs(c.x - ci * PX) < RW + 1, onX = fabs(c.z - cj * PZ) < RW + 1;
      if (D > 16 && !sameZ && !sameX) {  // by the streets: along one, then the other
        if (onX && fabs(c.x - hi * PX) > 5) {
          tx = hi * PX;
          tz = cj * PZ;
        } else if (onZ) {
          tx = ci * PX;
          tz = hj * PZ;
          if (fabs(c.z - tz) < 5) tx = M.x;
        }
      }
      const num a = wrapA(atan2(tz - c.z, tx - c.x) - c.yaw);
      if (c.back > 0) {
        c.back -= dt;
        drive(c, -1, a > 0 ? -1 : 1, false, dt);
      } else {
        const bool close_ = D < 9 && (!M.inCar || hypot(cars[M.car].vx, cars[M.car].vz) < 3);
        drive(c, close_ ? (v > 3 ? -1 : 0) : fabs(a) > 1.2 && v > 9 ? -.4 : 1, clamp(a * 1.9, -1, 1), fabs(a) > 1.1 && v > 12, dt, .82 + .07 * M.heat);
        c.stuck = v < 1.2 && !close_ ? c.stuck + dt : 0;
        if (c.stuck > 1.1) {
          c.back = .9;
          c.stuck = 0;
        }
      }
    }
  }
  // cars against cars: two circles each
  for (int i = 0; i < len(cars); i++)
    for (int j = i + 1; j < len(cars); j++) {
      Car &a = cars[i];
      Car &b = cars[j];
      if (fabs(a.x - b.x) > 9 || fabs(a.z - b.z) > 9) continue;
      const CarDef &da = CARS[a.kind];
      const CarDef &db = CARS[b.kind];
      for (int e = -1; e <= 1; e += 2)
        for (int f = -1; f <= 1; f += 2) {
          const num ax = a.x + cos(a.yaw) * da.l * .27 * e, az = a.z + sin(a.yaw) * da.l * .27 * e, bx = b.x + cos(b.yaw) * db.l * .27 * f, bz = b.z + sin(b.yaw) * db.l * .27 * f, dx = bx - ax, dz = bz - az, D = hypot(dx, dz), r = (da.w + db.w) * .54;
          if (D >= r || D < 1e-6) continue;
          const num nx = dx / D, nz = dz / D, p = (r - D) * .5, ma = da.hp, mb = db.hp, w = mb / (ma + mb);
          a.x -= nx * p * 2 * w;
          a.z -= nz * p * 2 * w;
          b.x += nx * p * 2 * (1 - w);
          b.z += nz * p * 2 * (1 - w);
          const num vn = (b.vx - a.vx) * nx + (b.vz - a.vz) * nz;
          if (vn >= 0) continue;
          const num k = -vn * 1.25;
          a.vx -= nx * k * w;
          a.vz -= nz * k * w;
          b.vx += nx * k * (1 - w);
          b.vz += nz * k * (1 - w);
          a.spin += (cos(a.yaw) * -nz + sin(a.yaw) * nx) * e * fmin(3, -vn * .12);
          b.spin += (cos(b.yaw) * nz - sin(b.yaw) * nx) * f * fmin(3, -vn * .12);
          if (vn < -3) {
            const num h = -vn;
            a.loose = fmax(a.loose, .9);
            b.loose = fmax(b.loose, .9);
            a.hp -= h * (b.st == CS_HERO ? 1.5 : .7);
            b.hp -= h * (a.st == CS_HERO ? 1.5 : .7);
            const bool mine = a.st == CS_HERO || b.st == CS_HERO, badge = a.st == CS_COP || b.st == CS_COP;
            if (hypot(a.x - M.x, a.z - M.z) < 50) {
              blip(BL_CRASH, clamp(h / 20, .1, .8));
              sparks((ax + bx) * .5, (az + bz) * .5, int(h * .8), 0xffc860);
            }
            if (mine) {
              M.shake = fmax(M.shake, clamp(h / 22, 0, 1));
              if (badge) crime(.35);
              else if (h > 9) crime(.12);
              if (M.job == 4) M.score += h * 9;
            }
          }
        }
    }
  // forget what is far away
  for (int i = len(cars) - 1; i >= 0; i--) {
    const Car &c = cars[i];
    if (c.st == CS_HERO || c.id == M.special) continue;
    const num D = hypot(c.x - M.x, c.z - M.z);
    if (D > 170 || (c.st == CS_WRECK && D > 70) || (c.st == CS_COP && M.heat < .5 && D > 60)) {
      cut(cars, i);
      if (M.car > i) M.car--;
    }
  }
}
void hitPed(Ped &p, num vx, num vz, bool mine) {
  p.st = 2;
  p.t = 0;
  p.vx = vx * .8;
  p.vz = vz * .8;
  p.vy = 3 + hypot(vx, vz) * .22;
  blip(BL_HIT, .7);
  if (mine) crime(.55);
}
void tickPeds(num dt) {
  for (Ped &p : peds) {
    const num D = hypot(p.x - M.x, p.z - M.z);
    if (p.st == 9 || D > 85) {
      placePed(p, p.st == 9 ? 6 : 45, 80);
      continue;
    }
    if (p.st == 2) {  // down, and up again
      p.t += dt;
      p.vy -= 20 * dt;
      p.y += p.vy * dt;
      if (p.y < 0) {
        p.y = 0;
        p.vy = -p.vy * .3;
        p.vx *= .6;
        p.vz *= .6;
      }
      p.x += p.vx * dt;
      p.z += p.vz * dt;
      if (pushOut(p.x, p.z, .4)) {
        p.x = outX;
        p.z = outZ;
      }
      if (p.t > 5) {
        p.st = 1;
        p.t = 0;
        p.yaw = rnd() * TAU;
      }
      continue;
    }
    if (p.st == 1) {
      p.t += dt;
      p.sp = 5;
      p.ph += dt * 15;
      p.x += cos(p.yaw) * p.sp * dt;
      p.z += sin(p.yaw) * p.sp * dt;
      if (pushOut(p.x, p.z, .4)) {
        p.x = outX;
        p.z = outZ;
        p.yaw += 1.9;
      }
      if (p.t > 6 && D > 30) placePed(p, 45, 80);
    } else {  // round the block
      const num o = RW + WALKW * .5;
      const num x0 = p.bi * PX + o, x1 = (p.bi + 1) * PX - o, z0 = p.bj * PZ + o, z1 = (p.bj + 1) * PZ - o;
      const num gx = p.turn > 0 ? (p.side == 0 || p.side == 1 ? x1 : x0) : (p.side == 0 || p.side == 3 ? x0 : x1), gz = p.turn > 0 ? (p.side == 0 || p.side == 3 ? z0 : z1) : (p.side == 0 || p.side == 1 ? z0 : z1);
      const num a = atan2(gz - p.z, gx - p.x);
      p.yaw = wrapA(p.yaw + wrapA(a - p.yaw) * fmin(1, dt * 6));
      p.x += cos(a) * p.sp * dt;
      p.z += sin(a) * p.sp * dt;
      p.ph += dt * p.sp * 4.2;
      if (hypot(gx - p.x, gz - p.z) < .6) p.side = (p.side + (p.turn > 0 ? 1 : 3)) % 4;
    }
    for (const Car &c : cars) {
      const num v = hypot(c.vx, c.vz);
      if (v < 2.5) continue;
      const num ex = p.x - c.x, ez = p.z - c.z, f = ex * cos(c.yaw) + ez * sin(c.yaw), s = -ex * sin(c.yaw) + ez * cos(c.yaw);
      if (fabs(f) < CARS[c.kind].l * .5 + .3 && fabs(s) < CARS[c.kind].w * .5 + .3) hitPed(p, c.vx, c.vz, c.st == CS_HERO);
      else if (p.st == 0 && f > 0 && f < 6 + v * .5 && fabs(s) < 2.6 && (c.st == CS_HERO || c.st == CS_COP || v > 11)) {
        p.st = 1;
        p.t = 0;
        p.yaw = c.yaw + (s > 0 ? 1.4 : -1.4);
      }
      if (p.st == 2) break;
    }
  }
}
void throwCone() {
  if (M.cones <= 0 || M.throwT > 0) return;
  M.throwT = .38;
  M.cones--;
  num a = M.yaw, best = 1.0;
  const num R = 24;  // a little help with the aim
  for (const Ped &p : peds) {
    const num d = hypot(p.x - M.x, p.z - M.z), e = fabs(wrapA(atan2(p.z - M.z, p.x - M.x) - M.yaw)) + d / 60;
    if (p.st != 2 && d < R && e < best * .8) {
      best = e;
      a = atan2(p.z - M.z, p.x - M.x);
    }
  }
  for (const Car &c : cars) {
    const num d = hypot(c.x - M.x, c.z - M.z), e = fabs(wrapA(atan2(c.z - M.z, c.x - M.x) - M.yaw)) + d / 60;
    if (d < R && e < best) {
      best = e;
      a = atan2(c.z + c.vz * d / 26 - M.z, c.x + c.vx * d / 26 - M.x);
    }
  }
  M.yaw = a;
  Cone3 c;
  c.x = M.x + cos(a) * .7;
  c.z = M.z + sin(a) * .7;
  c.y = 1.5;
  c.vx = cos(a) * 26;
  c.vz = sin(a) * 26;
  c.vy = 3.4;
  cones.push_back(c);
  blip(BL_THROW);
}
void miniTick(num dt) {
  M.t += dt;
  M.day = fmod(M.day + dt / 420, 1);
  M.throwT -= dt;
  M.msgT -= dt;
  M.bigT -= dt;
  M.hurtT -= dt;
  M.hitT -= dt;
  M.fade = fmax(0, M.fade - dt * 1.2);
  M.slide = damp(M.slide, 0, 6, dt);
  M.shake = damp(M.shake, 0, 6, dt);
  if (len(lines)) {
    M.lineT -= dt;
    if (M.lineT <= 0) {
      cut(lines, 0);
      if (len(lines)) M.lineT = 1.6 + len(lines[0].s) * .052;
    }
  }
  // keys and stick
  num kx = (keyOn[KEY_RIGHT] ? 1 : 0) - (keyOn[KEY_LEFT] ? 1 : 0), ky = (keyOn[KEY_DOWN] ? 1 : 0) - (keyOn[KEY_UP] ? 1 : 0);
  const num mag = hypot(M.stickX, M.stickY);
  if (hasKey(KEY_ENTER) || M.enterT > 0) {
    M.enterT = 0;
    if (M.inCar) {
      if (hypot(cars[M.car].vx, cars[M.car].vz) < 9) leaveCar();
      else miniMsg("Too fast to jump out");
    } else {
      const int k = nearCar(4.6);
      if (k >= 0) {
        Car &c = cars[k];
        if (c.st == CS_AI || c.st == CS_COP) {  // somebody was in there
          crime(c.st == CS_COP ? 1.6 : .7);
          Ped p;
          placePed(p, 0, 999);
          p.x = c.x - sin(c.yaw) * -2.0;
          p.z = c.z + cos(c.yaw) * -2.0;
          p.st = 1;
          p.yaw = c.yaw - 1.57;
          if (len(peds) > 34) cut(peds, 0);
          peds.push_back(p);
          miniMsg("You took a " + CARS[c.kind].name);
        }
        c.st = CS_HERO;
        c.loose = 0;
        M.car = k;
        M.inCar = true;
        blip(BL_TAP);
      }
    }
  }
  if (M.inCar) {
    Car &c = cars[M.car];
    num thr = -ky, steer = kx;
    if (mag > .25) {  // the stick points where to go
      const num a = atan2(M.stickY, M.stickX) - PI * .25, e = wrapA(a - c.yaw), f = c.vx * cos(c.yaw) + c.vz * sin(c.yaw);
      if (fabs(e) > 2.3 && f < 6) {
        thr = -1;
        steer = e > 0 ? -1 : 1;
      } else {
        thr = fabs(e) > 1.9 ? -.6 : mag;
        steer = clamp(e * 1.7, -1, 1);
      }
    }
    const bool hand = keyOn[KEY_A];
    drive(c, thr, steer, hand, dt, 1.08);
    M.x = c.x;
    M.z = c.z;
    M.yaw = c.yaw;
    const num v = hypot(c.vx, c.vz);
    M.sp = v;
    const num top = CARS[c.kind].top, gear = fmin(4, floor(v / top * 5)), part = v / top * 5 - gear;
    synth().engine(clamp(.18 + part * .55 + gear * .07 + (thr > 0 ? .08 : 0), 0, 1), .55 + .45 * fabs(thr));
    if (hasKey(KEY_B)) {
      blip(BL_HORN);
      for (Ped &p : peds)
        if (p.st == 0 && hypot(p.x - M.x, p.z - M.z) < 13) {
          p.st = 1;
          p.t = 0;
          p.yaw = atan2(p.z - M.z, p.x - M.x);
        }
    }
    if (c.hp <= 0 && c.fire > 1.8) {
      leaveCar();
      M.hp -= 25;
      miniMsg("Get clear of it!");
    }
  } else {
    num vx = 0, vz = 0;
    if (mag > .2) {
      const num a = atan2(M.stickY, M.stickX) - PI * .25;
      vx = cos(a) * mag;
      vz = sin(a) * mag;
    } else if (kx != 0 || ky != 0) {
      const num a = atan2(ky, kx) - PI * .25;
      vx = cos(a);
      vz = sin(a);
    }
    const num g = hypot(vx, vz), want = g > 0 ? (keyOn[KEY_B] || mag > .85 ? 7.6 : 4.8) * fmin(1, g) : 0;
    M.sp = damp(M.sp, want, 12, dt);
    if (g > 0) M.yaw = wrapA(M.yaw + wrapA(atan2(vz, vx) - M.yaw) * fmin(1, dt * 14));
    M.x += cos(M.yaw) * M.sp * dt;
    M.z += sin(M.yaw) * M.sp * dt;
    M.ph += M.sp * dt * 2.5;
    if (pushOut(M.x, M.z, .45)) {
      M.x = outX;
      M.z = outZ;
    }
    for (Car &c : cars) {
      const num ex = M.x - c.x, ez = M.z - c.z, ch = cos(c.yaw), sh = sin(c.yaw), f = ex * ch + ez * sh, s = -ex * sh + ez * ch, hl = CARS[c.kind].l * .5 + .4, hw = CARS[c.kind].w * .5 + .4;
      if (fabs(f) > hl || fabs(s) > hw) continue;
      const num v = hypot(c.vx, c.vz);
      if (v > 5 && M.hurtT <= 0) {
        M.hp -= v * 2.2;
        M.hurtT = .8;
        M.shake = 1;
        blip(BL_HIT);
      }
      const num push = hl - fabs(f) < hw - fabs(s) ? 1 : 0, sf = f > 0 ? 1 : -1, ss = s > 0 ? 1 : -1;
      if (push > 0) {
        M.x += ch * (hl - fabs(f)) * sf;
        M.z += sh * (hl - fabs(f)) * sf;
      } else {
        M.x += -sh * (hw - fabs(s)) * ss;
        M.z += ch * (hw - fabs(s)) * ss;
      }
    }
    if (hasKey(KEY_A)) throwCone();
    synth().engine(0, 0);
    if (M.hurtT < -4) M.hp = fmin(100, M.hp + dt * 5);
  }
  M.recT += dt;
  if (M.recT > 1.2) {
    M.recT = 0;
    for (int i = 0; i < 15; i++) M.rec[i] = M.rec[i + 1];
    M.rec[15] = clamp(M.sp / 32, .04, 1);
  }
  tickCars(dt);
  tickPeds(dt);
  // cones in the air
  for (int i = len(cones) - 1; i >= 0; i--) {
    Cone3 &c = cones[i];
    c.t += dt;
    c.vy -= 13 * dt;
    c.x += c.vx * dt;
    c.y += c.vy * dt;
    c.z += c.vz * dt;
    c.spin += dt * 13;
    bool gone = c.t > 3;
    if (c.y < 0) {
      c.y = 0;
      c.vy = fabs(c.vy) * .3;
      c.vx *= .5;
      c.vz *= .5;
    }
    if (c.t < 1.2 && pushOut(c.x, c.z, .3)) {
      c.vx *= -.3;
      c.vz *= -.3;
      c.x = outX;
      c.z = outZ;
    }
    if (hypot(c.vx, c.vz) > 8) {
      for (Ped &p : peds)
        if (p.st != 2 && hypot(p.x - c.x, p.z - c.z) < 1.1) {
          hitPed(p, c.vx * .35, c.vz * .35, true);
          c.vx *= -.2;
          c.vz *= -.2;
          break;
        }
      for (Car &q : cars)
        if (hypot(q.x - c.x, q.z - c.z) < 2.0) {
          q.vx += c.vx * .16;
          q.vz += c.vz * .16;
          q.spin += (rnd() - .5) * 3;
          q.loose = 1.3;
          q.hp -= 14;
          blip(BL_HIT, .7);
          sparks(c.x, c.z, 6, 0xff8a2a);
          if (q.st == CS_AI) crime(.15);
          if (q.st == CS_COP) crime(.3);
          c.vx *= -.2;
          c.vz *= -.2;
          break;
        }
    }
    if (gone) cut(cones, i);
  }
  for (int i = len(puffs) - 1; i >= 0; i--) {
    Puff &p = puffs[i];
    p.t += dt;
    p.x += p.vx * dt;
    p.y += p.vy * dt;
    p.z += p.vz * dt;
    if (p.kind == 1) p.vy -= 16 * dt;
    if (p.y < .05) p.y = .05;
    if (p.t > p.life) cut(puffs, i);
  }
  // hydrants
  if (M.inCar && M.sp > 5)
    for (int i = len(hydrants) - 1; i >= 0; i--)
      if (hypot(hydrants[i].x - M.x, hydrants[i].z - M.z) < 2.1) {
        fallen.push_back(hydrants[i]);
        cut(hydrants, i);
        M.smashed++;
        M.cash += 5;
        blip(BL_HIT);
        if (M.job == 4) M.score += 220;
        miniMsg("+$5 in quarters");
        if (len(fallen) > 12) {
          hydrants.push_back(fallen[0]);
          cut(fallen, 0);
        }
      }
  for (const Pt &f : fallen)
    if (hypot(f.x - M.x, f.z - M.z) < 60 && rnd() < dt * 30) puff(f.x, .3, f.z, (rnd() - .5) * 2, 9 + rnd() * 3, (rnd() - .5) * 2, 1.1, .35, 0xbfe6ff, 1);
  // traffic and police
  M.spawnT -= dt;
  int n = 0, cops = 0;
  for (const Car &c : cars) {
    if (c.st == CS_AI) n++;
    if (c.st == CS_COP) cops++;
  }
  if (M.spawnT <= 0 && n < 17) {
    spawnTraffic(M.t < 1 ? 14 : 62);
    M.spawnT = M.t < 1 ? 0 : .35;
  }
  num nearest = 999;
  for (const Car &c : cars)
    if (c.st == CS_COP) nearest = fmin(nearest, hypot(c.x - M.x, c.z - M.z));
  if (M.heat >= 1) {
    M.copT -= dt;
    if (cops < int(M.heat) + 1 && M.copT <= 0) {
      M.copT = 2.2;
      for (int k = 0; k < 20; k++) {
        const int i = int(rnd() * (NX + 1)), j = int(rnd() * (NZ + 1));
        const num d = hypot(i * PX - M.x, j * PZ - M.z);
        if (d < 65 || d > 130) continue;
        addCar(5, i * PX, j * PZ, atan2(M.z - j * PZ, M.x - i * PX), CS_COP);
        break;
      }
    }
    M.seen += dt;
    if (nearest < 42) M.seen = fmin(M.seen, 2);
    if (M.seen > 5) M.heat -= dt * .32;
    M.sirenT -= dt;
    if (M.sirenT <= 0 && nearest < 90) {
      blip(BL_SIREN, clamp(1.2 - nearest / 80, .15, 1));
      M.sirenT = .8;
    }
    M.busted = nearest < 7 && M.sp < 2.2 ? M.busted + dt : fmax(0, M.busted - dt * 2);
    if (M.busted > 2.1) respawn("BOOKED", "The 14th Precinct thanks you", true);
  } else {
    M.heat = fmax(0, M.heat - dt * .06);
    M.busted = 0;
  }
  if (M.hp <= 0) respawn("FLATTENED", "Midtown General patched you up", false);
  if (M.inCar && planAt(int(floor(M.x / PX)), int(floor(M.z / PZ))) == BK_SPRAY && M.sp < 4) {  // the paint shop
    Car &c = cars[M.car];
    if (M.cash >= 100 && (M.heat > 0 || c.hp < CARS[c.kind].hp)) {
      M.cash -= 100;
      M.heat = 0;
      c.hp = CARS[c.kind].hp;
      c.fire = 0;
      if (c.id != M.special) c.c = PAINT[int(rnd() * 10)];
      miniBig("NO QUESTIONS", "New paint, no police  -$100");
      blip(BL_COIN);
      for (int i = 0; i < 20; i++) puff(c.x + (rnd() - .5) * 4, 1, c.z + (rnd() - .5) * 4, 0, 1, 0, 1, .9, c.c);
    }
  }
  if (!M.inCar && M.cones < 12 && planAt(int(floor(M.x / PX)), int(floor(M.z / PZ))) == BK_LOT) {
    M.cones = 12;
    miniMsg("Pockets full of cones");
    blip(BL_COIN);
  }
  if (M.cash > M.best) M.best = M.cash;
  tickJob(dt);
  const num ahead = M.inCar ? .75 : .3;
  M.camX = damp(M.camX, M.x + cos(M.yaw) * M.sp * ahead, 3.4, dt);
  M.camZ = damp(M.camZ, M.z + sin(M.yaw) * M.sp * ahead, 3.4, dt);
  M.zoom = damp(M.zoom, M.inCar ? 10.4 - clamp(M.sp / 30, 0, 1) * 3.0 : 13, 1.6, dt);
}
// ---- drawing ---------------------------------------------------------------
num nightNow() { return sat((.24 - M.day) / .06) + sat((M.day - .74) / .06); }
bool shown(num x, num z, num r, num up) {  // near enough to the picture
  toScreen(x, 0, z);
  const num m = r * camF;
  return sX > tX - m && sX < 720 * tS + tX + m && sY > tY - m && sY - up * camF * .82 < 840 * tS + tY + m;
}
void drawCarAt(num x, num z, num yaw, int k, int c, num night, bool siren, num y = 0) {
  const CarDef &d = CARS[k];
  const num l = d.l, w = d.w, h = d.h, ch = cos(yaw), sh = sin(yaw);
  for (int e = -1; e <= 1; e += 2)
    for (int s = -1; s <= 1; s += 2) block3(x + ch * l * .31 * e - sh * w * .42 * s, z + sh * l * .31 * e + ch * w * .42 * s, yaw, .72, .28, y, y + .66, 0x17151b);
  const num b0 = y + .30, b1 = y + h * .56;
  block3(x, z, yaw, l, w, b0, b1, c, .96, .93);
  if (k == 3) block3(x - ch * .7, z - sh * .7, yaw, l * .72, w * .98, b1, y + h, lit(c, 1.05), .99, .97);
  if (k == 3) block3(x + ch * l * .36, z + sh * l * .36, yaw, l * .22, w * .9, b1, y + h * .82, 0x2b3a48, .7, .92, -.15);
  else {
    const num cl = k == 6 ? .62 : k == 4 ? .32 : k == 2 ? .42 : .50, at = k == 4 ? .08 : k == 2 ? -.06 : -.03;
    block3(x + ch * l * at, z + sh * l * at, yaw, l * cl, w * .88, b1, y + h - .06, 0x26323f, .74, .86, -.05, c);
    if (k == 4) {  // the bed
      for (int s = -1; s <= 1; s += 2) block3(x - ch * l * .28 - sh * w * .42 * s, z - sh * l * .28 + ch * w * .42 * s, yaw, l * .40, .14, b1, b1 + .32, c);
    }
  }
  if (k == 0) {
    block3(x - ch * .1, z - sh * .1, yaw, .5, .9, y + h - .06, y + h + .28, 0xfff0b0);
    block3(x, z, yaw, l * .9, w * .985, y + .62, y + .74, 0x1d1b20, 1, 1.0);
  }
  if (k == 5) {
    const bool f = fmod(M.t * 5, 1) < .5;
    block3(x - sh * .4, z + ch * .4, yaw, .4, .7, y + h - .06, y + h + .2, siren && f ? 0xff3020 : 0x8a2018);
    block3(x + sh * .4, z - ch * .4, yaw, .4, .7, y + h - .06, y + h + .2, siren && !f ? 0x4080ff : 0x204a9a);
    block3(x, z, yaw, l * .40, w * .99, y + .5, y + .78, 0x24408a);
  }
  if (k == 2) block3(x - ch * l * .43, z - sh * l * .43, yaw, .3, w * .86, b1 + .16, b1 + .26, lit(c, .8));
  for (int s = -1; s <= 1; s += 2) {
    block3(x + ch * l * .485 - sh * w * .32 * s, z + sh * l * .485 + ch * w * .32 * s, yaw, .16, .42, y + .56, y + .76, mix(0xe4dcc0, WHITE, night));
    block3(x - ch * l * .485 - sh * w * .33 * s, z - sh * l * .485 + ch * w * .33 * s, yaw, .16, .40, y + .56, y + .76, mix(0xb8241a, 0xff3a26, night));
  }
}
void drawPerson(num x, num y, num z, num yaw, num ph, num sp, int top, int leg, int skin, bool down, int hat = -1) {
  if (down) {
    block3(x, z, yaw, 1.5, .5, y, y + .32, top);
    block3(x + cos(yaw) * .9, z + sin(yaw) * .9, yaw, .36, .36, y, y + .34, skin);
    return;
  }
  const num s = sin(ph * 2) * fmin(.34, sp * .09), ch = cos(yaw), sh = sin(yaw), b = fabs(cos(ph * 2)) * fmin(.08, sp * .02);
  block3(x + ch * s - sh * .14, z + sh * s + ch * .14, yaw, .28, .24, y, y + .82, leg);
  block3(x - ch * s + sh * .14, z - sh * s - ch * .14, yaw, .28, .24, y, y + .82, leg);
  block3(x, z, yaw, .36, .62, y + .80 + b, y + 1.44 + b, top, .95, 1.06);
  block3(x - ch * s - sh * .40, z - sh * s + ch * .40, yaw, .22, .18, y + .82 + b, y + 1.40 + b, lit(top, .86));
  block3(x + ch * s + sh * .40, z + sh * s - ch * .40, yaw, .22, .18, y + .82 + b, y + 1.40 + b, lit(top, .86));
  block3(x, z, yaw, .34, .34, y + 1.46 + b, y + 1.84 + b, skin);
  block3(x - ch * .03, z - sh * .03, yaw, .40, .40, y + 1.74 + b, y + 1.94 + b, hat < 0 ? 0x2a1c14 : hat);
  if (hat >= 0) block3(x + ch * .28, z + sh * .28, yaw, .26, .34, y + 1.74 + b, y + 1.80 + b, hat);
}
void coneAt(num x, num y, num z, num yaw) {
  block3(x, z, yaw, .52, .52, y, y + .08, 0xe06018);
  block3(x, z, yaw, .36, .36, y + .08, y + .42, 0xff7a20, .66, .66);
  block3(x, z, yaw, .24, .24, y + .42, y + .56, 0xf6f1e6, .85, .85);
  block3(x, z, yaw, .20, .20, y + .56, y + .82, 0xff7a20, .3, .3);
}
void miniGround(num night) {
  // sea, table edge, asphalt
  kind(10, M.t, 0, 0);
  tint(mix(0x2c7f96, 0x17405e, night), 1);
  DC = 0xffffff;
  DA = 1;
  // only what is near: a corner past the far plane would tilt the depth of the whole sheet
  const num gx0 = fmax(ISLE_X0, M.camX - 150), gz0 = fmax(ISLE_Z0, M.camZ - 150), gx1 = fmin(ISLE_X1, M.camX + 150), gz1 = fmin(ISLE_Z1, M.camZ + 150);
  ground3(M.camX - 150, M.camZ - 150, M.camX + 150, M.camZ + 150, -3.4);
  plain(lit(0x8d7a66, .72));
  if (gx1 >= ISLE_X1) face(ISLE_X1, -5, gz0, ISLE_X1, -5, gz1, ISLE_X1, 0, gz1, ISLE_X1, 0, gz0);
  plain(lit(0x8d7a66, .95));
  if (gz1 >= ISLE_Z1) face(gx0, -5, ISLE_Z1, gx1, -5, ISLE_Z1, gx1, 0, ISLE_Z1, gx0, 0, ISLE_Z1);
  kind(12, 0, 0, 0);
  tint(0x4c4954, 1);
  ground3(gx0, gz0, gx1, gz1, 0);
  const int i0 = int(clamp(floor(M.camX / PX) - 2, 0, NX)), i1 = int(clamp(floor(M.camX / PX) + 3, 0, NX)), j0 = int(clamp(floor(M.camZ / PZ) - 2, 0, NZ)), j1 = int(clamp(floor(M.camZ / PZ) + 3, 0, NZ));
  // markings
  for (int i = i0; i <= i1; i++)
    for (int j = j0; j <= j1; j++) {
      const num x = i * PX, z = j * PZ;
      if (!shown(x, z, 60, 0)) continue;
      plain(0xf0c850, .9);
      if (j < NZ)
        for (int k = 0; k < 5; k++) flat3(x - .10, z + 12.5 + k * 6, x + .10, z + 15.5 + k * 6, .012);
      if (i < NX)
        for (int k = 0; k < 7; k++) flat3(x + 12.5 + k * 6, z - .10, x + 15.5 + k * 6, z + .10, .012);
      plain(0xe9e4d8, .82);
      for (int k = 0; k < 7; k++) {
        const num o = -5.4 + k * 1.8;
        if (j < NZ) flat3(x + o - .45, z + 7.6, x + o + .45, z + 10.0, .012);
        if (j > 0) flat3(x + o - .45, z - 10.0, x + o + .45, z - 7.6, .012);
        if (i < NX) flat3(x + 7.6, z + o - .45, x + 10.0, z + o + .45, .012);
        if (i > 0) flat3(x - 10.0, z + o - .45, x - 7.6, z + o + .45, .012);
      }
      // a manhole each
      kind(0, 0, 0, 0);
      tint(0x35323b, 1);
      disc3(x + 2.2, .012, z - 1.6, .6, 10);
    }
  // pavements and what grounds are made of
  for (int j = 0; j < NZ; j++)
    for (int i = 0; i < NX; i++) {
      const num x0 = i * PX + RW, x1 = (i + 1) * PX - RW, z0 = j * PZ + RW, z1 = (j + 1) * PZ - RW;
      if (!shown((x0 + x1) * .5, (z0 + z1) * .5, 42, 0)) continue;
      const int k = planAt(i, j);
      plain(lit(0xb4aca0, .60));
      face(x1, 0, z0, x1, 0, z1, x1, .16, z1, x1, .16, z0);
      plain(lit(0xb4aca0, .80));
      face(x0, 0, z1, x1, 0, z1, x1, .16, z1, x0, .16, z1);
      kind(12, 0, 0, 0);
      tint(0xb9b1a5, 1);
      flat3(x0, z0, x1, z1, .16);
      const int inner = k == BK_PARKLAND ? 0x6f9a48 : k == BK_LOT || k == BK_TOW || k == BK_CABS || k == BK_SPRAY || k == BK_DOCK ? 0x67636c : k == BK_PLAZA ? 0xc7bca4 : 0x8f887f;
      tint(inner, 1);
      flat3(x0 + WALKW, z0 + WALKW, x1 - WALKW, z1 - WALKW, .17);
      const num cx = (x0 + x1) * .5, cz = (z0 + z1) * .5;
      if (k == BK_PARKLAND) {
        tint(0xc9b489, 1);
        flat3(cx - 1.6, z0, cx + 1.6, z1, .18);
        flat3(x0, cz - 1.6, x1, cz + 1.6, .18);
        if (i == 3 && j == 0) {
          kind(10, M.t, 0, 0);
          tint(0x3f94a8, 1);
          disc3(cx + 12, .19, cz + 9, 6.5, 18, .7);
        }
      } else if (k == BK_LOT || k == BK_CABS || k == BK_TOW) {
        plain(0xf0ece0, .75);
        for (int q = 0; q < 11; q++) flat3(x0 + 6 + q * 3.6, z1 - WALKW - 6, x0 + 6.14 + q * 3.6, z1 - WALKW - .8, .18);
      } else if (k == BK_PLAZA) {
        plain(0x9d927c, 1);
        for (int q = 0; q < 5; q++) flat3(x0 + 8 + q * 8, z0 + WALKW, x0 + 8.2 + q * 8, z1 - WALKW, .18);
        block3(cx + 6, cz, 0, 9, 1.0, .17, .62, 0xd8d0c0);
        block3(cx - 9, cz + 7, .5, 5, 2.4, .17, 1.0, 0xc28a50, .1, 1, -2.2);
      }
    }
}
void miniShadows(num night) {
  const num a = .30 * (1 - night * .6);
  num y = .32;
  for (int j = 0; j < NZ; j++)
    for (int i = 0; i < NX; i++) {
      if (!shown((i + .5) * PX, (j + .5) * PZ, 62, 0)) continue;
      for (int k = bldAt[j * NX + i]; k < bldAt[j * NX + i + 1]; k++) {
        const Bld &b = blds[k];
        const num h = fmin(b.h, 30) * (1 - b.cut), sx = h * .52, sz = -h * .44;
        plain(0x14101e, a);
        y -= .0004;
        const num px[] = {b.x0, b.x0, b.x0 + sx, b.x1 + sx, b.x1 + sx, b.x1}, pz[] = {b.z1, b.z0, b.z0 + sz, b.z0 + sz, b.z1 + sz, b.z1};
        for (int q = 1; q < 5; q++) tri3(px[0], y, pz[0], px[q], y, pz[q], px[q + 1], y, pz[q + 1], 1, 0, 1, 0, 1, 0);
      }
    }
  for (const Tree &t : trees)
    if (shown(t.x, t.z, 5, 0)) {
      plain(0x14101e, a);
      y -= .0004;
      disc3(t.x + 1.7, y, t.z - 1.5, t.r * 1.05, 9);
    }
  for (const Car &c : cars)
    if (shown(c.x, c.z, 6, 0)) {
      const CarDef &d = CARS[c.kind];
      const num ch = cos(c.yaw), sh = sin(c.yaw), l = d.l * .52, w = d.w * .54, ox = d.h * .30, oz = -d.h * .26;
      plain(0x0c0914, .42);
      y -= .0004;
      const num f = y - .20;
      face(c.x + ch * l - sh * w + ox, f, c.z + sh * l + ch * w + oz, c.x - ch * l - sh * w + ox, f, c.z - sh * l + ch * w + oz, c.x - ch * l + sh * w + ox, f, c.z - sh * l - ch * w + oz, c.x + ch * l + sh * w + ox, f, c.z + sh * l - ch * w + oz);
    }
}
void drawBld(const Bld &b, num night) {
  const num h = lerp(b.h, 2.6, b.cut), cx = (b.x0 + b.x1) * .5, cz = (b.z0 + b.z1) * .5, w = b.x1 - b.x0, d = b.z1 - b.z0;
  const int glow_ = b.seed % 5 == 0 ? 0xbfe0ff : 0xffd38a;
  const num on = night > .02 ? b.lit * night : .04, sd = fmod(b.seed * .0131, .9) + .01, g = b.h > 9 ? 3.6 : 0;
  for (int s = 0; s < 2; s++) {  // the two walls that face the camera
    const int c = lit(b.c, s ? .98 : .64);
    if (b.cut < .5 && b.h > 5) {
      kind(9 + sd, b.wx, b.wy, on);
      DC = glow_;
      DA = 1;
      tint(c, 1);
      if (s) face(b.x0, h, b.z1, b.x1, h, b.z1, b.x1, g, b.z1, b.x0, g, b.z1, w, h - g);
      else face(b.x1, h, b.z1, b.x1, h, b.z0, b.x1, g, b.z0, b.x1, g, b.z1, d, h - g);
    } else {
      plain(c);
      if (s) face(b.x0, h, b.z1, b.x1, h, b.z1, b.x1, g, b.z1, b.x0, g, b.z1);
      else face(b.x1, h, b.z1, b.x1, h, b.z0, b.x1, g, b.z0, b.x1, g, b.z1);
    }
    if (g > 0) {  // shops
      const num top = fmin(g, h);
      plain(lit(b.trim, s ? .80 : .55));
      if (s) face(b.x0, top, b.z1, b.x1, top, b.z1, b.x1, 0, b.z1, b.x0, 0, b.z1);
      else face(b.x1, top, b.z1, b.x1, top, b.z0, b.x1, 0, b.z0, b.x1, 0, b.z1);
      if (b.cut < .5) {
        kind(9 + sd * .7, 3.4, 3.4, .35 + .6 * night);
        DC = mix(0xffe0a0, 0xa8d8ff, hash(b.seed, s));
        tint(lit(b.trim, s ? .80 : .55), 1);
        if (s) face(b.x0 + .4, 3.2, b.z1 + .03, b.x1 - .4, 3.2, b.z1 + .03, b.x1 - .4, .3, b.z1 + .03, b.x0 + .4, .3, b.z1 + .03, w - .8, 3.4);
        else face(b.x1 + .03, 3.2, b.z1 - .4, b.x1 + .03, 3.2, b.z0 + .4, b.x1 + .03, .3, b.z0 + .4, b.x1 + .03, .3, b.z1 - .4, d - .8, 3.4);
      }
    }
  }
  if (b.cut < .5 && len(b.sign)) {  // an awning in stripes and the name over it
    const int c = hsv(hash(b.seed, 7), .62, .86);
    const int n = int(w / 1.1);
    for (int i = 0; i < n; i++) {
      plain(i & 1 ? 0xf6f1e6 : c);
      const num a = b.x0 + .3 + i * (w - .6) / n, e = b.x0 + .3 + (i + 1) * (w - .6) / n;
      face(a, 3.5, b.z1, e, 3.5, b.z1, e, 2.75, b.z1 + 1.35, a, 2.75, b.z1 + 1.35);
    }
    plain(0x1b1820);
    const num bw = fmin(w - .6, len(b.sign) * .92 + 1.2);
    face(cx - bw * .5, 5.2, b.z1 + .16, cx + bw * .5, 5.2, b.z1 + .16, cx + bw * .5, 3.7, b.z1 + .16, cx - bw * .5, 3.7, b.z1 + .16);
    // letters lie in the wall: each is set along x and stands in y
    const num z = fmin(1.15, (bw - .5) / tw(b.sign, 1));
    num x = cx - tw(b.sign, z) * .5;
    kind(1, SPREAD * z * camF * tS, .065 * z * camF * tS, 0);
    tint(mix(c, 0xfff0c0, .75), 1);
    for (int i = 0; i < len(b.sign); i++) {
      const GlyphAt &q = glyphs[glyphOf(ord(b.sign, i))];
      if (q.w > 0) {
        const num l = .08, r = q.adv + .08, up = .82, dn = .14, y0 = 4.05 + up * z, y1 = 4.05 - dn * z, xa = x - l * z, xb = x + r * z, zz = b.z1 + .2;
        const num u0 = (q.x + GX - l * EM) / AW, u1 = (q.x + GX + r * EM) / AW, v0 = (q.y + GY - up * EM) / ATLAS.h, v1 = (q.y + GY + dn * EM) / ATLAS.h;
        tri3(xa, y0, zz, xb, y0, zz, xb, y1, zz, u0, v0, u1, v0, u1, v1);
        tri3(xa, y0, zz, xb, y1, zz, xa, y1, zz, u0, v0, u1, v1, u0, v1);
      }
      x += q.adv * z;
    }
  }
  // the roof
  if (b.cut > .5) {
    plain(0x2a2630);
    flat3(b.x0, b.z0, b.x1, b.z1, h);
    plain(lit(b.c, 1.1));
    const num e = .35;
    flat3(b.x0, b.z0, b.x1, b.z0 + e, h + .02);
    flat3(b.x0, b.z1 - e, b.x1, b.z1, h + .02);
    flat3(b.x0, b.z0, b.x0 + e, b.z1, h + .02);
    flat3(b.x1 - e, b.z0, b.x1, b.z1, h + .02);
    return;
  }
  const int rc = mix(lit(b.c, .70), 0x77717a, .55);
  plain(lit(b.c, 1.12));
  flat3(b.x0, b.z0, b.x1, b.z1, h + .5);
  plain(rc);
  const num e = .5;
  flat3(b.x0 + e, b.z0 + e, b.x1 - e, b.z1 - e, h + .52);
  plain(lit(b.c, .98));
  face(b.x0, h + .5, b.z1, b.x1, h + .5, b.z1, b.x1, h, b.z1, b.x0, h, b.z1);
  plain(lit(b.c, .70));
  face(b.x1, h + .5, b.z1, b.x1, h + .5, b.z0, b.x1, h, b.z0, b.x1, h, b.z1);
  if (b.h < 5) return;
  if (b.top == 0 && w > 7) {  // a water tank on legs
    const num x = b.x0 + w * .34, z = b.z0 + d * .4;
    for (int s = 0; s < 4; s++) block3(x + (s & 1 ? .9 : -.9), z + (s > 1 ? .9 : -.9), 0, .2, .2, h + .5, h + 2.3, 0x4a4038);
    for (int s = 0; s < 8; s++) {
      const num a = TAU * s / 8 + .39, q = TAU * (s + 1) / 8 + .39;
      plain(lit(0x9a6a42, light(cos(a + .39), 0, sin(a + .39))));
      face(x + cos(a) * 1.4, h + 2.3, z + sin(a) * 1.4, x + cos(q) * 1.4, h + 2.3, z + sin(q) * 1.4, x + cos(q) * 1.3, h + 4.6, z + sin(q) * 1.3, x + cos(a) * 1.3, h + 4.6, z + sin(a) * 1.3);
      plain(lit(0x5c4636, light(cos(a) * .6, .7, sin(a) * .6)));
      tri3(x + cos(a) * 1.5, h + 4.6, z + sin(a) * 1.5, x + cos(q) * 1.5, h + 4.6, z + sin(q) * 1.5, x, h + 5.9, z, 1, 0, 1, 0, 1, 0);
    }
  } else if (b.top == 1) {
    block3(cx - w * .2, cz - d * .1, 0, 2.6, 2.0, h + .5, h + 1.8, 0xa9a7a4);
    block3(cx + w * .2, cz + d * .1, 0, 1.8, 1.8, h + .5, h + 1.5, 0x8f8d8c);
  } else if (b.top == 2) {
    block3(cx, cz - d * .2, 0, 3.2, 2.6, h + .5, h + 2.9, lit(b.c, .9));
    if (b.h > 30) block3(cx, cz, 0, .3, .3, h + 2.9, h + 11, 0xc8c4c0);
  } else {
    plain(0x6f9a48);
    flat3(b.x0 + 1.4, b.z0 + 1.4, cx, cz, h + .56);
  }
}
void miniWorld(num night) {
  for (int k = 0; k < len(skids); k++) {
    const Skid &s = skids[k];
    if (!shown(s.x0, s.z0, 2, 0)) continue;
    const num dx = s.x1 - s.x0, dz = s.z1 - s.z0, L = fmax(1e-4, hypot(dx, dz)), nx = -dz / L * .13, nz = dx / L * .13;
    plain(0x17141b, s.a * fmin(1, k / 60.0));
    face(s.x0 + nx, .02, s.z0 + nz, s.x1 + nx, .02, s.z1 + nz, s.x1 - nx, .02, s.z1 - nz, s.x0 - nx, .02, s.z0 - nz);
  }
  miniShadows(night);
  const num hx = -camD.x, hz = -camD.z, hl = hypot(hx, hz), ux = hx / hl, uz = hz / hl, slope = -camD.y / hl;
  for (int j = 0; j < NZ; j++)
    for (int i = 0; i < NX; i++) {
      if (!shown((i + .5) * PX, (j + .5) * PZ, 46, 80)) continue;
      for (int k = bldAt[j * NX + i]; k < bldAt[j * NX + i + 1]; k++) {
        Bld &b = blds[k];
        // is it between the camera and the hero?
        num t0 = 0, t1 = b.h / slope;
        const num g = 1.6, ax = (b.x0 - g - M.x) / ux, bx = (b.x1 + g - M.x) / ux, az = (b.z0 - g - M.z) / uz, bz = (b.z1 + g - M.z) / uz;
        t0 = fmax(t0, fmax(fmin(ax, bx), fmin(az, bz)));
        t1 = fmin(t1, fmin(fmax(ax, bx), fmax(az, bz)));
        b.cut = damp(b.cut, t0 < t1 ? 1 : 0, 9, dtNow);
        if (b.cut < .01) b.cut = 0;
        if (b.cut > .99) b.cut = 1;
        drawBld(b, night);
      }
    }
  for (const Tree &t : trees) {
    if (!shown(t.x, t.z, 4, 6)) continue;
    block3(t.x, t.z, 0, .34, .34, .16, 2.3, 0x6a4a34);
    ball3(v3(t.x, 2.6 + t.r * .7, t.z), t.r, t.c, 8, .92);
    ball3(v3(t.x + t.r * .45, 3.2 + t.r, t.z - t.r * .2), t.r * .66, lit(t.c, 1.1), 6);
  }
  for (const Pt &h : hydrants)
    if (shown(h.x, h.z, 2, 1)) {
      block3(h.x, h.z, 0, .32, .32, .16, .84, 0xd8301e);
      block3(h.x, h.z, 0, .2, .62, .5, .66, 0xe8c020);
      block3(h.x, h.z, 0, .24, .24, .84, .98, 0xe8c020);
    }
  for (int i = 0; i <= NX; i++)
    for (int j = 0; j <= NZ; j++)
      for (int s = 0; s < 2; s++) {  // signals and lamps at two corners
        const num q = s ? 1 : -1, x = i * PX + 8.2 * q, z = j * PZ + 8.2 * q;
        if (!shown(x, z, 4, 7) || x < ISLE_X0 || x > ISLE_X1 || z < ISLE_Z0 || z > ISLE_Z1) continue;
        block3(x, z, 0, .2, .2, .1, 6.4, 0x3d4a44);
        block3(x - q * 1.5, z, 0, 3.2, .16, 6.2, 6.4, 0x3d4a44);
        block3(x - q * 2.9, z, 0, .7, .4, 6.0, 6.22, night > .3 ? 0xfff0c0 : 0x8a8f8a);
        const int g = lightFor(i, j, s > 0);
        block3(x, z - q * .3, 0, .4, .4, 3.7, 4.9, 0xd8a818);
        block3(x, z - q * .3, 0, .46, .3, 3.76 + (2 - g) * .38, 4.08 + (2 - g) * .38, g == 2 ? 0x40e070 : g == 1 ? 0xffc030 : 0xff3a24);
      }
  for (const Car &c : cars) {
    if (!shown(c.x, c.z, 7, 4)) continue;
    drawCarAt(c.x, c.z, c.yaw, c.kind, c.st == CS_WRECK ? 0x2a2628 : c.hp < CARS[c.kind].hp * .4 ? lit(c.c, .75) : c.c, night, c.st == CS_COP);
  }
  for (const Ped &p : peds)
    if (p.st != 9 && shown(p.x, p.z, 2, 2)) drawPerson(p.x, p.y + .16, p.z, p.yaw, p.ph, p.st == 1 ? 5 : p.sp, p.c1, p.c2, p.skin, p.st == 2);
  if (!M.inCar) drawPerson(M.x, .1, M.z, M.yaw, M.ph, M.sp, 0xf7b51c, 0x2a3450, 0xc89878, false, 0xe8412c);
  for (const Cone3 &c : cones) coneAt(c.x, c.y, c.z, c.spin);
  // Who has work
  if (M.job < 0 && !M.race && M.done < JOB_N) {
    const int w = JOBS[M.done].who;
    drawPerson(jobX(M.done), .16, jobZ(M.done), PI * .3, M.t * .6, .3, WHO_C[w], 0x2a2c38, WHO_SKIN[w], false, w == 1 || w == 0 ? 0xf2b21a : -1);
  }
}
void ringAt(num x, num z, num r, int c, num t) {  // a mark on the ground with a light over it
  const int n = 26;
  for (int i = 0; i < n; i++) {
    const num a = TAU * i / n, b = TAU * (i + 1) / n, h = 4.5;
    kind(0, 0, 0, 0);
    tint(c, .55);
    tri3(x + cos(a) * r, .2, z + sin(a) * r, x + cos(b) * r, .2, z + sin(b) * r, x + cos(b) * r, h, z + sin(b) * r, 1, 0, 1, 0, 0, 0);
    tri3(x + cos(a) * r, .2, z + sin(a) * r, x + cos(b) * r, h, z + sin(b) * r, x + cos(a) * r, h, z + sin(a) * r, 1, 0, 0, 0, 0, 0);
  }
  const num y = 6.4 + sin(t * 4) * .4;
  block3(x, z, t * 2, 1.3, 1.3, y, y + 1.6, c, 1, 1);
  block3(x, z, t * 2, .02, .02, y - 1.3, y, c, 65, 65);
}
num mapU(num x) { return 590 + (x - ISLE_X0) / (ISLE_X1 - ISLE_X0) * 114; }
num mapV(num z) { return 58 + (z - ISLE_Z0) / (ISLE_Z1 - ISLE_Z0) * 74; }
void miniHud() {
  // where: a small map
  rr(582, 50, 130, 90, 12, 0x100e16, .78);
  for (int j = 0; j < NZ; j++)
    for (int i = 0; i < NX; i++) {
      const int k = planAt(i, j);
      rr(mapU(i * PX + 8), mapV(j * PZ + 8), 48 * .19, 36 * .19, 1.5, k == BK_PARKLAND ? 0x5d8a44 : k == BK_SPRAY ? 0x35c9c2 : k == BK_CLINIC ? 0xf6f1e6 : k == BK_COPS ? 0x3f7dff : k == BK_LOT ? 0xe8781c : 0x5a5664);
    }
  for (const Pt &g : gates) disc(mapU(g.x), mapV(g.z), 3, PINE);
  if (M.job < 0 && !M.race && M.done < JOB_N) disc(mapU(jobX(M.done)), mapV(jobZ(M.done)), 3.6, WHO_C[JOBS[M.done].who]);
  if (M.special >= 0) {
    const int k = carById(M.special);
    if (k >= 0) disc(mapU(cars[k].x), mapV(cars[k].z), 3.6, ROSE);
  }
  if (M.job == 1 && M.stage == 1) disc(mapU(jobX(1)), mapV(jobZ(1)), 3.6, PINE);
  for (const Car &c : cars)
    if (c.st == CS_COP) disc(mapU(c.x), mapV(c.z), 2.6, fmod(M.t * 3, 1) < .5 ? 0xff4030 : 0x5090ff);
  const num mx = mapU(M.x), my = mapV(M.z);
  tri(mx + cos(M.yaw) * 6, my + sin(M.yaw) * 6, mx + cos(M.yaw + 2.5) * 5, my + sin(M.yaw + 2.5) * 5, mx + cos(M.yaw - 2.5) * 5, my + sin(M.yaw - 2.5) * 5, WHITE);
  edge(582, 50, 130, 90, 12, 1, WHITE, .2);
  // money, health, trouble
  txt("$" + str(M.cash), 22, 70, 30, 14, BLACK, -1, .5, 0, 3);
  txt("$" + str(M.cash), 22, 68, 30, 14, 0x8fe08a);
  rr(22, 90, 130, 9, 4.5, BLACK, .5);
  rr(22, 90, fmax(6, 130 * sat(M.hp / 100)), 9, 4.5, M.hp > 35 ? ROSE : STOP);
  for (int i = 0; i < 5; i++) {  // cones, not stars
    const num x = 34 + i * 25, on = sat(M.heat - i);
    const bool lit_ = on > 0 && (M.seen < 5 || fmod(M.t * 3, 1) < .5);
    tri(x, 107, x - 9, 128, x + 9, 128, lit_ ? 0xff7a20 : BLACK, lit_ ? 1 : .35);
    ln(x - 10, 129, x + 10, 129, 3.4, lit_ ? 0xff7a20 : BLACK, lit_ ? 1 : .35);
    if (lit_) ln(x - 4.6, 119, x + 4.6, 119, 3, PAPER);
  }
  if (!M.inCar) {
    tri(166, 109, 159, 126, 173, 126, 0xff7a20);
    ln(158, 127, 174, 127, 3, 0xff7a20);
    txt("\204" + str(M.cones), 198, 118, 16, 12, 0xffb070, 0);
  } else {
    const num v = M.sp * 2.8;
    txt(str(int(v)), 190, 68, 26, 13, PAPER, 1);
    txt("mph", 195, 71, 13, 11, MUTE);
    rr(162, 90, 60, 9, 4.5, BLACK, .5);
    const Car &c = cars[M.car];
    rr(162, 90, fmax(5, 60 * sat(c.hp / CARS[c.kind].hp)), 9, 4.5, 0x7fb8ff);
  }
  // the job
  if (M.job >= 0 || M.race) {
    const Str g = M.race ? "Strip race: " + str(len(gates)) + " gates left" : M.job == 1 && M.stage == 1 ? (M.heat >= 1 ? Str("Lose the police") : Str("Take the cab to Murray")) : JOBS[M.job].goal;
    const num w = tw(g, 16) + 34;
    rr(360 - w * .5, 50, w, 32, 16, 0x100e16, .80);
    txt(g, 360, 66, 16, 11.5, PINE, 0);
    if (M.race || JOBS[M.job].time > 0) txt(M.race ? fix(M.jobT, 1) : str(int(ceil(M.jobT))), 360, 106, 34, 13, !M.race && M.jobT < 10 ? 0xff6a4a : PAPER, 0);
    if (M.job == 4) {
      rr(280, 128, 160, 8, 4, BLACK, .5);
      rr(280, 128, fmax(6, 160 * sat(M.score / 2600)), 8, 4, PINE);
    }
    if (M.job == 3 && M.special >= 0) {
      const int k = carById(M.special);
      if (k >= 0) txt("Mother's mood " + str(int(sat((cars[k].hp / CARS[2].hp - .55) / .45) * 100)) + "%", 360, 136, 15, 11, PAPER, 0);
    }
  } else if (M.done < JOB_N && M.t < 25 && M.bigT <= 0) {
    rr(196, 50, 328, 32, 16, 0x100e16, .72);
    txt("Follow the arrow to " + WHO[JOBS[M.done].who], 360, 66, 16, 11, PAPER, 0);
  }
  if (M.busted > .2) {
    rr(260, 380, 200, 40, 20, STOP, .85);
    txt("HANDS UP", 360, 400, 20, 14, WHITE, 0);
    arc(360, 460, 20, 5, -PI * .5, -PI * .5 + TAU * sat(M.busted / 2.1), WHITE);
  }
  if (M.bigT > 0) {
    const num a = fmin(1, fmin(M.bigT * 2, (3.2 - M.bigT) * 5)), k = 1 + .25 * (1 - easeOut((3.2 - M.bigT) * 4));
    txt(M.big, 360, 246, 58 * k, 15, BLACK, 0, .55 * a, .01, 12);
    txt(M.big, 360, 242, 58 * k, 15, PINE, 0, a, .01);
    txt(M.big2, 360, 292, 22, 12, BLACK, 0, .6 * a, 0, 5);
    txt(M.big2, 360, 291, 22, 12, PAPER, 0, a);
  }
  if (M.msgT > 0) {
    const num a = fmin(1, M.msgT * 2);
    txt(M.msg, 360, 170, 19, 12, BLACK, 0, .7 * a, 0, 5);
    txt(M.msg, 360, 169, 19, 12, PAPER, 0, a);
  }
  if (len(lines)) {
    const Line &l = lines[0];
    const num y = 598 - (M.inCar ? 0 : 0);
    rr(150, y, 420, 88, 18, 0x100e16, .86);
    edge(150, y, 420, 88, 18, 1.2, WHO_C[l.who], .8);
    disc(196, y + 44, 30, WHO_C[l.who]);
    disc(196, y + 40, 16, WHO_SKIN[l.who]);
    rr(181, y + 56, 30, 17, 9, lit(WHO_C[l.who], .7));
    if (l.who < 2) rr(179, y + 22, 34, 10, 5, 0xf2b21a);
    else if (l.who != W_LOTT) rr(180, y + 23, 32, 11, 6, l.who == 3 ? 0xc8482a : l.who == 4 ? 0x3a2c24 : 0x1a1210);
    disc(190, y + 41, 2, INK);
    disc(202, y + 41, 2, INK);
    txt(WHO[l.who], 238, y + 18, 14, 14, WHO_C[l.who]);
    para(l.s, 238, y + 28, 15.5, 10, PAPER, 318, 19);
    if (tap(150, y, 420, 88)) M.lineT = 0;
  }
}
void miniTouch() {
  const num cx = 98, cy = 716, R = 62;
  num kx = 0, ky = 0;
  if (held(0, 560, 230, 260)) {
    kx = clamp((P.x - cx) / R, -1.2, 1.2);
    ky = clamp((P.y - cy) / R, -1.2, 1.2);
    const num m = hypot(kx, ky);
    if (m > 1) {
      kx /= m;
      ky /= m;
    }
    S.grab = 1;
  }
  M.stickX = kx;
  M.stickY = ky;
  ring(cx, cy, R, 3, WHITE, .28);
  disc(cx, cy, R, BLACK, .16);
  disc(cx + kx * R * .7, cy + ky * R * .7, 28, WHITE, held(0, 560, 230, 260) ? .55 : .32);
  const Str a = M.inCar ? "SLIDE" : "THROW", b = M.inCar ? "OUT" : "CAR", c = M.inCar ? "HORN" : "RUN";
  const bool ha = held(576, 660, 124, 124), any = M.inCar || nearCar(4.6) >= 0;
  disc(640, 724, 54, ha ? PINE : BLACK, ha ? .85 : .34);
  ring(640, 724, 54, 3, WHITE, .4);
  txt(a, 640, 724, 17, 14, ha ? INK : PAPER, 0);
  disc(530, 760, 36, BLACK, .34);
  ring(530, 760, 36, 3, any ? PINE : WHITE, any ? 1 : .22);
  txt(b, 530, 760, 14, 14, any ? PINE : PAPER, 0, any ? 1 : .5);
  disc(668, 622, 32, BLACK, .34);
  ring(668, 622, 32, 3, WHITE, .3);
  txt(c, 668, 622, 13, 13, PAPER, 0);
  if (M.inCar) {
    if (ha != M.touch) keyOn[KEY_A] = ha;
    M.touch = ha;
  } else {
    if (M.touch) {
      keyOn[KEY_A] = false;
      M.touch = false;
    }
    if (struck(576, 660, 124, 124)) throwCone();
  }
  if (struck(490, 720, 80, 80)) M.enterT = 1;
  if (struck(632, 586, 76, 74) && M.inCar) blip(BL_HORN);
}
void miniDraw() {
  if (!M.made) miniMake();
  const num night = nightNow(), dusk = exp(-pow((M.day - .76) / .05, 2)) + exp(-pow((M.day - .24) / .05, 2));
  rr(0, 0, 720, 840, 0, 0x17405e);
  clip(0, 0, 720, 840);
  camFlat = true;
  camF = M.zoom;
  camCX = 360 + sin(M.t * 61) * M.shake * 7;
  camCY = 420 + cos(M.t * 53) * M.shake * 7;
  camFar = 1024;  // the far corners of the sea have to fit, or its depth would tilt
  look(v3(M.camX + 100, 118, M.camZ + 100), v3(M.camX, 0, M.camZ), v3(0, 1, 0));
  depthMode(true, true);
  miniGround(night);
  miniWorld(night);
  for (const Puff &p : puffs)
    if (p.kind == 1) block3(p.x, p.z, p.t * 9, p.r, p.r, p.y, p.y + p.r, p.c);
  if (M.job < 0 && !M.race && M.done < JOB_N) ringAt(jobX(M.done), jobZ(M.done), 2.6, WHO_C[JOBS[M.done].who], M.t);
  for (int i = 0; i < len(gates); i++)
    if (i == 0 || M.job == 2) ringAt(gates[i].x, gates[i].z, M.race || M.job == 3 ? 7 : 4, PINE, M.t);
  if (M.job == 1 && M.stage == 1) ringAt(jobX(1), jobZ(1), 6, PINE, M.t);
  if (M.special >= 0) {
    const int k = carById(M.special);
    if (k >= 0 && !(M.inCar && M.car == k)) ringAt(cars[k].x, cars[k].z, 4, ROSE, M.t);
  }
  depthMode(false, false);
  // evening, then lights
  if (dusk > .02) grad(0, 0, 720, 840, 0, 0xff7a3a, 0x7a2f8f, .20 * sat(dusk));
  if (night > .01) rr(0, 0, 720, 840, 0, 0x0a0f38, .50 * night);
  for (const Puff &p : puffs) {
    if (p.kind == 1) continue;
    toScreen(p.x, p.y, p.z);
    const num k = p.t / p.life, r = p.r * camF * (1 + k * 1.8);
    glow((sX - tX) / tS, (sY - tY) / tS, r * 1.5, p.kind == 2 ? mix(0xfff0a0, p.c, k * 2) : p.c, (p.kind == 2 ? .95 : .55) * (1 - k), p.kind == 2 ? 1.2 : 1);
  }
  if (night > .05) {
    for (int i = 0; i <= NX; i++)
      for (int j = 0; j <= NZ; j++)
        for (int s = 0; s < 2; s++) {
          const num q = s ? 1 : -1, x = i * PX + 8.2 * q - q * 2.9, z = j * PZ + 8.2 * q;
          if (!shown(x, z, 12, 7)) continue;
          toScreen(x, .2, z);
          glow((sX - tX) / tS, (sY - tY) / tS, 7.5 * camF, 0xffd08a, .42 * night, 1.6);
          toScreen(x, 6.1, z);
          glow((sX - tX) / tS, (sY - tY) / tS, 1.6 * camF, 0xfff2cc, .9 * night, 1.4);
        }
    for (const Car &c : cars) {
      if (c.st == CS_WRECK || c.st == CS_PARKED || !shown(c.x, c.z, 14, 3)) continue;
      const num ch = cos(c.yaw), sh = sin(c.yaw), l = CARS[c.kind].l * .5;
      for (int k = 0; k < 3; k++) {
        toScreen(c.x + ch * (l + 2 + k * 3), .1, c.z + sh * (l + 2 + k * 3));
        glow((sX - tX) / tS, (sY - tY) / tS, (1.8 + k * .8) * camF, 0xfff0c8, (.44 - k * .11) * night, 1.5);
      }
      toScreen(c.x - ch * l, .7, c.z - sh * l);
      glow((sX - tX) / tS, (sY - tY) / tS, 1.5 * camF, 0xff3020, .6 * night, 1.6);
    }
  }
  for (const Car &c : cars)
    if (c.st == CS_COP && shown(c.x, c.z, 10, 3)) {
      const bool f = fmod(M.t * 5, 1) < .5;
      toScreen(c.x, 1.6, c.z);
      glow((sX - tX) / tS, (sY - tY) / tS, 5 * camF, f ? 0xff3020 : 0x4080ff, .35 + .3 * night, 1.6);
    }
  // an arrow at the hero's feet, towards the work
  num gx = 0, gz = 0;
  bool go = false;
  if (len(gates)) {
    num best = 1e9;
    for (int i = 0; i < len(gates); i++) {
      const num d = hypot(gates[i].x - M.x, gates[i].z - M.z);
      if ((i == 0 || M.job == 2) && d < best) {
        best = d;
        gx = gates[i].x;
        gz = gates[i].z;
        go = true;
      }
    }
  } else if (M.special >= 0 && !(M.inCar && cars[M.car].id == M.special)) {
    const int k = carById(M.special);
    if (k >= 0) {
      gx = cars[k].x;
      gz = cars[k].z;
      go = true;
    }
  } else if (M.job == 1 || (M.job < 0 && M.done < JOB_N)) {
    const int n = M.job == 1 ? 1 : M.done;
    gx = jobX(n);
    gz = jobZ(n);
    go = true;
  }
  if (go && hypot(gx - M.x, gz - M.z) > 9) {
    const num a = atan2(gz - M.z, gx - M.x), r = M.inCar ? 5.2 : 2.6, k = M.inCar ? 1.3 : .8;
    num px[3], py[3];
    for (int i = 0; i < 3; i++) {
      const num q = a + (i == 0 ? 0 : i == 1 ? 2.5 : -2.5);
      toScreen(M.x + cos(a) * r + cos(q) * k, .3, M.z + sin(a) * r + sin(q) * k);
      px[i] = (sX - tX) / tS;
      py[i] = (sY - tY) / tS;
    }
    for (int i = 0; i < 3; i++) ln(px[i], py[i], px[(i + 1) % 3], py[(i + 1) % 3], 5, INK, .7);
    tri(px[0], py[0], px[1], py[1], px[2], py[2], PINE);
    for (int i = 0; i < 3; i++) ln(px[i], py[i], px[(i + 1) % 3], py[(i + 1) % 3], 2, PINE);
  }
  if (M.hurtT > .3) edge(0, 0, 720, 840, 0, 26, STOP, (M.hurtT - .3) * .9);
  if (M.fade > 0) rr(0, 0, 720, 840, 0, BLACK, M.fade);
  grad(0, 0, 720, 150, 0, BLACK, BLACK, .10);
  miniHud();
  miniTouch();
}
bool miniGive(Item &it) {
  num sum = 0;
  for (int i = 0; i < 16; i++) {
    it.loop[i] = M.rec[i];
    sum += M.rec[i];
  }
  it.kind = IT_RUN;
  it.tint = 0xff7a4a;
  it.a = M.cash;
  it.name = M.sp > 0 && M.inCar ? CARS[cars[M.car].kind].name + " run" : Str("Last 20 seconds");
  return sum > 1.2;
}
Str miniTake(const Item &it) {
  if (!M.made) miniMake();
  if (M.job >= 0) return "Finish the job first";
  gates.clear();
  int i = int(clamp(floor(M.x / PX + .5), 0, NX)), j = int(clamp(floor(M.z / PZ + .5), 0, NZ)), d = 0;
  for (int k = 0; k < 8; k++) {
    const num v = (it.loop[k * 2] + it.loop[k * 2 + 1]) * .5;
    d = (d + (v > .62 ? 1 : v < .34 ? 3 : 0)) % 4;
    const int n = v > .5 ? 2 : 1;
    for (int q = 0; q < 4; q++) {  // the first way that stays on the island
      const int e = (d + q) % 4;
      if (nodeOk(i + int(DXS[e]) * n, j + int(DZS[e]) * n)) {
        d = e;
        break;
      }
    }
    i = int(clamp(i + DXS[d] * n, 0, NX));
    j = int(clamp(j + DZS[d] * n, 0, NZ));
    addGate(i, j, 0, 0);
  }
  M.race = 1;
  M.jobT = 0;
  miniBig("STRIP RACE", "drawn by " + it.name);
  return "A race from " + it.name;
}
// ============================================================================
//  SNAKE CUBED: a garden on all six sides of a cube. Walk off an edge and you
//  are on the next side, and the world turns with you. Steering follows the
//  picture: up is up, wherever you are.
// ============================================================================
const int SN = 9;  // cells along an edge
struct Hedge {
  V3 p, n;
  num h = .6;
  int c = 0;
};
struct Slither {
  int state = 0, score = 0, best = 0, grow = 0, combo = 0, eaten = 0, steps = 0;  // 0 waiting 1 going 2 over
  num prog = 0, t = 0, since = 9, goldT = 0, deadT = 0, pop = 0, lastEat = 0;
  V3 dir, next, cn, cu, food, foodN, gold, goldN;
  bool made = false, tilt = false;
  num rec[16] = {};
  Str hedgeFrom;
};
Slither N;
Vec<V3> body, bodyN;  // head first
Vec<V3> crumbs, crumbV;
Vec<Hedge> hedges;
const int SIDE_A[] = {0x8fd05c, 0xe9c878, 0xc8674a, 0x9fdcec, 0xe58fb0, 0xb98a5c}, SIDE_B[] = {0x7cc04c, 0xdcb966, 0xb5583e, 0x8accdf, 0xd67c9f, 0xa8794c}, SIDE_E[] = {0x3f7f34, 0xa8823a, 0x7c3324, 0x4d97ad, 0x94426a, 0x6e4a2c};

int sideOf(const V3 &n) { return n.y > .5 ? 0 : n.x > .5 ? 1 : n.z > .5 ? 2 : n.x < -.5 ? 3 : n.z < -.5 ? 4 : 5; }
V3 sideN(int s) { return s == 0 ? v3(0, 1, 0) : s == 1 ? v3(1, 0, 0) : s == 2 ? v3(0, 0, 1) : s == 3 ? v3(-1, 0, 0) : s == 4 ? v3(0, 0, -1) : v3(0, -1, 0); }
V3 sideU(int s) { return s == 0 || s == 2 || s == 5 || s == 4 ? v3(1, 0, 0) : v3(0, 0, 1); }
V3 cellAt(int s, int i, int j) {
  const V3 n = sideN(s), u = sideU(s), v = cross(n, u);
  const num o = (SN - 1) * .5;
  return mad(mad(mul(n, SN * .5), u, i - o), v, j - o);
}
bool same3(const V3 &a, const V3 &b) { return fabs(a.x - b.x) + fabs(a.y - b.y) + fabs(a.z - b.z) < .2; }
bool freeCell(const V3 &p) {
  for (const V3 &b : body)
    if (same3(b, p)) return false;
  for (const Hedge &h : hedges)
    if (same3(h.p, p)) return false;
  return !same3(N.food, p) && !(N.goldT > 0 && same3(N.gold, p));
}
void placeFood(bool gold) {
  for (int k = 0; k < 400; k++) {
    const int here = sideOf(bodyN[0]);
    int s = int(rnd() * 6);
    if (N.eaten < 3 && !gold) s = here;
    const V3 p = cellAt(s, int(rnd() * SN), int(rnd() * SN));
    if (!freeCell(p) || (s == here && hypot(hypot(p.x - body[0].x, p.y - body[0].y), p.z - body[0].z) < 2.5)) continue;
    if (gold) {
      N.gold = p;
      N.goldN = sideN(s);
      N.goldT = 11;
    } else {
      N.food = p;
      N.foodN = sideN(s);
    }
    return;
  }
}
void snakeReset() {
  body.clear();
  bodyN.clear();
  crumbs.clear();
  crumbV.clear();
  for (int i = 0; i < 4; i++) {
    body.push_back(cellAt(2, 4, 4 - i));
    bodyN.push_back(sideN(2));
  }
  N.dir = less(body[0], body[1]);
  N.next = cp(N.dir);
  N.cn = sideN(2);
  N.cu = cp(N.dir);
  N.prog = 0;
  N.score = N.grow = N.combo = N.eaten = N.steps = 0;
  N.goldT = 0;
  N.since = 9;
  N.state = 0;
  N.food = v3(0, 0, 0);
  if (!len(hedges))
    for (int s = 0; s < 6; s++)
      for (int k = 0; k < 2; k++) {
        Hedge h;
        h.p = cellAt(s, k ? 2 : 6, k ? 6 : 2);
        h.n = sideN(s);
        h.h = .7;
        h.c = 0x2f7d3a;
        hedges.push_back(h);
      }
  placeFood(false);
  N.made = true;
}
bool wayBlocked(const V3 &p) {
  for (int i = 0; i < len(body) - 1; i++)
    if (same3(body[i], p)) return true;
  for (const Hedge &h : hedges)
    if (same3(h.p, p)) return true;
  return false;
}
void steer(num kx, num ky) {  // picture directions, y down: the tangent that points most that way
  const V3 n = bodyN[0];
  num best = .2;
  V3 pick = cp(N.next);
  for (int s = 0; s < 6; s++) {
    const V3 d = sideN(s);
    if (fabs(dot(d, n)) > .5) continue;
    const num a = dot(d, camR) * kx - dot(d, camU) * ky;
    if (a > best) {
      best = a;
      pick = d;
    }
  }
  if (dot(pick, N.dir) > -.5) N.next = pick;
  if (N.state == 0) {
    N.state = 1;
    N.t = 0;
  }
}
void snakeDie() {
  N.state = 2;
  N.deadT = 0;
  N.best = imax(N.best, N.score);
  blip(BL_DEAD);
  for (int i = 0; i < len(body); i++) {
    crumbs.push_back(mad(body[i], bodyN[i], .4));
    crumbV.push_back(mad(v3((rnd() - .5) * 4, (rnd() - .5) * 4, (rnd() - .5) * 4), bodyN[i], 3 + rnd() * 3));
  }
}
void snakeStep() {
  V3 n = bodyN[0];
  if (dot(N.next, n) < .1) N.dir = cp(N.next);
  V3 p = add(body[0], N.dir);
  if (fabs(dot(p, N.dir)) > SN * .5) {  // over the edge
    const V3 h = cp(N.dir);
    p = mad(mad(body[0], h, .5), n, -.5);
    const V3 back = mul(n, -1);
    if (dot(N.cu, h) > .5) N.cu = cp(back);
    else if (dot(N.cu, h) < -.5) N.cu = cp(n);
    N.dir = back;
    N.next = cp(back);
    n = h;
  }
  N.steps++;
  if (wayBlocked(p)) {
    snakeDie();
    return;
  }
  front(body, p);
  front(bodyN, n);
  if (same3(p, N.food)) {
    N.combo = N.since < 6 ? imin(9, N.combo + 1) : 1;
    N.score += N.combo;
    N.grow += 2;
    N.eaten++;
    N.pop = 1;
    for (int i = 0; i < 15; i++) N.rec[i] = N.rec[i + 1];
    N.rec[15] = clamp(1.15 - N.since / 14, .1, 1);
    N.since = 0;
    blip(BL_EAT);
    placeFood(false);
    if (N.eaten % 5 == 0) placeFood(true);
  }
  if (N.goldT > 0 && same3(p, N.gold)) {
    N.score += 10;
    N.grow += 1;
    N.goldT = 0;
    N.pop = 1;
    blip(BL_BITE);
    say("A whole one: +10");
  }
  if (N.grow > 0) N.grow--;
  else {
    body.pop_back();
    bodyN.pop_back();
  }
  N.best = imax(N.best, N.score);
}
void snakeTick(num dt) {
  if (!N.made) snakeReset();
  N.t += dt;
  N.pop = damp(N.pop, 0, 5, dt);
  if (hasKey(KEY_LEFT)) steer(-1, 0);
  if (hasKey(KEY_RIGHT)) steer(1, 0);
  if (hasKey(KEY_UP)) steer(0, -1);
  if (hasKey(KEY_DOWN)) steer(0, 1);
  if (N.state == 2) {
    N.deadT += dt;
    for (int i = 0; i < len(crumbs); i++) {
      crumbV[i] = mad(crumbV[i], crumbs[i], -1.4 * dt);
      crumbs[i] = mad(crumbs[i], crumbV[i], dt);
    }
    if (N.deadT > .6 && (hasKey(KEY_A) || hasKey(KEY_ENTER))) snakeReset();
    return;
  }
  if (N.state != 1) return;
  N.since += dt;
  if (N.goldT > 0) N.goldT -= dt;
  N.prog += dt * (3.7 + fmin(4.6, len(body) * .075)) * (keyOn[KEY_B] ? 1.6 : 1);
  while (N.prog >= 1 && N.state == 1) {
    N.prog -= 1;
    snakeStep();
  }
}
// ---- drawing ---------------------------------------------------------------
V3 sunS, CN, CU;  // the light, and the smoothed frame of the camera
num lamp(const V3 &n) { return .46 + .60 * fmax(0, dot(n, sunS)); }
// Something turned on a lathe: rings of radius r[k] at height h[k] along ax, checked in two colours.
void lathe(const V3 &o, const V3 &ax, const Vec<num> &h, const Vec<num> &r, int c0, int c1, int n = 8, num spin = 0) {
  const V3 u = unit(cross(ax, fabs(ax.y) > .8 ? v3(1, 0, 0) : v3(0, 1, 0))), v = cross(ax, u);
  kind(0, 0, 0, 0);
  for (int k = 0; k + 1 < len(h); k++)
    for (int i = 0; i < n; i++) {
      const num a = TAU * i / n + spin, b = TAU * (i + 1) / n + spin, m = (a + b) * .5, dh = h[k + 1] - h[k], dr = r[k] - r[k + 1], q = 1 / fmax(1e-6, hypot(dh, dr));
      const V3 nn = add(mul(add(mul(u, cos(m)), mul(v, sin(m))), dh * q), mul(ax, dr * q));
      tint(lit((i + k) & 1 ? c1 : c0, lamp(nn)), 1);
      const V3 p0 = mad(mad(mad(o, ax, h[k]), u, cos(a) * r[k]), v, sin(a) * r[k]), p1 = mad(mad(mad(o, ax, h[k]), u, cos(b) * r[k]), v, sin(b) * r[k]);
      const V3 p2 = mad(mad(mad(o, ax, h[k + 1]), u, cos(b) * r[k + 1]), v, sin(b) * r[k + 1]), p3 = mad(mad(mad(o, ax, h[k + 1]), u, cos(a) * r[k + 1]), v, sin(a) * r[k + 1]);
      face(p0.x, p0.y, p0.z, p1.x, p1.y, p1.z, p2.x, p2.y, p2.z, p3.x, p3.y, p3.z);
    }
}
void orb(const V3 &p, num r, int c, int n = 8) {
  const Vec<num> h = {-r, -r * .7, 0, r * .7, r}, q = {0, r * .71, r, r * .71, 0};
  lathe(p, v3(0, 1, 0), h, q, c, c, n);
}
void pine3(const V3 &p, const V3 &n, num s, num spin, bool gold) {
  const Vec<num> h = {0, .10 * s, .34 * s, .58 * s, .72 * s}, r = {.12 * s, .25 * s, .31 * s, .24 * s, .10 * s};
  lathe(p, n, h, r, gold ? 0xffe25a : 0xf7a51c, gold ? 0xffc21c : 0xd97a14, 10, spin);
  for (int k = 0; k < 2; k++) {
    const Vec<num> g = {.66 * s + k * .10 * s, .86 * s + k * .12 * s, 1.0 * s + k * .22 * s}, q = {.08 * s, .17 * s - k * .07 * s, 0};
    lathe(p, n, g, q, 0x4fb04a, 0x2f8038, 6, spin + k);
  }
}
V3 pathAt(int i, num f) {  // from cell i+1 (f 0) to cell i (f 1), round the corner if there is one
  const V3 a = body[i + 1], b = body[i], na = bodyN[i + 1], nb = bodyN[i];
  const num lift = .36;
  if (dot(na, nb) > .5) return mad(mix3(a, b, f), na, lift);
  const V3 e = add(mad(a, nb, .5), mul(unit(add(na, nb)), lift * 1.1));  // on the edge itself
  return f < .5 ? mix3(mad(a, na, lift), e, f * 2) : mix3(e, mad(b, nb, lift), f * 2 - 1);
}
V3 upAt(int i, num f) { return unit(mix3(bodyN[i + 1], bodyN[i], ease(f))); }
void snakeTube() {
  const int n = len(body), SEG = 4, RINGS = 9;
  const num p = N.state == 1 ? N.prog : 0;
  Vec<V3> c, u;
  // the head runs from cell 1 to cell 0 while the step is under way
  for (int i = 0; i < n - 1; i++)
    for (int k = SEG; k > 0; k--) {
      const num f = k / num(SEG);
      if (i == 0 && f > fmax(p, .001)) continue;
      if (i == n - 2 && f <= p && n > 2) continue;
      c.push_back(pathAt(i, f));
      u.push_back(upAt(i, f));
    }
  front(c, pathAt(0, p));
  front(u, upAt(0, p));
  const int m = len(c);
  if (m < 2) return;
  Vec<V3> ring;
  Vec<V3> norm_;
  for (int i = 0; i < m; i++) {
    const V3 t = unit(less(c[imax(0, i - 1)], c[imin(m - 1, i + 1)])), s = unit(cross(t, u[i])), v = cross(s, t);
    const num tail = (m - 1 - i) / num(SEG), r = .33 * fmin(1, .16 + tail * .42) * (1 + .22 * N.pop * exp(-pow((i / num(SEG) - (1 - N.pop) * 6), 2)));
    for (int k = 0; k < RINGS; k++) {
      const num a = TAU * k / (RINGS - 1);
      const V3 d = add(mul(s, cos(a)), mul(v, sin(a)));
      ring.push_back(mad(c[i], d, r));
      norm_.push_back(d);
    }
  }
  // soft shadow under it
  for (int i = 0; i < m; i += 2) {
    const V3 g = mad(c[i], u[i], -.335), a = unit(cross(u[i], fabs(u[i].y) > .8 ? v3(1, 0, 0) : v3(0, 1, 0))), b = cross(u[i], a);
    kind(0, 0, 0, 0);
    tint(0x101008, .34);
    for (int k = 0; k < 8; k++) {
      const num a0 = TAU * k / 8, a1 = TAU * (k + 1) / 8, r = .52;
      const V3 p0 = mad(mad(g, a, cos(a0) * r), b, sin(a0) * r), p1 = mad(mad(g, a, cos(a1) * r), b, sin(a1) * r);
      tri3(g.x, g.y, g.z, p0.x, p0.y, p0.z, p1.x, p1.y, p1.z, 1, 0, 0, 0, 0, 0);
    }
  }
  kind(0, 0, 0, 0);
  for (int i = 0; i + 1 < m; i++)
    for (int k = 0; k + 1 < RINGS; k++) {
      const int q[] = {i * RINGS + k, i * RINGS + k + 1, (i + 1) * RINGS + k + 1, i * RINGS + k, (i + 1) * RINGS + k + 1, (i + 1) * RINGS + k};
      const bool band = (idiv(i, 3) & 1) == 0, belly = k > 3 && k < 8;
      const int col = belly ? 0xffe9b0 : band ? 0xff7a2f : 0xffc23c;
      for (int j = 0; j < 6; j++) {
        const V3 w = ring[q[j]], nn = norm_[q[j]];
        if (!toScreen(w.x, w.y, w.z)) continue;
        const num sp = pow(fmax(0, dot(nn, unit(less(sunS, camD)))), 22) * .55;
        tint(mix(lit(col, lamp(nn)), WHITE, sp), 1);
        vput(sX, sY, sZ, 1, 0);
      }
    }
  // the head
  const V3 h = c[0], up = u[0], fw = unit(less(c[0], c[1])), sd = cross(fw, up);
  const Vec<num> hh = {-.30, -.10, .16, .38, .50}, hr = {.30, .40, .40, .26, .02};
  lathe(h, fw, hh, hr, 0xff7a2f, 0xff7a2f, 12);
  for (int s = -1; s <= 1; s += 2) {
    const V3 e = mad(mad(mad(h, sd, .20 * s), up, .27), fw, .16);
    orb(e, .135, 0xffffff, 8);
    orb(mad(mad(e, fw, .075), up, .035), .085, 0x15131a, 6);
  }
  if (fmod(N.t, 1.3) < .35 && N.state == 1) {
    const V3 a = mad(h, fw, .46), b = mad(a, fw, .32);
    plain(0xe0244a);
    const V3 w = mul(sd, .035);
    face(a.x - w.x, a.y - w.y, a.z - w.z, a.x + w.x, a.y + w.y, a.z + w.z, b.x + w.x, b.y + w.y, b.z + w.z, b.x - w.x, b.y - w.y, b.z - w.z);
    for (int s = -1; s <= 1; s += 2) {
      const V3 q = mad(mad(b, fw, .13), sd, .10 * s);
      face(b.x - w.x, b.y - w.y, b.z - w.z, b.x + w.x, b.y + w.y, b.z + w.z, q.x + w.x, q.y + w.y, q.z + w.z, q.x - w.x, q.y - w.y, q.z - w.z);
    }
  }
}
void gardenCube() {
  const num half = SN * .5;
  for (int s = 0; s < 6; s++) {
    const V3 n = sideN(s), u = sideU(s), v = cross(n, u);
    if (dot(n, unit(less(camE, mul(n, half)))) < .01) continue;
    const num l = lamp(n);
    kind(0, 0, 0, 0);
    for (int i = 0; i < SN; i++)
      for (int j = 0; j < SN; j++) {
        const num a = i - half, b = j - half, k = .96 + .08 * hash(i + s * 31, j);
        const V3 o = mad(mad(mul(n, half), u, a), v, b);
        tint(lit((i + j) & 1 ? SIDE_A[s] : SIDE_B[s], l * k), 1);
        face(o.x, o.y, o.z, o.x + u.x, o.y + u.y, o.z + u.z, o.x + u.x + v.x, o.y + u.y + v.y, o.z + u.z + v.z, o.x + v.x, o.y + v.y, o.z + v.z);
        const num h = hash(i * 7 + s, j * 13 + 5);
        if (h > .60) {  // what grows, lies or cracks here
          const V3 q = mad(mad(o, u, .25 + .5 * hash(i, j, s)), v, .25 + .5 * hash(j, i, s));
          if (s == 0 || s == 4) {
            const Vec<num> hh = {0, .13, .16, .20}, r = {.02, .02, .09, .0};
            lathe(q, n, hh, r, h > .8 ? 0xffffff : s == 0 ? 0xffe04a : 0xfff0a0, h > .8 ? 0xffe9f2 : 0xffc02a, 5);
          } else if (h > .8) {
            const Vec<num> hh = {0, .06, .09}, r = {.10, .08, .0};
            lathe(q, n, hh, r, SIDE_E[s], SIDE_E[s], 5, h * 9);
          }
          kind(0, 0, 0, 0);
        }
      }
    // the rim
    tint(lit(SIDE_E[s], l), 1);
    for (int e = 0; e < 4; e++) {
      const V3 a = e % 2 ? v : u, b = e % 2 ? u : v;
      const num sgn = e < 2 ? 1 : -1, w = .10;
      const V3 o = mad(mad(mul(n, half + .012), b, sgn * half), a, -half), p = mad(o, a, SN), i0 = mad(o, b, -sgn * w), i1 = mad(p, b, -sgn * w);
      face(o.x, o.y, o.z, p.x, p.y, p.z, i1.x, i1.y, i1.z, i0.x, i0.y, i0.z);
    }
  }
}
void softSpot(const V3 &p, const V3 &n, num r, num a) {
  const V3 g = mad(p, n, .015), u = unit(cross(n, fabs(n.y) > .8 ? v3(1, 0, 0) : v3(0, 1, 0))), v = cross(n, u);
  kind(0, 0, 0, 0);
  tint(0x101008, a);
  for (int k = 0; k < 10; k++) {
    const num a0 = TAU * k / 10, a1 = TAU * (k + 1) / 10;
    const V3 p0 = mad(mad(g, u, cos(a0) * r), v, sin(a0) * r), p1 = mad(mad(g, u, cos(a1) * r), v, sin(a1) * r);
    tri3(g.x, g.y, g.z, p0.x, p0.y, p0.z, p1.x, p1.y, p1.z, 1, 0, 0, 0, 0, 0);
  }
}
void snakeDraw() {
  if (!N.made) snakeReset();
  // the camera keeps the side with the head in front and never loses its idea of up
  const num ke = 1 - exp(-5.5 * dtNow);
  if (N.state == 0 || dot(CN, CN) < .1) {
    CN = cp(N.cn);
    CU = cp(N.cu);
  }
  CN = unit(mix3(CN, bodyN[0], ke));
  CU = unit(mix3(CU, N.cu, ke));
  const V3 hp = pathAt(0, N.state == 1 ? N.prog : 0);
  const V3 R = unit(cross(mul(CN, -1), CU));
  const V3 dir = unit(add(mad(mad(CN, CU, -.52), R, .30), mul(hp, .085)));
  camFlat = false;
  camF = 1010 + 40 * N.pop;
  camCX = 360;
  camCY = 420;
  look(mul(dir, 21.5), mul(hp, .16), CU);
  sunS = unit(add(mad(mul(camU, .75), camR, -.55), mul(camD, -.75)));
  grad(0, 0, 720, 840, 0, 0xfbe9c8, 0xe59a72);
  glow(250, 240, 520, 0xffffff, .55, 1.4);
  for (int i = 0; i < 9; i++) {  // a greenhouse behind
    ln(80 * i + 40, 0, 360 + (80 * i - 320) * .55, 840, 2, WHITE, .16);
    ln(0, 100 * i + 20, 720, 100 * i + 20, 1.5, WHITE, .10);
  }
  glow(360, 560, 420, 0x5a2a20, .42, 1.3);
  depthMode(true, true);
  gardenCube();
  for (const Hedge &h : hedges) {
    if (dot(h.n, camD) > .55) continue;
    softSpot(h.p, h.n, .72, .30);
    const Vec<num> hh = {0, .10, h.h * .8, h.h, h.h * 1.04}, r = {.46, .50, .52, .38, 0};
    lathe(h.p, h.n, hh, r, h.c, lit(h.c, .86), 8, .39);
  }
  const num bob = .10 + .07 * sin(N.t * 3.4);
  softSpot(N.food, N.foodN, .42, .34);
  pine3(mad(N.food, N.foodN, bob), N.foodN, .92, N.t * 1.4, false);
  if (N.goldT > 0) {
    softSpot(N.gold, N.goldN, .6, .34);
    if (N.goldT > 3 || fmod(N.goldT * 4, 1) > .35) pine3(mad(N.gold, N.goldN, bob * 1.5), N.goldN, 1.35, -N.t * 2.4, true);
  }
  if (N.state < 2) snakeTube();
  else
    for (int i = 0; i < len(crumbs); i++) orb(crumbs[i], .30 * fmax(.05, 1 - N.deadT * .35), i % 3 ? 0xff7a2f : 0xffc23c, 7);
  depthMode(false, false);
  // where the food is when it is round the back
  if (N.state == 1 && dot(N.foodN, camD) > -.06) {
    const num a = dot(N.food, camR), b = -dot(N.food, camU), L = fmax(.01, hypot(a, b)), x = 360 + a / L * 292, y = 424 + b / L * 292;
    disc(x, y, 25, INK, .72);
    pineapple(x, y, 33);
    const num q = atan2(b, a);
    tri(x + cos(q) * 40, y + sin(q) * 40, x + cos(q + .45) * 29, y + sin(q + .45) * 29, x + cos(q - .45) * 29, y + sin(q - .45) * 29, INK, .72);
  }
  // numbers
  rr(20, 54, 150, 72, 20, INK, .74);
  txt(str(N.score), 38, 90, 42, 13, PINE);
  txt("BEST " + str(N.best), 154, 76, 13, 12, MUTE, 1);
  txt(str(len(body)) + " long", 154, 104, 14, 11, PAPER, 1);
  if (N.combo > 1 && N.since < 6) {
    txt("\204" + str(N.combo), 206, 88, 30, 14, 0xc8401c);
    rr(190, 110, 60 * (1 - N.since / 6), 5, 2.5, 0xc8401c);
  }
  if (N.goldT > 0) {
    pineapple(664, 88, 48, 0xffe86a, 0xffb81c);
    arc(664, 90, 32, 5, -PI * .5, -PI * .5 + TAU * N.goldT / 11, 0xc8401c);
  }
  // steering: a pad, or a swipe anywhere
  const num px = 610, py = 712;
  const Str A[] = {"\211", "\207", "\212", "\210"};
  for (int k = 0; k < 4; k++) {
    const num x = px + (k == 1 ? 58 : k == 3 ? -58 : 0), y = py + (k == 0 ? -56 : k == 2 ? 56 : 0);
    const bool d = held(x - 29, y - 29, 58, 58);
    disc(x, y, 28, d ? PINE : INK, d ? 1 : .50);
    txt(A[k], x, y, 22, 14, d ? INK : PAPER, 0);
    if (struck(x - 29, y - 29, 58, 58)) steer(k == 1 ? 1 : k == 3 ? -1 : 0, k == 0 ? -1 : k == 2 ? 1 : 0);
  }
  if (uiOn && P.down && P.sx < 510) {
    if (P.hit) N.tilt = false;
    const num dx = P.x - P.sx, dy = P.y - P.sy;
    if (!N.tilt && hypot(dx, dy) > 26) {
      N.tilt = true;
      if (fabs(dx) > fabs(dy)) steer(dx > 0 ? 1 : -1, 0);
      else steer(0, dy > 0 ? 1 : -1);
      P.sx = P.x;
      P.sy = P.y;
      N.tilt = false;
    }
  }
  if (N.state == 0) {
    rr(170, 640, 330, 104, 24, INK, .80);
    txt("SNAKE CUBED", 335, 670, 28, 14, PINE, 0, 1, .03);
    txt("Swipe, arrows or the pad to go", 335, 702, 16.5, 11, PAPER, 0);
    txt(len(N.hedgeFrom) ? "Hedges by " + fitTxt(N.hedgeFrom, 14, 200) : "Six sides. No walls. Mind the hedges.", 335, 725, 14, 10, MUTE, 0);
  }
  if (N.state == 2 && N.deadT > .5) {
    const num e = easeOut((N.deadT - .5) * 3);
    rr(190, 300 + (1 - e) * 40, 340, 220, 30, INK, .88 * e);
    txt("Tied in a knot", 360, 340 + (1 - e) * 40, 26, 13, PAPER, 0, e);
    txt(str(N.score), 360, 400 + (1 - e) * 40, 64, 12, PINE, 0, e);
    txt(N.score >= N.best && N.score > 0 ? "Your best yet" : "Best " + str(N.best), 360, 446, 16, 11, MUTE, 0, e);
    if (button(260, 466, 200, 42, "Again", PINE, INK, 18, 21)) snakeReset();
  }
}
bool snakeGive(Item &it) {
  if (N.eaten < 1) return false;
  it.kind = IT_SLITHER;
  it.tint = 0xffa23c;
  it.a = N.score;
  it.name = str(len(body)) + " long, " + str(N.score) + " points";
  for (int i = 0; i < 16; i++) it.loop[i] = fmax(.05, N.rec[i]);
  return true;
}
Str snakeTake(const Item &it) {
  hedges.clear();
  for (int i = 0; i < 16; i++) {
    const num v = it.loop[i];
    const int s = i % 6, n = v > .75 ? 3 : v > .4 ? 2 : v > .12 ? 1 : 0;
    for (int k = 0; k < n; k++) {
      Hedge h;
      const int a = 1 + int(v * 41 + i * 3 + k) % 7, b = 1 + (i * 5 + int(v * 23)) % 7;
      if (s == 2 && a == 4) continue;  // the way out stays open
      h.p = cellAt(s, a, b);
      h.n = sideN(s);
      h.h = .35 + v * .9;
      h.c = mix(0x2f7d3a, it.tint, .45);
      hedges.push_back(h);
    }
  }
  N.hedgeFrom = it.name;
  snakeReset();
  return "A garden from " + it.name;
}
// ============================================================================
//  CAMERA: what the host sees, live. Pictures go into twelve slots. When they
//  cannot be kept it says so, on the picture and all the time.
// ============================================================================
struct Snap {
  Shot s;
  int look = 0;
};
struct Lens {
  num zoom = 1, flash = 0, ask = 0, busy = 0, t = 0, kick = 0;
  int look = 0, view = 0, at = 0, state = 1;  // view 0 finder 1 gallery 2 one picture
  bool grid = true, sure = false;
  Str why;
};
Lens L;
Vec<Snap> shots;
Scroll shotRoll;
const Str LOOKS[] = {"Plain", "Mono", "Dusk", "2002", "Neon"};

int freeSlot() {
  for (int i = 0; i < PHOTOS; i++) {
    bool used = false;
    for (const Snap &s : shots)
      if (s.s.slot == i) used = true;
    if (!used) return i;
  }
  return -1;
}
void addShot(const Shot &s, int how) {
  for (int i = 0; i < len(shots); i++)
    if (shots[i].s.slot == s.slot) {
      cut(shots, i);
      break;
    }
  Snap q;
  q.s = cp(s);
  q.look = how;
  shots.push_back(q);
}
void shoot() {
  if (L.busy > 0 || L.state == 0) return;
  const int k = freeSlot();
  if (k < 0) {
    say("Twelve pictures is all there is room for. Delete one first");
    blip(BL_FAIL, .6);
    return;
  }
  H->camShoot(k);
  L.busy = 4;
  L.flash = 1;
  L.kick = 1;
  blip(BL_SHUTTER);
}
void camPoll() {
  Shot s;
  while (H->camDone(s)) {
    L.busy = 0;
    L.why = H->storage();
    if (!s.ok) {
      say("That picture did not come out");
      continue;
    }
    addShot(s, L.look);
    say(s.saved ? "Saved" + (len(s.where) ? ": " + ascii(s.where) : Str("")) : "Kept for now only: " + (len(L.why) ? ascii(L.why) : Str("it could not be saved")));
  }
}
void camTick(num dt) {
  L.t += dt;
  L.flash = fmax(0, L.flash - dt * 4.5);
  L.kick = damp(L.kick, 0, 9, dt);
  L.busy = fmax(0, L.busy - dt);
  L.ask -= dt;
  if (L.ask <= 0) {
    L.ask = .5;
    L.state = H->camState();
    L.why = H->storage();
  }
  camPoll();
  if (L.view == 0) {
    if (hasKey(KEY_A) || hasKey(KEY_ENTER)) shoot();
    const num kx = (keyOn[KEY_RIGHT] ? 1 : 0) - (keyOn[KEY_LEFT] ? 1 : 0), ky = (keyOn[KEY_DOWN] ? 1 : 0) - (keyOn[KEY_UP] ? 1 : 0);
    if (kx != 0 || ky != 0) H->camAim(kx * 55 * dt / L.zoom, ky * 40 * dt / L.zoom, L.zoom);
  } else if (L.view > 0) {
    if (hasKey(KEY_BACK)) L.view--;
    if (L.view == 2 && hasKey(KEY_RIGHT)) L.at = imin(len(shots) - 1, L.at + 1);
    if (L.view == 2 && hasKey(KEY_LEFT)) L.at = imax(0, L.at - 1);
  }
}
void warnBar(num y) {  // pictures that will be lost are never a secret
  if (!len(L.why)) return;
  const Str s = "TEMPORARY PICTURES: they will be gone after a restart. " + ascii(L.why);
  const Vec<Str> l = wrapTxt(s, 15, 620);
  const num h = 14 + len(l) * 20;
  rr(24, y, 672, h, 12, 0xffc23c, .96);
  txt("!", 46, y + h * .5, 22, 16, INK, 0);
  for (int i = 0; i < len(l); i++) txt(l[i], 66, y + 17 + i * 20, 15, 12, INK);
}
void camDraw() {
  rr(0, 0, 720, 840, 0, 0x08080b);
  const num asp = H->camAspect();
  if (L.view == 0) {
    const num x = 0, y = 44, w = 720, h = 600;
    if (L.state == 0) {
      txt("Waking the camera", 360, 330, 20, 11, MUTE, 0);
      arc(360, 380, 16, 4, S.t * 5, S.t * 5 + 4, PINE);
    } else
      cover(TX_CAM, x, y, w, h, 0, asp, 1, L.look, 1);
    if (L.grid && L.state != 0)
      for (int i = 1; i < 3; i++) {
        ln(x + w * i / 3, y, x + w * i / 3, y + h, 1, WHITE, .26);
        ln(x, y + h * i / 3, x + w, y + h * i / 3, 1, WHITE, .26);
      }
    const num c = 44 - 8 * L.kick;  // brackets
    for (int i = 0; i < 4; i++) {
      const num cx = 360 + (i & 1 ? c : -c), cy = 344 + (i > 1 ? c : -c), dx = i & 1 ? -14 : 14, dy = i > 1 ? -14 : 14;
      ln(cx, cy, cx + dx, cy, 2.4, PINE, .9);
      ln(cx, cy, cx, cy + dy, 2.4, PINE, .9);
    }
    if (held(x, y, w, h - 60)) H->camAim(-P.dx * .11 / L.zoom, -P.dy * .11 / L.zoom, L.zoom);
    if (wheelY != 0 && uiOn) {
      L.zoom = clamp(L.zoom * exp(-wheelY * .0018), 1, 8);
      H->camAim(0, 0, L.zoom);
      wheelY = 0;
    }
    rr(20, 58, 88, 32, 16, BLACK, .55);
    disc(40, 74, 5, fmod(S.t, 1) < .6 ? STOP : 0x6a2018);
    txt("LIVE", 54, 74, 14, 13, PAPER);
    if (chip(622, 58, 78, 32, "Grid", L.grid)) L.grid = !L.grid;
    if (L.state == 2 || L.state == 3) {
      rr(120, 58, 480, 32, 16, 0x5a1a14, .94);
      txt(L.state == 2 ? "Camera permission refused. This is the street cam" : "No camera found. This is the street cam", 360, 74, 15, 11, PAPER, 0);
    }
    warnBar(100);
    // zoom
    rr(236, 596, 248, 34, 17, BLACK, .55);
    const Str zs = fix(L.zoom, 1) + "\204";
    txt(zs, 262, 613, 14, 12, PINE, 0);
    const num z0 = log(L.zoom) / log(8), z1 = slider(z0, 300, 613, 164, PINE);
    if (fabs(z1 - z0) > .001) {
      L.zoom = exp(z1 * log(8));
      H->camAim(0, 0, L.zoom);
    }
    for (int i = 0; i < 5; i++)
      if (chip(54 + i * 124, 656, 114, 32, LOOKS[i], L.look == i)) L.look = i;
    // shutter, gallery, count
    const bool d = held(306, 698, 108, 108);
    ring(360, 752, 45, 5, PAPER);
    disc(360, 752, d ? 33 : 37, L.busy > 0 ? MUTE : PAPER);
    pineapple(360, 750, 40, 0xe9e2d2, 0xd8cfba, 0xd8cfba);
    if (tap(300, 696, 120, 112)) shoot();
    rr(60, 716, 72, 72, 16, WHITE, .10);
    if (len(shots)) {
      const Snap &q = last(shots);
      cover(TX_PHOTO + q.s.slot, 60, 716, 72, 72, 16, asp, 1, q.look);
    }
    edge(60, 716, 72, 72, 16, 2, WHITE, .5);
    if (tap(50, 706, 92, 92)) {
      L.view = 1;
      blip(BL_OPEN);
    }
    txt(str(len(shots)) + "/" + str(PHOTOS), 624, 742, 22, 11, PAPER, 0);
    txt(len(L.why) ? "TEMPORARY" : "SAVED", 624, 768, 13, 13, len(L.why) ? 0xffc23c : LEAF, 0);
    if (L.flash > 0) rr(0, 44, 720, 600, 0, WHITE, L.flash * .85);
    return;
  }
  if (L.view == 1) {
    txt("Pictures", 34, 82, 32, 12, PAPER);
    if (button(588, 62, 104, 40, "Camera", 0x2f2c38, PAPER, 16, 20)) L.view = 0;
    warnBar(116);
    const num y0 = len(L.why) ? 190 : 124;
    if (!len(shots)) {
      txt("Nothing here yet", 360, 420, 22, 11, MUTE, 0);
      return;
    }
    const num rows = ceil(len(shots) / 3.0), tot = rows * 226 + 10;
    const num height = 806 - y0;
    scroll(shotRoll, 0, y0, 720, height, tot);
    clip(0, y0, 720, height);
    const bool inGallery = gestureInside(0, y0, 720, height);
    for (int i = 0; i < len(shots); i++) {
      const int k = len(shots) - 1 - i;
      const Snap &q = shots[k];
      const num x = 24 + (i % 3) * 228, y = y0 + 4 + idiv(i, 3) * 226 - shotRoll.y;
      cover(TX_PHOTO + q.s.slot, x, y, 216, 216, 18, asp, 1, q.look);
      if (!q.s.saved) {
        rr(x + 8, y + 184, 104, 24, 12, 0xffc23c);
        txt("TEMPORARY", x + 60, y + 196, 12, 14, INK, 0);
      }
      if (inGallery && tap(x, y, 216, 216)) {
        L.view = 2;
        L.at = k;
        L.sure = false;
        blip(BL_TAP);
      }
    }
    unclip();
    return;
  }
  if (!len(shots)) {
    L.view = 1;
    return;
  }
  L.at = int(clamp(L.at, 0, len(shots) - 1));
  Snap &q = shots[L.at];
  const num pw = asp > 720 / 540.0 ? 720 : 540 * asp, ph = pw / asp;
  image(TX_PHOTO + q.s.slot, 360 - pw * .5, 330 - ph * .5, pw, ph, 6, 0, 0, 1, 1, q.look);
  if (P.up && P.drag && within(P.sx, P.sy, 0, 60, 720, 540) && fabs(P.x - P.sx) > 60) {
    L.at = int(clamp(L.at + (P.x < P.sx ? 1 : -1), 0, len(shots) - 1));
    P.up = false;
  }
  txt(len(q.s.where) ? ascii(q.s.where) : Str("Somewhere in the city"), 34, 632, 20, 12, PAPER);
  txt(len(q.s.when) ? ascii(q.s.when) : Str(""), 34, 658, 15, 10, MUTE);
  txt(q.s.saved ? "Saved on this machine" : "TEMPORARY: gone after a restart", 686, 632, 15, 12, q.s.saved ? LEAF : 0xffc23c, 1);
  for (int i = 0; i < 5; i++)
    if (chip(54 + i * 124, 686, 114, 34, LOOKS[i], q.look == i)) q.look = i;
  if (button(34, 744, 130, 48, "All", 0x2f2c38, PAPER, 17, 24)) L.view = 1;
  if (button(196, 744, 328, 48, "Put on The Strip", PINE, INK, 17, 24)) {
    Item it;
    if (camGive(it)) {
      putOnStrip(it);
      say("On The Strip: " + it.name);
    }
  }
  if (button(556, 744, 130, 48, L.sure ? "Sure?" : "Delete", L.sure ? STOP : 0x2f2c38, PAPER, 17, 24)) {
    if (L.sure) {
      H->photoDrop(q.s.slot);
      cut(shots, L.at);
      L.sure = false;
      if (!len(shots)) L.view = 1;
    } else
      L.sure = true;
  }
}
bool camGive(Item &it) {
  if (!len(shots)) return false;
  const Snap &q = L.view == 2 ? shots[int(clamp(L.at, 0, len(shots) - 1))] : last(shots);
  it.kind = IT_PHOTO;
  it.tint = mix(q.s.tint, WHITE, .35);
  it.a = q.s.slot;
  it.name = len(q.s.where) ? ascii(q.s.where) : "Picture " + str(q.s.slot + 1);
  num lo = 1, hi = 0;
  for (int i = 0; i < 16; i++) {
    lo = fmin(lo, q.s.loop[i]);
    hi = fmax(hi, q.s.loop[i]);
  }
  for (int i = 0; i < 16; i++) it.loop[i] = .06 + .94 * (q.s.loop[i] - lo) / fmax(.02, hi - lo);
  return true;
}
// ============================================================================
//  OOrwell Maps: the real streets, from the host. World metres, x east, z south.
// ============================================================================
struct Turn {
  num at = 0;  // metres along the way
  int kind = 0;  // -1 left 0 on 1 right 2 there
  Str road;
};
struct Atlas_ {
  bool loaded = false, follow = true, going = false, search = false, headUp = false, have = false, panFromMap = false;
  num x = 0, z = 0, k = .9, a = 0, ask = 0, tox = 0, toz = 0, total = 0, done = 0, dt = 0, pinT = 0;
  int cat = -1, leg = 0, pressLayout = 0;
  Str toName, query;
  Fix me;
};
Atlas_ G;
City CT;
Vec<Vec<num>> areaTri;  // corners of triangles, x z
Vec<num> areaBox, wayBox;
Vec<Pt> route_;
Vec<Turn> turns;
Scroll placeRoll;
const int AREA_C[] = {0xa9d6ee, 0xc6e6b2, 0xe7e3da, 0xf3dcb8, 0xefece4};
const Str SPOT_KIND[] = {"Sight", "Place", "Hospital", "Police"};
const int SPOT_C[] = {0xe8412c, 0x7a5cff, 0xe0406a, 0x2f6fe8};

num area2(const Vec<Pt> &p) {
  num s = 0;
  for (int i = 0; i < len(p); i++) {
    const Pt &a = p[i];
    const Pt &b = p[(i + 1) % len(p)];
    s += a.x * b.z - b.x * a.z;
  }
  return s;
}
Vec<num> earcut(const Vec<Pt> &p) {
  Vec<num> out;
  Vec<int> v;
  const int n = len(p);
  const bool ccw = area2(p) > 0;
  for (int i = 0; i < n; i++) v.push_back(ccw ? i : n - 1 - i);
  int guard = 0;
  while (len(v) > 2 && guard < 4000) {
    bool cutOne = false;
    for (int i = 0; i < len(v); i++) {
      guard++;
      const Pt &a = p[v[(i + len(v) - 1) % len(v)]];
      const Pt &b = p[v[i]];
      const Pt &c = p[v[(i + 1) % len(v)]];
      if ((b.x - a.x) * (c.z - a.z) - (c.x - a.x) * (b.z - a.z) <= 1e-9 && len(v) > 3) {
        if (fabs((b.x - a.x) * (c.z - a.z) - (c.x - a.x) * (b.z - a.z)) > 1e-9) continue;
        cut(v, i);  // three in a line
        cutOne = true;
        break;
      }
      bool ear = true;
      for (int j = 0; j < len(v) && ear; j++) {
        const Pt &q = p[v[j]];
        if ((q.x == a.x && q.z == a.z) || (q.x == b.x && q.z == b.z) || (q.x == c.x && q.z == c.z)) continue;
        const num d0 = (b.x - a.x) * (q.z - a.z) - (q.x - a.x) * (b.z - a.z), d1 = (c.x - b.x) * (q.z - b.z) - (q.x - b.x) * (c.z - b.z), d2 = (a.x - c.x) * (q.z - c.z) - (q.x - c.x) * (a.z - c.z);
        if (d0 >= 0 && d1 >= 0 && d2 >= 0) ear = false;
      }
      if (!ear) continue;
      const num t[] = {a.x, a.z, b.x, b.z, c.x, c.z};
      for (int j = 0; j < 6; j++) out.push_back(t[j]);
      cut(v, i);
      cutOne = true;
      break;
    }
    if (!cutOne) break;
  }
  return out;
}
void boxOf(const Vec<Pt> &p, Vec<num> &out, num grow) {
  num a = 1e9, b = 1e9, c = -1e9, d = -1e9;
  for (const Pt &q : p) {
    a = fmin(a, q.x);
    b = fmin(b, q.z);
    c = fmax(c, q.x);
    d = fmax(d, q.z);
  }
  out.push_back(a - grow);
  out.push_back(b - grow);
  out.push_back(c + grow);
  out.push_back(d + grow);
}
void mapsLoad() {
  if (G.loaded) return;
  G.loaded = true;
  H->city(CT);
  for (const Area &a : CT.area) {
    areaTri.push_back(earcut(a.p));
    boxOf(a.p, areaBox, 0);
  }
  for (const Way &w : CT.way) boxOf(w.p, wayBox, w.hw);
  H->where(G.me);
  G.x = G.me.x;
  G.z = G.me.z;
}
Str roadAt(num x, num z, int skip = -1) {  // the nearest street's name
  num best = 1e9;
  int at = -1;
  for (int i = 0; i < len(CT.way); i++) {
    if (i == skip || x < wayBox[i * 4] - 60 || x > wayBox[i * 4 + 2] + 60 || z < wayBox[i * 4 + 1] - 60 || z > wayBox[i * 4 + 3] + 60) continue;
    const Way &w = CT.way[i];
    for (int k = 0; k + 1 < len(w.p); k++) {
      const num ex = w.p[k + 1].x - w.p[k].x, ez = w.p[k + 1].z - w.p[k].z, L = ex * ex + ez * ez, t = L > 0 ? clamp(((x - w.p[k].x) * ex + (z - w.p[k].z) * ez) / L, 0, 1) : 0, d = hypot(x - w.p[k].x - ex * t, z - w.p[k].z - ez * t);
      if (d < best) {
        best = d;
        at = i;
      }
    }
  }
  return at < 0 ? Str("") : CT.way[at].name;
}
Str cornerAt(num x, num z) {  // "8 AV & 47 ST"
  const Str a = roadAt(x, z);
  num best = 1e9;
  Str b;
  for (int i = 0; i < len(CT.way); i++) {
    const Way &w = CT.way[i];
    if (w.name == a || x < wayBox[i * 4] - 120 || x > wayBox[i * 4 + 2] + 120 || z < wayBox[i * 4 + 1] - 120 || z > wayBox[i * 4 + 3] + 120) continue;
    for (const Pt &p : w.p) {
      const num d = hypot(p.x - x, p.z - z);
      if (d < best) {
        best = d;
        b = w.name;
      }
    }
  }
  return !len(a) ? Str("Out of town") : len(b) ? a + " & " + b : a;
}
void readTurns() {  // where the way bends, and onto what
  turns.clear();
  const int n = len(route_);
  num s = 0, lastAt = -99;
  Vec<num> d;
  d.push_back(0);
  for (int i = 1; i < n; i++) {
    s += hypot(route_[i].x - route_[i - 1].x, route_[i].z - route_[i - 1].z);
    d.push_back(s);
  }
  G.total = s;
  for (int i = 1; i + 1 < n; i++) {
    int a = i, b = i;
    while (a > 0 && d[i] - d[a] < 16) a--;
    while (b < n - 1 && d[b] - d[i] < 16) b++;
    const num h0 = atan2(route_[i].z - route_[a].z, route_[i].x - route_[a].x), h1 = atan2(route_[b].z - route_[i].z, route_[b].x - route_[i].x), w = wrapA(h1 - h0);
    if (fabs(w) < .62 || d[i] - lastAt < 34) continue;
    lastAt = d[i];
    int c = b;
    while (c < n - 1 && d[c] - d[i] < 45) c++;
    Turn t;
    t.at = d[i];
    t.kind = w > 0 ? 1 : -1;
    t.road = roadAt(route_[c].x, route_[c].z);
    turns.push_back(t);
  }
  Turn e;
  e.at = s;
  e.kind = 2;
  e.road = G.toName;
  turns.push_back(e);
}
void goTo(const Str &name, num x, num z) {
  G.toName = name;
  G.tox = x;
  G.toz = z;
  G.have = true;
  G.going = false;
  G.ask = 0;
  G.search = false;
  G.pinT = 0;
  route_.clear();
  turns.clear();
  G.follow = false;
  G.x = (x + G.me.x) * .5;
  G.z = (z + G.me.z) * .5;
  G.k = clamp(420 / fmax(120, fmax(fabs(x - G.me.x), fabs(z - G.me.z))), .16, 2.2);
}
num mCX = 360, mCY = 420;
void toMap(num x, num z) {
  const num dx = (x - G.x) * G.k, dz = (z - G.z) * G.k, c = cos(G.a), s = sin(G.a);
  sX = mCX + dx * c - dz * s;
  sY = mCY + dx * s + dz * c;
}
void mapLine(const Vec<Pt> &p, num w, int c, num a = 1, int from = 0) {
  for (int i = from; i + 1 < len(p); i++) {
    toMap(p[i].x, p[i].z);
    const num x = sX, y = sY;
    toMap(p[i + 1].x, p[i + 1].z);
    ln(x, y, sX, sY, w, c, a);
  }
}
void mapPaint(num x, num y, num w, num h, bool labels) {
  mCX = x + w * .5;
  mCY = y + h * .5;
  const num R = hypot(w, h) * .5 / G.k, x0 = G.x - R, x1 = G.x + R, z0 = G.z - R, z1 = G.z + R;
  rr(x, y, w, h, 0, 0xefece4);
  for (int i = 0; i < len(CT.area); i++) {
    if (areaBox[i * 4] > x1 || areaBox[i * 4 + 2] < x0 || areaBox[i * 4 + 1] > z1 || areaBox[i * 4 + 3] < z0) continue;
    const int k = CT.area[i].kind;
    if (k == 2 && G.k < .20) continue;
    const Vec<num> &t = areaTri[i];
    const int c = AREA_C[k > 4 || k < 0 ? 4 : k];
    for (int q = 0; q + 5 < len(t); q += 6) {
      toMap(t[q], t[q + 1]);
      const num ax = sX, ay = sY;
      toMap(t[q + 2], t[q + 3]);
      const num bx = sX, by = sY;
      toMap(t[q + 4], t[q + 5]);
      tri(ax, ay, bx, by, sX, sY, c);
    }
  }
  for (int pass = 0; pass < 4; pass++)  // casing and road, then the bridges over them
    for (int i = 0; i < len(CT.way); i++) {
      const Way &q = CT.way[i];
      if ((q.kind == 3) != (pass > 1) || wayBox[i * 4] > x1 || wayBox[i * 4 + 2] < x0 || wayBox[i * 4 + 1] > z1 || wayBox[i * 4 + 3] < z0) continue;
      const bool big = q.kind == 0 || q.kind == 2 || q.kind == 3;
      const num wd = fmax(big ? 2.6 : 1.1, q.hw * 1.7 * G.k);
      if (pass % 2 == 0) mapLine(q.p, wd + 2.2, q.kind == 2 ? 0xe0b04a : q.kind == 3 ? 0x8f9bb0 : 0xc9cbd3);
      else mapLine(q.p, wd, q.kind == 2 ? 0xffdf8a : q.kind == 3 ? 0xf6f0ff : WHITE);
    }
  if (!labels) return;
  // street names, each once every so often
  if (G.k > .45) {
    Vec<num> put;
    for (int i = 0; i < len(CT.way) && len(put) < 90; i++) {
      const Way &q = CT.way[i];
      if (wayBox[i * 4] > x1 || wayBox[i * 4 + 2] < x0 || wayBox[i * 4 + 1] > z1 || wayBox[i * 4 + 3] < z0) continue;
      const bool big = q.kind == 0 || q.kind == 2 || q.kind == 3;
      if (!big && G.k < .8) continue;
      const int m = idiv(len(q.p) - 1, 2);
      toMap(q.p[m].x, q.p[m].z);
      const num ax = sX, ay = sY;
      toMap(q.p[m + 1].x, q.p[m + 1].z);
      const num bx = sX, by = sY, mx = (ax + bx) * .5, my = (ay + by) * .5, size = big ? 13.5 : 12;
      if (mx < x + 20 || mx > x + w - 20 || my < y + 10 || my > y + h - 10 || hypot(bx - ax, by - ay) < tw(q.name, size) * .8) continue;
      bool near_ = false;
      for (int k = 0; k < len(put); k += 3)
        if (fabs(put[k] - mx) + fabs(put[k + 1] - my) < (int(put[k + 2]) == ord(q.name, 0) + len(q.name) * 256 ? 230 : 34)) near_ = true;
      if (near_) continue;
      put.push_back(mx);
      put.push_back(my);
      put.push_back(ord(q.name, 0) + len(q.name) * 256);
      num a = atan2(by - ay, bx - ax);
      if (a > PI * .5 + .01) a -= PI;
      if (a < -PI * .5 + .01) a += PI;
      txtTurned(q.name, mx, my, size, 20, WHITE, a, .9);
      txtTurned(q.name, mx, my, size, 11, 0x5a5f70, a);
    }
  }
}
void meDot(num s) {
  toMap(G.me.x, G.me.z);
  const num x = sX, y = sY, a = G.me.yaw + G.a;
  disc(x, y, 30 * s, 0x1f6fff, .16);
  shade(x - 13 * s, y - 11 * s, 26 * s, 26 * s, 13 * s, 5, BLACK, .4);
  disc(x, y, 13 * s, WHITE);
  tri(x + cos(a) * 11 * s, y + sin(a) * 11 * s, x + cos(a + 2.4) * 9 * s, y + sin(a + 2.4) * 9 * s, x - cos(a) * 3 * s, y - sin(a) * 3 * s, 0x1f6fff);
  tri(x + cos(a) * 11 * s, y + sin(a) * 11 * s, x + cos(a - 2.4) * 9 * s, y + sin(a - 2.4) * 9 * s, x - cos(a) * 3 * s, y - sin(a) * 3 * s, 0x1558d8);
}
void marker(num x, num y, num s, int c) {
  const Vec<num> t = {x - 11 * s, y - 24 * s, x + 11 * s, y - 24 * s, x, y};
  disc(x, y, 5 * s, BLACK, .25);
  poly(t, c);
  disc(x, y - 29 * s, 13.5 * s, c);
  disc(x, y - 29 * s, 5.4 * s, WHITE);
}
void mapsTrack(num dt) {  // where we are, how far along
  H->where(G.me);
  if (!G.have) return;
  G.ask -= dt;
  if (G.ask <= 0) {
    G.ask = len(route_) && !G.going ? 3 : .8;
    Vec<Pt> got;
    if (H->route(G.tox, G.toz, got) && len(got) > 1) {
      route_ = got;
      readTurns();
    }
  }
  num best = 1e9, s = 0;
  int leg = 0;
  for (int i = 0; i + 1 < len(route_); i++) {
    const num ex = route_[i + 1].x - route_[i].x, ez = route_[i + 1].z - route_[i].z, l = hypot(ex, ez), t = l > 0 ? clamp(((G.me.x - route_[i].x) * ex + (G.me.z - route_[i].z) * ez) / l / l, 0, 1) : 0, d = hypot(G.me.x - route_[i].x - ex * t, G.me.z - route_[i].z - ez * t);
    if (d < best - .5) {
      best = d;
      G.done = s + l * t;
      leg = i;
    }
    s += l;
  }
  G.leg = leg;
  if (G.going && (hypot(G.me.x - G.tox, G.me.z - G.toz) < 16 || (len(route_) && hypot(G.me.x - last(route_).x, G.me.z - last(route_).z) < 16))) {
    G.going = G.have = false;
    H->pin(false, 0, 0);
    route_.clear();
    say("You are there: " + G.toName);
    blip(BL_WIN, .7);
  }
}
Str metres(num m) { return m < 950 ? str(imax(0, int(m / 10 + .5) * 10)) + " m" : fix(m / 1000, 1) + " km"; }
void turnArrow(num x, num y, int k, int c) {
  if (k == 2) {
    marker(x, y + 20, .95, STOP);
    return;
  }
  if (k == 0) {
    ln(x, y + 18, x, y - 14, 6, c);
    ln(x - 10, y - 5, x, y - 16, 6, c);
    ln(x + 10, y - 5, x, y - 16, 6, c);
    return;
  }
  ln(x - 9 * k, y + 18, x - 9 * k, y - 4, 6, c);
  ln(x - 9 * k, y - 6, x + 12 * k, y - 6, 6, c);
  ln(x + 3 * k, y - 16, x + 14 * k, y - 6, 6, c);
  ln(x + 3 * k, y + 4, x + 14 * k, y - 6, 6, c);
}
void mapsWidget(num x, num y, num w, num h) {
  mapsLoad();
  const num kx = G.x, kz = G.z, kk = G.k, ka = G.a;
  mapsTrack(dtNow);
  G.x = G.me.x;
  G.z = G.me.z;
  G.k = .62;
  G.a = 0;
  shade(x, y + 6, w, h, 26, 22, BLACK, .30);
  clip(x + 1, y + 1, w - 2, h - 2);
  mapPaint(x, y, w, h, false);
  if (len(route_)) {
    mapLine(route_, 8, WHITE, 1, G.leg);
    mapLine(route_, 5, 0x1f6fff, 1, G.leg);
  }
  meDot(.8);
  grad(x, y + h - 58, w, 58, 0, 0x14121b, 0x14121b, .82);
  unclip();
  // round the corners off with the wallpaper that lies behind
  const num r = 26;
  for (int i = 0; i < 4; i++) {
    const num cx = i & 1 ? x + w - r : x + r, cy = i > 1 ? y + h - r : y + r, a0 = i == 0 ? PI : i == 1 ? PI * 1.5 : i == 2 ? PI * .5 : 0;
    kind(8, S.wall, S.wallT, S.wall == 5 ? hourNow() : S.react ? S.energy : 0);
    tint(PAL_A[S.pal], 1);
    DC = PAL_B[S.pal];
    DA = 1;
    const num ox = i & 1 ? x + w : x, oy = i > 1 ? y + h : y;
    for (int k = 0; k < 8; k++) {
      const num a = a0 + PI * .5 * k / 8, b = a0 + PI * .5 * (k + 1) / 8, ax = cx + cos(a) * r, ay = cy + sin(a) * r, bx = cx + cos(b) * r, by = cy + sin(b) * r;
      vput(ox * tS + tX, oy * tS + tY, 0, ox, oy);
      vput(ax * tS + tX, ay * tS + tY, 0, ax, ay);
      vput(bx * tS + tX, by * tS + tY, 0, bx, by);
    }
  }
  edge(x, y, w, h, 26, 1.2, WHITE, .35);
  txt("OOrwell Maps", x + 18, y + h - 36, 16, 12, PAPER);
  txt(fitTxt(G.going ? "to " + G.toName : roadAt(G.me.x, G.me.z), 13.5, w - 34), x + 18, y + h - 16, 13.5, 10, 0xc9c5d2);
  G.x = kx;
  G.z = kz;
  G.k = kk;
  G.a = ka;
  if (tap(x, y, w, h)) {
    blip(BL_OPEN);
    S.act = A_MAPS;
  }
}
num mapZoomY() { return (G.have ? 640 : 780) - 214; }
int mapLayout() { return G.search ? 3 : G.going ? 2 : G.have ? 1 : 0; }
bool mapSurface(num x, num y) {
  const num top = G.going ? 150 : 112, low = G.have ? 658 : 800;
  // A near miss beside Zoom should not replace a route with a dropped marker.
  return within(x, y, 0, top, 720, low - top) && !within(x, y, 640, mapZoomY(), 80, 210);
}
void mapsDraw() {
  mapsLoad();
  // Arrival and Escape can move the toolbar while a finger is still down.
  if (P.hit) {
    G.pressLayout = mapLayout();
    G.panFromMap = uiOn && !G.search && mapSurface(P.sx, P.sy);
  }
  mapsTrack(dtNow);
  const bool was = uiOn, modal = G.search;
  if (hasKey(KEY_BACK)) {
    if (G.search) {
      G.search = false;
    } else if (G.have) {
      G.have = G.going = false;
      H->pin(false, 0, 0);
      route_.clear();
    } else
      pressed.push_back(KEY_BACK);
  }
  // A release may not tap a newly exposed control. A pan keeps its starting surface.
  uiOn = was && !modal && (!P.up || G.pressLayout == mapLayout());
  const num by = mapZoomY();
  const bool onMap = G.panFromMap && mapSurface(P.x, P.y);
  if (uiOn && G.panFromMap && P.down && P.drag) {
    G.follow = false;
    const num c = cos(-G.a), s = sin(-G.a), dx = P.dx / G.k, dy = P.dy / G.k;
    G.x -= dx * c - dy * s;
    G.z -= dx * s + dy * c;
  }
  if (uiOn && wheelY != 0) {
    G.k = clamp(G.k * exp(-wheelY * .0016), .12, 5);
    wheelY = 0;
  }
  const num kx = (keyOn[KEY_RIGHT] ? 1 : 0) - (keyOn[KEY_LEFT] ? 1 : 0), ky = (keyOn[KEY_DOWN] ? 1 : 0) - (keyOn[KEY_UP] ? 1 : 0);
  if (uiOn && (kx != 0 || ky != 0)) {
    G.follow = false;
    G.x += kx * 420 / G.k * dtNow;
    G.z += ky * 420 / G.k * dtNow;
  }
  if (G.follow) {
    G.x = damp(G.x, G.me.x + (G.headUp ? cos(G.me.yaw) * 90 / G.k : 0), 7, dtNow);
    G.z = damp(G.z, G.me.z + (G.headUp ? sin(G.me.yaw) * 90 / G.k : 0), 7, dtNow);
  }
  const num wantA = G.headUp && G.follow ? -PI * .5 - G.me.yaw : 0;
  G.a = wrapA(G.a + wrapA(wantA - G.a) * (1 - exp(-6 * dtNow)));
  G.x = clamp(G.x, CT.x0, CT.x1);
  G.z = clamp(G.z, CT.z0, CT.z1);
  clip(0, 0, 720, 840);
  mapPaint(0, 0, 720, 840, true);
  if (len(route_)) {
    mapLine(route_, 13, WHITE);
    mapLine(route_, 9, G.going ? 0x9db6e8 : 0x1f6fff);
    if (G.going) mapLine(route_, 9, 0x1f6fff, 1, G.leg);
  }
  // places
  for (const Spot &q : CT.spot) {
    if (G.k < .30 && q.kind != 0) continue;
    if (G.k < .55 && q.kind == 1) continue;
    toMap(q.x, q.z);
    const num x = sX, y = sY;
    if (x < -40 || x > 760 || y < 40 || y > 840) continue;
    const bool pick = G.have && fabs(q.x - G.tox) + fabs(q.z - G.toz) < 1;
    if (pick) continue;
    disc(x, y, 10.5, WHITE);
    disc(x, y, 8.6, SPOT_C[q.kind & 3]);
    if (q.kind == 2) {
      ln(x - 4, y, x + 4, y, 2.6, WHITE);
      ln(x, y - 4, x, y + 4, 2.6, WHITE);
    } else if (q.kind == 3) txt("P", x, y, 11, 15, WHITE, 0);
    else disc(x, y, 3, WHITE);
    if (G.k > .42 || q.kind == 0) {
      txt(q.name, x + 15, y, 13.5, 21, WHITE, -1, .92);
      txt(q.name, x + 15, y, 13.5, 12, 0x3a3f50);
    }
    if (onMap && tap(x - 16, y - 16, 32 + (G.k > .42 ? tw(q.name, 13.5) : 0), 32)) {
      blip(BL_TAP);
      goTo(q.name, q.x, q.z);
    }
  }
  meDot(1);
  if (G.have) {
    toMap(G.tox, G.toz);
    G.pinT += dtNow;
    marker(sX, sY - 60 * (1 - spring(G.pinT * 2.2)), 1.15, STOP);
  }
  // a tap on the open map drops a marker there
  if (onMap && uiOn && P.up && !P.drag) {
    P.up = false;
    const num c = cos(-G.a), s = sin(-G.a), dx = (P.x - mCX) / G.k, dy = (P.y - mCY) / G.k, wx = G.x + dx * c - dy * s, wz = G.z + dx * s + dy * c;
    blip(BL_TAP);
    const num k = G.k, ox = G.x, oz = G.z;
    goTo(cornerAt(wx, wz), wx, wz);
    G.k = k;
    G.x = ox;
    G.z = oz;
  }
  unclip();
  grad(0, 0, 720, 44, 0, 0x2a3350, 0x2a3350, .92);
  if (G.going && len(turns)) {  // the next turn, large
    int n = 0;
    while (n < len(turns) - 1 && turns[n].at < G.done + 4) n++;
    const Turn &t = turns[n];
    shade(16, 58, 688, 92, 22, 14, BLACK, .35);
    grad(16, 52, 688, 92, 22, 0x17805a, 0x0c5b40);
    turnArrow(66, 96, t.kind, WHITE);
    txt(metres(t.at - G.done), 116, 82, 32, 13, WHITE);
    txt(fitTxt(t.kind == 2 ? "Arrive at " + t.road : t.kind > 0 ? "Turn right onto " + t.road : "Turn left onto " + t.road, 19, 430), 116, 116, 19, 11, 0xd8f0e4);
    if (n + 1 < len(turns)) {
      txt("then", 612, 72, 13, 10, 0xb8dccb, 0);
      tX += 612 * tS * .3;
      tY += 108 * tS * .3;
      tS *= .7;
      turnArrow(612, 108, turns[n + 1].kind, WHITE);
      tS /= .7;
      tX -= 612 * tS * .3;
      tY -= 108 * tS * .3;
    }
  } else {
    shade(16, 58, 688, 50, 25, 14, BLACK, .30);
    rr(16, 54, 688, 50, 25, WHITE);
    ring(46, 78, 8, 3, 0x6a6f80);
    ln(52, 84, 58, 90, 3.4, 0x6a6f80);
    txt("Search OOrwell Maps", 74, 79, 19, 10, 0x6a6f80);
    pineapple(676, 78, 32);
    if (tap(16, 54, 688, 50)) {
      G.search = true;
      G.query = "";
      placeRoll.y = 0;
      blip(BL_TAP);
    }
  }
  // the column of buttons
  for (int i = 0; i < 4; i++) {
    const num x = 652, y = by + i * 54;
    const bool on = i == 2 ? G.headUp : i == 3 ? G.follow : false;
    shade(x, y + 3, 48, 48, 24, 8, BLACK, .28);
    disc(x + 24, y + 24, 24, held(x, y, 48, 48) ? 0xdfe6f5 : WHITE);
    const int c = on ? 0x1f6fff : 0x4a5064;
    if (i == 0) {
      ln(x + 15, y + 24, x + 33, y + 24, 3.6, c);
      ln(x + 24, y + 15, x + 24, y + 33, 3.6, c);
    } else if (i == 1) ln(x + 15, y + 24, x + 33, y + 24, 3.6, c);
    else if (i == 2) {
      const num q = G.a - PI * .5;
      tri(x + 24 + cos(q) * 15, y + 24 + sin(q) * 15, x + 24 + cos(q + 1.57) * 6, y + 24 + sin(q + 1.57) * 6, x + 24 + cos(q - 1.57) * 6, y + 24 + sin(q - 1.57) * 6, STOP);
      tri(x + 24 - cos(q) * 15, y + 24 - sin(q) * 15, x + 24 + cos(q + 1.57) * 6, y + 24 + sin(q + 1.57) * 6, x + 24 + cos(q - 1.57) * 6, y + 24 + sin(q - 1.57) * 6, on ? 0x1f6fff : 0xa8aebe);
    } else {
      ring(x + 24, y + 24, 9, 3, c);
      disc(x + 24, y + 24, 3.6, c);
      for (int k = 0; k < 4; k++) ln(x + 24 + cos(k * PI * .5) * 11, y + 24 + sin(k * PI * .5) * 11, x + 24 + cos(k * PI * .5) * 15, y + 24 + sin(k * PI * .5) * 15, 3, c);
    }
    if (tap(x, y, 48, 48)) {
      blip(BL_TAP);
      if (i == 0) G.k = fmin(5, G.k * 1.5);
      if (i == 1) G.k = fmax(.12, G.k / 1.5);
      if (i == 2) {
        G.headUp = !G.headUp;
        G.follow = true;
      }
      if (i == 3) {
        G.follow = true;
        G.k = fmax(G.k, .9);
      }
    }
  }
  // scale bar
  num m = 1000;
  while (m * G.k > 130) m = m / 2;
  const num sy = G.have ? 640 : 790;
  ln(24, sy, 24 + m * G.k, sy, 3, 0x3a3f50);
  ln(24, sy - 6, 24, sy, 3, 0x3a3f50);
  ln(24 + m * G.k, sy - 6, 24 + m * G.k, sy, 3, 0x3a3f50);
  txt(m >= 1000 ? "1 km" : fix(m, m < 100 && m != floor(m) ? 1 : 0) + " m", 30, sy - 12, 13, 12, 0x3a3f50);
  if (G.have) {
    shade(16, 662, 688, 142, 26, 18, BLACK, .32);
    rr(16, 658, 688, 146, 26, WHITE);
    txt(fitTxt(G.toName, 24, 440), 40, 688, 24, 13, INK);
    if (len(route_)) {
      const num leftM = fmax(0, G.total - (G.going ? G.done : 0)), sec = leftM / 10.5 + len(turns) * 4;
      txt(sec < 60 ? str(int(sec)) + " sec" : str(int(sec / 60)) + " min " + str(int(fmod(sec, 60))) + " s", 40, 720, 20, 12, 0x17805a);
      const int count = imax(0, len(turns) - 1);
      txt(metres(leftM) + "  \203  " + str(count) + (count == 1 ? " turn" : " turns") + "  \203  from " + fitTxt(roadAt(G.me.x, G.me.z), 15, 150), 160, 720, 15, 10, 0x6a6f80);
      num x = 40;
      for (int i = 0; i < len(turns) && x < 470; i++) {  // the streets, in order
        const Str r = fitTxt(turns[i].road, 14, 120);
        const num w = tw(r, 14) + 20;
        if (x + w > 480) {
          txt("\217", x, 760, 15, 12, MUTE);
          break;
        }
        rr(x, 746, w, 28, 14, i == len(turns) - 1 ? 0xffe0d8 : 0xe8edf8);
        txt(r, x + w * .5, 760, 14, 11, i == len(turns) - 1 ? 0xb03018 : 0x33508a, 0);
        x += w + 6;
      }
    } else
      txt("Finding the way\217", 40, 720, 17, 10, 0x6a6f80);
    if (button(500, 676, 184, 54, G.going ? "End" : "Go", G.going ? STOP : 0x1f6fff, WHITE, 22, 27)) {
      G.going = !G.going;
      H->pin(G.going, G.tox, G.toz);
      if (G.going) {
        G.follow = G.headUp = true;
        G.k = 1.5;
      } else {
        G.have = G.headUp = false;
        route_.clear();
      }
    }
    if (button(500, 740, 184, 44, "Put on The Strip", 0xf0ede4, INK, 15, 22)) {
      Item it;
      mapsGive(it);
      putOnStrip(it);
      say("On The Strip: " + it.name);
    }
  }
  if (!modal) {
    grad(0, 806, 720, 34, 0, 0x2a3350, 0x2a3350, .92);
    uiOn = was;
    return;
  }
  // search
  uiOn = was;
  if (len(typed)) G.query = sub(G.query + typed, 0, 96);
  typed = "";
  if (hasKey(KEY_BKSP) && len(G.query)) G.query = sub(G.query, 0, len(G.query) - 1);
  rr(0, 44, 720, 796, 0, 0xf6f4ee, .98);
  rr(16, 54, 688, 50, 25, WHITE);
  edge(16, 54, 688, 50, 25, 2, 0x1f6fff);
  const num queryWidth = tw(G.query, 19), queryX = fmin(40, 596 - queryWidth);
  clip(40, 55, 564, 48);
  txt(len(G.query) ? G.query : Str("Where to?"), queryX, 79, 19, 11, len(G.query) ? INK : 0x9a9fae);
  if (fmod(S.t, 1) < .55) rr(queryX + queryWidth + 2, 66, 2, 26, 1, 0x1f6fff);
  unclip();
  if (button(612, 60, 82, 38, "Cancel", 0xe8e5dc, INK, 15, 19)) {
    G.search = false;
  }
  for (int i = -1; i < 4; i++) {
    const num x = 24 + (i + 1) * 134;
    const bool on = G.cat == i;
    rr(x, 116, 126, 34, 17, on ? (i < 0 ? 0x1f6fff : SPOT_C[i]) : 0xe8e5dc);
    txt(i < 0 ? Str("All") : SPOT_KIND[i] + (i == 3 ? "" : "s"), x + 63, 133, 15, 12, on ? WHITE : 0x4a5064, 0);
    if (tap(x, 116, 126, 34)) G.cat = i;
  }
  Vec<int> hit;
  for (int i = 0; i < len(CT.spot); i++)
    if ((G.cat < 0 || CT.spot[i].kind == G.cat) && (!len(G.query) || find(lower(CT.spot[i].name), lower(G.query)) >= 0)) hit.push_back(i);
  sortBy(hit, [&](int i) { return hypot(CT.spot[i].x - G.me.x, CT.spot[i].z - G.me.z); });
  const num lh = 408;
  scroll(placeRoll, 0, 160, 720, lh, len(hit) * 58.0);
  clip(0, 160, 720, lh);
  for (int i = 0; i < len(hit); i++) {
    const Spot q = cp(CT.spot[hit[i]]);
    const num y = 160 + i * 58 - placeRoll.y;
    if (y < 90 || y > 570) continue;
    if (held(0, y, 720, 58)) rr(8, y + 2, 704, 54, 14, 0x1f6fff, .10);
    disc(44, y + 29, 17, SPOT_C[q.kind & 3]);
    disc(44, y + 27, 5, WHITE);
    txt(q.name, 76, y + 20, 18, 12, INK);
    txt(SPOT_KIND[q.kind & 3] + "  \203  " + cornerAt(q.x, q.z), 76, y + 41, 14, 10, 0x7a7f90);
    txt(metres(hypot(q.x - G.me.x, q.z - G.me.z)), 690, y + 29, 15, 11, 0x4a5064, 1);
    ln(76, y + 57.5, 700, y + 57.5, 1, 0xd8d5cc);
    if (gestureInside(0, 160, 720, lh) && tap(0, y, 720, 58)) {
      blip(BL_TAP);
      goTo(q.name, q.x, q.z);
    }
  }
  unclip();
  scrollBar(placeRoll, 712, 164, lh - 8, len(hit) * 58.0);
  if (!len(hit)) txt("Nobody has heard of it", 360, 300, 19, 11, 0x7a7f90, 0);
  if (G.search) keyboard(568);
}
bool mapsGive(Item &it) {
  if (!G.have) return false;
  it.kind = IT_PLACE;
  it.tint = 0x4f8fff;
  it.name = G.toName;
  it.x = G.tox;
  it.z = G.toz;
  const int n = len(route_);
  for (int i = 0; i < 16; i++) {  // how far off the straight line the way is, step by step
    if (n > 2) {
      const Pt &p = route_[int((n - 1) * i / 15.0)];
      const num ex = G.tox - route_[0].x, ez = G.toz - route_[0].z, l = fmax(1, hypot(ex, ez));
      it.loop[i] = clamp(.5 + ((p.x - route_[0].x) * ez - (p.z - route_[0].z) * ex) / l / l * 1.1, .05, 1);
    } else
      it.loop[i] = .15 + .8 * hash(int(G.tox), int(G.toz), i);
  }
  return true;
}
Str mapsTake(const Item &it) {
  mapsLoad();
  if (it.kind == IT_PLACE) goTo(it.name, clamp(it.x, CT.x0, CT.x1), clamp(it.z, CT.z0, CT.z1));
  else {  // the numbers choose a place
    num s = 0;
    for (int i = 0; i < 16; i++) s += it.loop[i] * (i + 1) * 7.3;
    if (!len(CT.spot)) return "No places here";
    const Spot q = cp(CT.spot[int(s * 10) % len(CT.spot)]);
    goTo(q.name, q.x, q.z);
  }
  return "Next stop: " + G.toName;
}
// ============================================================================
//  MAIL: a real mailbox that never leaves the phone. Letters can be read,
//  written, answered, thrown away. People write back, in their own manner.
// ============================================================================
struct Friend {
  Str name, addr, trade;
  int c = 0;
};
const Friend FRIENDS[] = {{"Mina", "mina@hotslices.gl", "Pies, plans", 0xe8467c},
                          {"Murray", "murray@tenthavecabs.gl", "Cabs since 1961", 0xe0a010},
                          {"Lorraine", "lorraine@cleanhands.gl", "Finds cars", 0xb0407a},
                          {"Mo", "mo@sixminutes.gl", "Messenger", 0x1a9a8a},
                          {"Vic Lazlo", "vic@onetakepictures.gl", "Director", 0x9a8050},
                          {"Chip", "chip@lottparking.gl", "Attendant, florist", 0xd0a810},
                          {"Preston Lott", "preston@lottparking.gl", "The LOT in LOTT", 0x8a8470},
                          {"Ominous Industries", "os@ominous.gl", "Makers of this phone", 0x5a48d8}};
enum { BOX_IN = 0, BOX_SENT, BOX_DRAFT, BOX_BIN };
const Str BOX_NAME[] = {"Inbox", "Sent", "Drafts", "Bin"};
struct Letter {
  int box = 0, who = 0;
  bool read = false, has = false;
  Str subject, text, when;
  Item it;
};
struct Due {  // an answer on its way
  num t = 0;
  int who = 0;
  Str subject, text;
};
struct Mbox {
  bool made = false, writing = false, pick = false;
  int box = 0, at = -1, who = -1, field = 0, count = 0;
  Str subject, text;
  bool has = false;
  Item it;
};
Mbox B;
Vec<Letter> letters;  // newest first
Vec<Due> due;
Scroll mailRoll, textRoll;

void post(int who, const Str &subject, const Str &text, const Str &when, bool seen = false) {
  Letter l;
  l.who = who;
  l.subject = subject;
  l.text = text;
  l.when = when;
  l.read = seen;
  front(letters, l);
}
void mailMake() {
  if (B.made) return;
  B.made = true;
  post(5, "not work", "Dex,\n\nplease do not tell Mr. Lott I wrote this. A ranunculus is not a rose. People say \"nice rose\" and I have to stand there in a vest and nod.\n\nI am thinking of a shop. Small. No parking.\n\nChip", "Mon", true);
  post(6, "YOUR CURB", "To the individual who drives:\n\nThe curb outside your residence has been measured. It is a very good curb. I intend to own it.\n\nCordially, and with cones,\nPreston Lott\nI put the LOT in LOTT", "Mon", true);
  post(4, "Dailies", "My boy!\n\nI have watched the footage forty times. The hydrant is a revelation. Can you do it again but SADDER?\n\nBring the phone. Photograph everything. Put it on that strip of yours and send me what comes out. I want to hear what a fire escape sounds like.\n\nVic", "Tue", true);
  post(3, "six minutes", "yo dex\n\n59th to 34th in six minutes flat today. nobody believes me. if you have the map open send me a place, any place, I will be there before the letter is.\n\nmo", "Tue");
  post(2, "Something with a warm engine", "Darling,\n\nthere is a green coupe on 51st whose owner has not looked at it since August. I am only mentioning it.\n\nMother says you never write. Write.\n\nL.", "Wed");
  post(1, "HOW DO I TURN OFF CAPITALS", "KID\n\nMY NEPHEW GAVE ME ONE OF THESE FOLDING TELEPHONES. IT HAS A PINEAPPLE ON IT. SOMEBODY BIT IT. I AM RETURNING IT.\n\nCALL ME. I CANNOT FIND THE PART THAT CALLS.\n\nMURRAY", "08:12");
  post(0, "Friday, on the roof", "Dex!\n\nBlock party, Friday, our roof. I have forty pies, one extension cord and no music. YOU are the music. Make something in Sublevel. Loud, but Mrs. Ortiz on three has to like it too.\n\nMail me a beat and I will put it on the speakers.\n\nMina", "09:40");
  post(7, "Welcome to your IFONE", "Hello,\n\nthank you for unfolding.\n\nThis phone has one feature we are proud of. We call it The Strip. A Moebius strip has only one side, so there is no \"other app\": what one makes, all can use. A photo is a bassline. A beat is a garden. A sum is a tempo.\n\nTouch the small turning band at the top of any app to put things on and take them off.\n\nLetters written here stay here. This phone is not connected to anything, and we think that is a feature too.\n\nOminous Industries", "09:41");
}
int mailUnread() {
  mailMake();
  int n = 0;
  for (const Letter &l : letters)
    if (l.box == BOX_IN && !l.read) n++;
  return n;
}
bool says(const Str &t, const Str &w) { return find(t, w) >= 0; }
Str answer(int who, const Str &text, bool has, const Item &it, int n) {  // what they make of it
  const Str t = lower(text);
  if (has) {
    const Str k = ITEM_NAME[it.kind];
    if (who == 0) return it.kind == IT_BEAT ? "I put \"" + it.name + "\" on the big speakers. Mrs. Ortiz came down. Mrs. Ortiz is DANCING. Bring a jacket on Friday, we are going late." : "A " + k + "? I turned it into a flyer for the party. Everybody is asking who drew it. I said you did. You are welcome.";
    if (who == 1) return "I PRINTED YOUR " + (it.kind == IT_PHOTO ? Str("PICTURE") : it.kind == IT_PLACE ? Str("MAP") : Str("THING")) + ". IT CAME OUT AS SIXTEEN BARS. I HUNG IT UP. IT IS NOT BAD.";
    if (who == 3) return it.kind == IT_PLACE ? it.name + "? already here. where are you" : "taped it to the handlebars. it is a good " + k + ". I ride to it now";
    if (who == 4) return "THIS. This " + k + " is the third act. I have fired the writer. He was me. Send more.";
    if (who == 5) return "I put it next to the peonies. They look taller. Is that possible? Thank you, Dex.";
    if (who == 6) return "I have received your so-called " + k + ". My lawyers are listening to it. One of them is tapping her foot. This changes NOTHING.";
    if (who == 2) return "How thoughtful, darling. Mother has it on the mantel, between the trophies and the hubcaps.";
    return "Received: one " + k + ", sixteen values, one side. Everything is in order.";
  }
  if (says(t, "love") || says(t, "miss")) return who == 1 ? "I AM NOT CRYING. IT IS THE ONIONS. I AM AT WORK. THERE ARE NO ONIONS." : who == 6 ? "Flattery will not save your curb. Say it again, though." : "Stop it. Also, do not stop it. Me too.";
  if (says(t, "party") || says(t, "friday") || says(t, "roof")) return who == 0 ? "Eight o'clock. Bring the music and something to sit on. NOT the bus bench again." : who == 5 ? "Am I invited? I would bring flowers. I would bring SO many flowers." : who == 6 ? "A gathering on a roof? Is there PARKING on it?" : who == 1 ? "I WILL COME. I WILL BRING THE CHAIR FROM THE CAB." : "Would not miss it. What should I bring besides trouble?";
  if (says(t, "car") || says(t, "cab") || says(t, "drive")) return who == 2 ? "Green light to yellow, darling, never yellow to red. And check the glove box. There is always something in the glove box." : who == 1 ? "FIRST GEAR IS FOR LEAVING. THIRD GEAR IS FOR LIVING. NOBODY NEEDS SECOND." : "You and cars. Someday one will write back.";
  if (says(t, "photo") || says(t, "picture") || says(t, "camera")) return "Send it! Open the picture, put it on The Strip, then attach it here. I want to see.";
  if (says(t, "money") || says(t, "$") || says(t, "pay")) return who == 6 ? "Money? Now you are speaking my language. Speak it slower." : "Money comes, money goes, mostly goes. You will get yours Thursday.";
  if (says(t, "?")) return who == 0 ? "Yes. Obviously yes. What was the question?" : who == 1 ? "I READ IT TWICE. THE ANSWER IS ON TENTH AVENUE. IT USUALLY IS." : who == 3 ? "yes. or no. meet me at the corner and I will know" : who == 4 ? "Never ask a question on camera. BE the question." : who == 7 ? "Please see Read Me on your home screen. If the answer is not there, the question may be on the other side. There is no other side." : "I will ask Mother. She will say yes. She will say it like a no.";
  const Str a[] = {"Got it. I read it out loud to the whole kitchen. Hope that was OK.", "LETTER ARRIVED. VERY FAST. WHO DRIVES THESE THINGS.", "Noted, darling. Burn this. Oh, it is on a telephone. Well, fold it hard.", "ok. riding. more later", "I hear a monologue in this. Rain. One lamp. You. No, not you. A pigeon.", "Thank you for writing. Nobody writes to the booth.", "Your letter has been parked. It will be towed.", "Thank you. Your letter has gone round once and arrived where it started, on the other side."};
  const Str b[] = {"You write like you drive. I had to hold on to something.", "I SHOWED IT TO THE BOYS. THE BOYS SAID HMM.", "Short, elegant, slightly illegal. You are learning.", "haha. true", "Cut the middle. Keep the end. Send me the end again.", "I read it to the tulips. Mixed reactions.", "I shall answer this properly when I own your street.", "Noted. Filed. Noted again."};
  return n % 2 ? b[who] : a[who];
}
void mailTick(num dt) {
  mailMake();
  for (int i = len(due) - 1; i >= 0; i--) {
    due[i].t -= dt;
    if (due[i].t > 0) continue;
    post(due[i].who, due[i].subject, due[i].text, timeText());
    if (B.at >= 0) B.at++;
    say(FRIENDS[due[i].who].name + ": " + due[i].subject);
    blip(BL_MAIL);
    cut(due, i);
  }
}
void face2(int who, num x, num y, num r) {
  const int c = FRIENDS[who].c;
  grad(x - r, y - r, r * 2, r * 2, r, lit(c, 1.15), lit(c, .85));
  if (who == 7) pineapple(x, y, r * 1.5, 0xfff0c8, 0xffd98a, 0x9fe0b0);
  else txt(sub(FRIENDS[who].name, 0, 1), x, y, r * 1.05, 13, WHITE, 0);
}
void writeNew(int who, const Str &subject) {
  B.writing = true;
  B.who = who;
  B.subject = subject;
  B.text = "";
  B.has = false;
  B.field = who < 0 ? 0 : len(subject) ? 2 : 1;
  kbMode = len(B.text) ? 0 : 1;
}
void keepDraft() {
  if (len(B.text) || len(B.subject) || B.has) {
    Letter l;
    l.box = BOX_DRAFT;
    l.who = B.who < 0 ? 7 : B.who;
    l.subject = len(B.subject) ? B.subject : Str("(no subject)");
    l.text = B.text;
    l.when = timeText();
    l.read = true;
    l.has = B.has;
    l.it = cp(B.it);
    front(letters, l);
    say("Kept in Drafts");
  }
  B.writing = false;
}
void sendNow() {
  if (B.who < 0) {
    say("Who is it for?");
    return;
  }
  if (!len(B.text) && !B.has) {
    say("There is nothing in it yet");
    return;
  }
  Letter l;
  l.box = BOX_SENT;
  l.who = B.who;
  l.subject = len(B.subject) ? B.subject : Str("(no subject)");
  l.text = B.text;
  l.when = timeText();
  l.read = true;
  l.has = B.has;
  l.it = cp(B.it);
  front(letters, l);
  Due d;
  d.t = 4 + rnd() * 4;
  d.who = B.who;
  d.subject = find(l.subject, "Re: ") == 0 ? l.subject : "Re: " + l.subject;
  d.text = answer(B.who, B.subject + " " + B.text, B.has, B.it, B.count);
  B.count++;
  due.push_back(d);
  B.writing = false;
  B.box = BOX_SENT;
  B.at = 0;
  blip(BL_SENT);
  say("Sent to " + FRIENDS[l.who].name);
}
void itemCard(const Item &it, num x, num y, num w) {
  rr(x, y, w, 62, 14, INK);
  loopArt(it, x + 12, y + 11, 110, 40);
  txt(fitTxt(it.name, 16, w - 230), x + 136, y + 22, 16, 12, PAPER);
  txt("a " + ITEM_NAME[it.kind] + " from The Strip", x + 136, y + 44, 13, 10, MUTE);
}
void composeDraw() {
  rr(0, 44, 720, 796, 0, 0xf6f4ee);
  if (hasKey(KEY_BACK)) {
    keepDraft();
    return;
  }
  if (button(16, 54, 96, 40, "Close", 0xe4e0d4, INK, 16, 20)) {
    keepDraft();
    return;
  }
  txt("New letter", 360, 74, 20, 13, INK, 0);
  if (button(606, 54, 98, 40, "Send", 0x2f6fe8, WHITE, 17, 20)) {
    sendNow();
    if (!B.writing) return;
  }
  // to
  txt("To", 24, 124, 15, 11, 0x7a7f90);
  for (int i = 0; i < 8; i++) {
    const num x = 62 + i * 81;
    const bool on = B.who == i;
    if (on) rr(x - 2, 104, 80, 66, 16, FRIENDS[i].c, .20);
    face2(i, x + 38, 126, 17);
    txt(fitTxt(i == 7 ? Str("Ominous") : FRIENDS[i].name, 12.5, 78), x + 38, 156, 12.5, on ? 13 : 10.5, INK, 0);
    if (tap(x, 104, 78, 66)) {
      B.who = i;
      if (B.field == 0) B.field = 1;
      blip(BL_TAP);
    }
  }
  ln(16, 178, 704, 178, 1, 0xd8d4c8);
  // typing goes where the caret is
  if (B.field == 0) B.field = 1;
  if (hasKey(KEY_TAB)) B.field = B.field == 1 ? 2 : 1;
  const bool ret = hasKey(KEY_ENTER), del = hasKey(KEY_BKSP);
  if (B.field == 1) {
    B.subject += typed;
    if (len(B.subject) > 46) B.subject = sub(B.subject, 0, 46);
    if (del && len(B.subject)) B.subject = sub(B.subject, 0, len(B.subject) - 1);
    if (ret) B.field = 2;
  } else {
    B.text += typed;
    if (ret) B.text += "\n";
    if (len(B.text) > 900) B.text = sub(B.text, 0, 900);
    if (del && len(B.text)) B.text = sub(B.text, 0, len(B.text) - 1);
  }
  typed = "";
  const bool blink = fmod(S.t, 1) < .55;
  txt(len(B.subject) ? B.subject : Str("Subject"), 24, 202, 19, 12, len(B.subject) ? INK : 0xa9a69c);
  if (B.field == 1 && blink) rr(26 + tw(B.subject, 19), 190, 2, 24, 1, 0x2f6fe8);
  if (tap(0, 180, 720, 42)) B.field = 1;
  ln(16, 224, 704, 224, 1, 0xd8d4c8);
  const num bot = B.has ? 500 : 568;
  if (tap(0, 226, 720, bot - 226)) B.field = 2;
  const Vec<Str> l = wrapTxt(B.text, 18, 660);
  const int room = int((bot - 236) / 25), from = imax(0, len(l) - room);
  if (!len(B.text)) txt("Write something. They will write back.", 24, 250, 18, 10, 0xa9a69c);
  for (int i = from; i < len(l); i++) txt(l[i], 24, 250 + (i - from) * 25, 18, 10.5, INK);
  if (B.field == 2 && blink) {
    const Str e = len(l) ? last(l) : Str("");
    const num tail = len(B.text) && ord(B.text, len(B.text) - 1) == 32 ? .28 * 18 : 0;
    rr(26 + tw(e, 18) + tail, 238 + (imax(1, len(l)) - 1 - from) * 25, 2, 24, 1, 0x2f6fe8);
  }
  if (B.has) {
    itemCard(B.it, 24, 500, 672);
    if (button(612, 512, 72, 38, "Remove", 0x3a3745, PAPER, 13, 12)) B.has = false;
  } else
    txt("Attach: touch Strip above", 700, 552, 13, 10, 0xa9a69c, 1);
  keyboard(580);
}
void mailDraw() {
  mailMake();
  if (B.writing) {
    composeDraw();
    return;
  }
  rr(0, 0, 720, 840, 0, 0xeae6da);
  grad(0, 0, 720, 44, 0, 0x2450cf, 0x2450cf);
  rr(0, 44, 268, 796, 0, 0xf6f4ee);
  if (hasKey(KEY_BACK)) {
    if (B.at >= 0) B.at = -1;
    else pressed.push_back(KEY_BACK);
  }
  for (int i = 0; i < 4; i++) {
    const num x = 10 + (i % 2) * 125, y = 54 + idiv(i, 2) * 40;
    const bool on = B.box == i;
    rr(x, y, 121, 34, 17, on ? 0x2f6fe8 : 0xe4e0d4);
    int n = 0;
    for (const Letter &l : letters)
      if (l.box == i && (i != BOX_IN || !l.read)) n++;
    txt(BOX_NAME[i] + (n ? " " + str(n) : Str("")), x + 60, y + 17, 15, 12, on ? WHITE : INK, 0);
    if (tap(x, y, 121, 34)) {
      B.box = i;
      B.at = -1;
      mailRoll.y = 0;
      blip(BL_TAP);
    }
  }
  Vec<int> show;
  for (int i = 0; i < len(letters); i++)
    if (letters[i].box == B.box) show.push_back(i);
  const num lh = 614;
  scroll(mailRoll, 0, 138, 268, lh, len(show) * 88.0);
  clip(0, 138, 268, lh);
  for (int i = 0; i < len(show); i++) {
    Letter &l = letters[show[i]];
    const num y = 138 + i * 88 - mailRoll.y;
    if (y < 40 || y > 760) continue;
    const bool on = B.at == show[i];
    if (on || held(0, y, 268, 88)) rr(6, y + 3, 256, 82, 14, 0x2f6fe8, on ? .16 : .08);
    face2(l.who, 34, y + 32, 19);
    if (!l.read) disc(14, y + 14, 5, 0x2f6fe8);
    txt(fitTxt((B.box == BOX_SENT ? "to " : "") + FRIENDS[l.who].name, 16, 134), 62, y + 21, 16, l.read ? 11 : 14, INK);
    txt(l.when, 256, y + 21, 12, 10, 0x8a8f9e, 1);
    txt(fitTxt(l.subject, 14.5, 194), 62, y + 42, 14.5, l.read ? 10.5 : 13, INK);
    const Vec<Str> w = wrapTxt(l.text, 13, 192);
    Str first;
    for (const Str &q : w)
      if (!len(first) && len(q) > 9) first = q;
    txt(fitTxt(first, 13, 194), 62, y + 62, 13, 9.5, 0x7a7f90);
    ln(62, y + 87, 260, y + 87, 1, 0xdeDACE);
    if (gestureInside(0, 138, 268, lh) && tap(0, y, 268, 88)) {
      blip(BL_TAP);
      B.at = show[i];
      l.read = true;
      textRoll.y = 0;
      if (B.box == BOX_DRAFT) {
        const Letter q = cp(l);
        cut(letters, show[i]);
        writeNew(q.who, q.subject);
        B.text = q.text;
        B.has = q.has;
        B.it = cp(q.it);
        B.at = -1;
        break;
      }
    }
  }
  unclip();
  if (!len(show)) txt("Empty", 134, 260, 17, 11, 0x9a9fae, 0);
  if (button(12, 762, 244, 48, "+  New letter", 0x2f6fe8, WHITE, 18, 24)) {
    writeNew(-1, "");
    return;
  }
  ln(268, 44, 268, 840, 1, 0xd0ccc0);
  if (B.at < 0 || B.at >= len(letters)) {
    pineapple(494, 320, 170, 0xe6d9b4, 0xdccba0, 0xc9cdb4);
    txt("Nothing open", 494, 450, 22, 12, 0x8a8f9e, 0);
    para("This mailbox works without a network. Letters stay on this phone. The people in it answer in a few seconds.", 324, 476, 15.5, 10, 0x9a9fae, 340, 23);
    return;
  }
  const Letter l = cp(letters[B.at]);
  const Friend &f = FRIENDS[l.who];
  para(l.subject, 296, 60, 25, 13, INK, 396, 31);
  const num hy = 60 + len(wrapTxt(l.subject, 25, 396)) * 31 + 34;
  face2(l.who, 320, hy, 23);
  txt((l.box == BOX_SENT ? "To " : "") + f.name, 356, hy - 10, 18, 13, INK);
  txt(f.addr, 356, hy + 12, 13.5, 10, 0x7a7f90);
  txt(l.when, 700, hy - 10, 14, 10, 0x7a7f90, 1);
  ln(292, hy + 36, 700, hy + 36, 1, 0xd0ccc0);
  const num ty = hy + 48, th = 742 - ty, need = len(wrapTxt(l.text, 17.5, 392)) * 25 + (l.has ? 90 : 0) + 20;
  scroll(textRoll, 270, ty, 450, th, need);
  clip(270, ty, 450, th);
  const num used = para(l.text, 296, ty - textRoll.y, 17.5, 10.3, INK, 392, 25);
  if (l.has) itemCard(l.it, 296, ty + used + 14 - textRoll.y, 392);
  unclip();
  scrollBar(textRoll, 712, ty, th, need);
  if (l.box != BOX_BIN) {
    if (button(292, 762, 190, 48, l.box == BOX_SENT ? "Write again" : "Reply", 0x2f6fe8, WHITE, 18, 24)) {
      writeNew(l.who, find(l.subject, "Re: ") == 0 ? l.subject : "Re: " + l.subject);
      return;
    }
    if (button(590, 762, 114, 48, "Bin", 0xd8d3c4, INK, 17, 24)) {
      letters[B.at].box = BOX_BIN;
      B.at = -1;
      return;
    }
    if (l.has && button(492, 762, 88, 48, "Keep", PINE, INK, 17, 24)) {
      putOnStrip(l.it);
      say("Back on The Strip: " + l.it.name);
    }
  } else {
    if (button(292, 762, 190, 48, "Put back", 0x2f6fe8, WHITE, 18, 24)) {
      letters[B.at].box = BOX_IN;
      B.at = -1;
      return;
    }
    if (button(540, 762, 164, 48, "Delete for good", STOP, WHITE, 15, 24)) {
      cut(letters, B.at);
      B.at = -1;
    }
  }
}
bool mailGive(Item &it) {
  const Str t = B.writing ? B.text : B.at >= 0 && B.at < len(letters) ? letters[B.at].text : Str("");
  if (len(t) < 4) return false;
  it.kind = IT_MAIL;
  it.tint = B.writing ? 0x6f9cff : mix(FRIENDS[letters[B.at].who].c, WHITE, .2);
  it.name = B.writing ? (len(B.subject) ? B.subject : Str("My letter")) : letters[B.at].subject;
  it.data = sub(t, 0, 200);
  int k = 0;
  for (int i = 0; i < 16; i++) {  // the rhythm of the words: how long each one is
    int n = 0;
    while (k < len(t) && (ord(t, k) == 32 || ord(t, k) == 10)) k++;
    while (k < len(t) && ord(t, k) != 32 && ord(t, k) != 10) {
      k++;
      n++;
    }
    if (k >= len(t)) k = 0;
    it.loop[i] = clamp(n / 10.0, .08, 1);
  }
  return true;
}
Str mailTake(const Item &it) {
  if (!B.writing) writeNew(-1, it.name);
  B.has = true;
  B.it = cp(it);
  return "Attached: " + it.name;
}
// ============================================================================
//  CALCULATOR: a line you can read, a paper tape, and the usual functions.
//  In the line * is shown as a cross, / as a division sign, - as a minus.
// ============================================================================
struct Tape {
  Str sum, res;
};
struct Calc {
  Str in, note;
  num ans = 0, mem = 0;
  bool fresh = true, deg = true, bad = false, full = false;
};
Calc C;
Vec<Tape> tape;
Scroll tapeRoll;
// The parser works its way along `src` from `pos`.
Str src;
int pos = 0;
bool wrong = false, share = false;  // share: the last thing read was a percentage
num parseSum();
num near0(num v) { return fabs(v) < 1e-15 ? 0 : v; }
num sum2(num a, num b) { return fabs(a + b) < 4e-16 * fmax(fabs(a), fabs(b)) * 4 ? 0 : a + b; }  // .1 + .2 - .3 is nothing
int peek() {
  while (pos < len(src) && ord(src, pos) == 32) pos++;
  return pos < len(src) ? ord(src, pos) : 0;
}
bool eat(const Str &w) {
  peek();
  if (find(src, w, pos) != pos) return false;
  pos += len(w);
  return true;
}
num factorial(num v) {
  if (v < 0 || v != floor(v) || v > 170) {
    wrong = true;
    return 0;
  }
  num r = 1;
  for (int i = 2; i <= v; i++) r *= i;
  return r;
}
num parseAtom() {
  const num k = C.deg ? PI / 180 : 1;
  const int c = peek();
  if ((c >= 48 && c <= 57) || c == 46) {
    const int a = pos;
    while (pos < len(src) && ord(src, pos) >= 48 && ord(src, pos) <= 57) pos++;
    if (pos < len(src) && ord(src, pos) == 46) {
      pos++;
      while (pos < len(src) && ord(src, pos) >= 48 && ord(src, pos) <= 57) pos++;
    }
    if (c == 46 && pos == a + 1) wrong = true;
    if (pos < len(src) && ord(src, pos) == 69) {  // E is an exponent, e is Euler's number
      pos++;
      if (pos < len(src) && (ord(src, pos) == 43 || ord(src, pos) == 45)) pos++;
      if (pos >= len(src) || ord(src, pos) < 48 || ord(src, pos) > 57) wrong = true;
      while (pos < len(src) && ord(src, pos) >= 48 && ord(src, pos) <= 57) pos++;
    }
    return numOf(sub(src, a, pos - a));
  }
  if (eat("(")) {
    const num v = parseSum();
    eat(")");  // a missing last bracket is forgiven
    return v;
  }
  const Str fn[] = {"sin", "cos", "tan", "ln", "log", "\213", "abs", "sqrt"};
  for (int i = 0; i < 8; i++)
    if (eat(fn[i])) {
      if (i != 5 && peek() != 40) {  // named functions take parentheses, the square root key need not
        wrong = true;
        return 0;
      }
      const num v = parseAtom();
      if (i == 0) return near0(sin(v * k));
      if (i == 1) return near0(cos(v * k));
      if (i == 2 && fabs(cos(v * k)) < 1e-15) {
        wrong = true;
        C.note = "No such tangent";
        return 0;
      }
      if (i == 2) return near0(tan(v * k));
      if ((i == 3 || i == 4) && v <= 0) wrong = true;
      if ((i == 5 || i == 7) && v < 0) wrong = true;
      if (wrong) return 0;
      return i == 3 ? log(v) : i == 4 ? log(v) / log(10) : i == 6 ? fabs(v) : sqrt(v);
    }
  if (eat("\214") || eat("pi")) return PI;
  if (eat("e")) return exp(1);
  if (eat("Ans") || eat("ans")) return C.ans;
  wrong = true;
  return 0;
}
num parsePow() {
  num v = parseAtom();
  share = false;
  while (!wrong) {
    if (eat("!")) v = factorial(v);
    else if (eat("%")) {
      v = v / 100;
      share = true;
    }
    else break;
  }
  if (eat("^")) {
    const bool minus = eat("-");
    const num p = parsePow();
    v = pow(v, minus ? -p : p);
    share = false;
  }
  return v;
}
num parseSign() {
  if (eat("-")) return -parseSign();
  if (eat("+")) return parseSign();
  return parsePow();
}
num parseMul() {
  num v = parseSign();
  while (!wrong) {
    if (eat("*")) {
      v *= parseSign();
      share = false;
    }
    else if (eat("/")) {
      const num d = parseSign();
      if (d == 0) {
        wrong = true;
        C.note = "Nobody can divide by zero";
        return 0;
      }
      v /= d;
      share = false;
    } else {
      const int c = peek();  // 2(3), 2pi, 3sin(30): times is understood
      if (c == 40 || c == 0x8c || c == 0x8b || c == 115 || c == 99 || c == 116 || c == 108 || c == 97 || c == 65 || c == 101 || c == 112) {
        v *= parsePow();
        share = false;
      }
      else break;
    }
  }
  return v;
}
num parseSum() {
  num v = parseMul();
  while (!wrong) {
    const bool less_ = eat("-");
    if (!less_ && !eat("+")) break;
    num w = parseMul();
    if (share) w *= v;  // 80 + 25% is 100, as on a shop counter
    share = false;
    v = sum2(v, less_ ? -w : w);
  }
  return v;
}
bool calcInRange(num v) { return fabs(v) < 1e300; }
num work(const Str &s) {  // sets wrong
  src = s;
  pos = 0;
  wrong = false;
  C.note = "";
  const num v = parseSum();
  peek();
  if (pos < len(src) || !calcInRange(v)) wrong = true;
  return v;
}
Str tidy(num v) {  // twelve digits: 0.1 + 0.2 is 0.3 here. The E of a power of ten is large, e is Euler's
  const Str s = general(v, 12);
  const int i = find(s, "e");
  return i < 0 ? s : sub(s, 0, i) + "E" + sub(s, i + 1);
}
Str pretty(const Str &s) {
  Str o;
  for (int i = 0; i < len(s); i++) {
    const int c = ord(s, i);
    o += c == 42 ? Str("\204") : c == 47 ? Str("\205") : c == 45 ? Str("\206") : sub(s, i, 1);
  }
  return o;
}
bool calcAppend(const Str &s) {
  if (C.full || len(C.in) + len(s) > 60) {
    C.bad = C.full = true;
    C.note = "Line full. Delete or clear";
    return false;
  }
  C.in += s;
  return true;
}
void calcKey(const Str &k) {
  if (C.full && k != "DEL" && k != "AC") return;  // never evaluate a truncated expression
  C.full = false;
  const bool op = k == "+" || k == "-" || k == "*" || k == "/" || k == "^" || k == "!" || k == "%";
  C.bad = false;
  if (k == "=") {
    if (!len(C.in)) return;
    const num v = work(C.in);
    if (wrong) {
      C.bad = true;
      if (!len(C.note)) C.note = "That does not add up";
      blip(BL_FAIL, .5);
      return;
    }
    Tape t;
    t.sum = C.in;
    t.res = tidy(v);
    tape.push_back(t);
    if (len(tape) > 60) cut(tape, 0);
    C.ans = v;
    C.in = t.res;
    C.fresh = true;
    tapeRoll.y = 1e6;
    return;
  }
  if (k == "AC") {
    C.in = "";
    C.note = "";
    C.fresh = true;
    return;
  }
  if (k == "DEL") {
    if (C.fresh) C.in = "";
    int n = 1;
    const Str w[] = {"sin(", "cos(", "tan(", "log(", "abs(", "ln(", "Ans", "ans", "sqrt(", "pi"};
    for (int i = 0; i < 10; i++)
      if (len(C.in) >= len(w[i]) && sub(C.in, len(C.in) - len(w[i])) == w[i]) n = len(w[i]);
    if (len(C.in)) C.in = sub(C.in, 0, len(C.in) - n);
    C.fresh = false;
    return;
  }
  if (C.fresh && !op) C.in = "";
  C.fresh = false;
  if (op && k != "-" && !len(C.in)) C.in = "0";
  if (op && k != "!" && k != "%" && len(C.in)) {  // a second sign takes the place of the first
    const Str e = sub(C.in, len(C.in) - 1);
    if ((e == "+" || e == "-" || e == "*" || e == "/") && !(k == "-" && (e == "*" || e == "/"))) C.in = sub(C.in, 0, len(C.in) - 1);
  }
  if (k == ".") {
    int i = len(C.in) - 1;
    while (i >= 0 && ord(C.in, i) >= 48 && ord(C.in, i) <= 57) i--;
    if (i >= 0 && ord(C.in, i) == 46) return;
  }
  calcAppend(k);
}
void calcDraw() {
  // Let the parser see the whole expression, including incomplete names and unknown characters.
  for (int i = 0; i < len(typed); i++) {
    const Str c = sub(typed, i, 1);
    if (C.fresh && c == " ") continue;  // a space before an operator keeps the last result
    calcKey(c == "x" || c == "X" ? Str("*") : c == "E" ? c : lower(c));
  }
  typed = "";
  if (hasKey(KEY_ENTER)) calcKey("=");
  if (hasKey(KEY_BKSP)) calcKey("DEL");
  grad(0, 0, 720, 840, 0, 0x2a2733, 0x15131a);
  // the tape
  rr(20, 56, 680, 170, 16, 0xf3ecd8);
  for (int i = 0; i < 6; i++) rr(20, 70 + i * 26, 680, 13, 0, 0xe4ecd6, .55);
  const num th = len(tape) * 28.0 + 12;
  scroll(tapeRoll, 20, 56, 680, 170, th);
  tapeRoll.y = clamp(tapeRoll.y, -40, fmax(0, th - 170) + 40);
  clip(20, 58, 680, 166);
  for (int i = 0; i < len(tape); i++) {
    const num y = (th < 170 ? 214 - (len(tape) - i) * 28.0 + 14 : 56 + 20 + i * 28 - tapeRoll.y);
    if (y < 40 || y > 240) continue;
    txt(fitTxt(pretty(tape[i].sum), 17, 400), 44, y, 17, 10, 0x6a6452);
    txt("= " + pretty(tape[i].res), 676, y, 18, 13, 0x2a2620, 1);
    if (gestureInside(20, 58, 680, 166) && tap(20, y - 14, 680, 28)) {
      calcKey("AC");
      C.in = tape[i].res;
      C.fresh = false;
      blip(BL_TAP);
    }
  }
  unclip();
  if (!len(tape)) txt("Finished sums land here. Tap one to use it again.", 360, 140, 16, 10, 0x9a9480, 0);
  // the line
  grad(20, 238, 680, 104, 16, 0x9fc08c, 0xb9d6a4);
  edge(20, 238, 680, 104, 16, 3, 0x0e0d12, .6);
  const Str line = pretty(C.in);
  num size = 46;
  while (size > 21 && tw(line, size) > 632) size -= 1;
  Str fit_ = line;
  while (tw(fit_, size) > 632) fit_ = sub(fit_, 1);
  txt(len(line) ? fit_ : Str("0"), 672 + 2, 280 + 2, size, 11, 0x5a7a50, 1, .5);
  txt(len(line) ? fit_ : Str("0"), 672, 280, size, 11, 0x1a2616, 1);
  txt(C.deg ? "DEG" : "RAD", 44, 324, 13, 13, 0x2c3f26);
  if (C.mem != 0) txt("M " + tidy(C.mem), 92, 324, 13, 13, 0x2c3f26);
  if (C.bad) txt(C.note, 672, 324, 15, 12, 0x8a2010, 1);
  else if (!C.fresh && len(C.in)) {  // the answer so far
    const num v = work(C.in);
    if (!wrong) txt("= " + pretty(tidy(v)), 672, 324, 17, 11, 0x3a5232, 1);
  }
  const Str K[] = {"sin(", "cos(", "tan(", "MC", "M+", "MR", "ln(", "log(", "^", "(", ")", "AC", "\213", "7", "8", "9", "/", "DEL", "\214", "4", "5", "6", "*", "%", "e", "1", "2", "3", "-", "!", "D", "0", ".", "Ans", "+", "="};
  for (int i = 0; i < 36; i++) {
    const int r = idiv(i, 6), c = i % 6;
    const Str k = K[i];
    const num x = 20 + c * 114.4, y = 356 + r * 75, w = 108, h = 68;
    const bool digit = r > 1 && c > 0 && c < 4 && k != "Ans", op = c == 4 && r > 1, eq = k == "=";
    const int col = eq ? 0xe8412c : op ? 0xf59a1f : digit ? 0x5b5768 : k == "AC" || k == "DEL" ? 0x8a3a30 : 0x3a3745;
    const bool d = held(x, y, w, h);
    rr(x, y + 4, w, h, 16, BLACK, .5);
    grad(x, y + (d ? 3 : 0), w, h, 16, lit(col, d ? .9 : 1.14), lit(col, d ? .82 : .92));
    edge(x, y + (d ? 3 : 0), w, h, 16, 1, WHITE, .12);
    Str s = k == "D" ? (C.deg ? Str("deg") : Str("rad")) : k == "^" ? Str("x^y") : k == "DEL" ? Str("\222") : pretty(k);
    if (len(s) > 2 && ord(s, len(s) - 1) == 40) s = sub(s, 0, len(s) - 1);
    txt(s, x + w * .5, y + h * .5 + (d ? 3 : 0), digit || op || eq ? 30 : 21, digit ? 10 : 11.5, op ? INK : PAPER, 0);
    if (tap(x, y, w, h)) {
      blip(BL_KEY);
      if (k == "D") C.deg = !C.deg;
      else if (k == "MC") C.mem = 0;
      else if (k == "MR") calcKey(tidy(C.mem));
      else if (k == "M+" && !C.full) {
        const num next = C.mem + work(C.in);
        if (wrong || !calcInRange(next)) {
          C.bad = true;
          if (!len(C.note)) C.note = wrong ? "That does not add up" : "Memory out of range";
          blip(BL_FAIL, .5);
        } else {
          C.mem = next;
          C.fresh = true;
          C.bad = false;
        }
      } else
        calcKey(k);
    }
  }
}
bool calcGive(Item &it) {
  if (!len(tape)) return false;
  const Str r = last(tape).res;
  it.kind = IT_NUMBER;
  it.tint = 0xb9e08c;
  it.name = pretty(r);
  it.data = r;
  Vec<num> d;
  for (int i = 0; i < len(r); i++)
    if (ord(r, i) >= 48 && ord(r, i) <= 57) d.push_back((ord(r, i) - 48) / 9.0);
  for (int i = 0; i < 16; i++) it.loop[i] = fmax(.06, d[i % len(d)]);
  return true;
}
Str calcTake(const Item &it) {
  Str v = it.data;
  if (it.kind == IT_RUN || it.kind == IT_SLITHER) v = str(it.a);
  else if (it.kind != IT_NUMBER) {
    num s = 0;
    for (int i = 0; i < 16; i++) s += it.loop[i];
    v = tidy(int(s * 100) / 100.0);
  }
  if (C.fresh) C.in = "";
  if (!calcAppend(v)) return C.note;
  C.fresh = false;
  C.bad = false;
  return it.kind == IT_NUMBER ? "Number: " + it.name : "Its sixteen steps add up to " + v;
}
// ============================================================================
//  SUBLEVEL: the desk. Eight tracks, sixteen steps, eight patterns, a chain to
//  make a piece of them, and everything playable while it runs.
// ============================================================================
Song Q;
struct Desk {
  bool made = false, rec = false, paint = false;
  int sel = 0, tune = 0, copy = -1, brush = 0, lane = -1, chainAt = 0;
  num xy = 0, tapT = 0, pop[8] = {};
  Str title;
  int prev = -1;
};
Desk D;
const Str TRK_NAME[] = {"KICK", "SNARE", "CLAP", "HAT", "OPEN", "PERC", "ACID", "STAB"};
const int TRK_C[] = {0xff5a36, 0xff8a2f, 0xffb52e, 0xf7dc5a, 0x9fd65a, 0x35c9a2, 0x4f9cff, 0xb583ff};
const Str TUNE_NAME[] = {"Toll Plaza", "Rust Belt", "Night Shift Dub", "Broken Meter"};
const Str NOTE[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
struct Bar {  // one track of one pattern. hits: - soft x on X accent. notes: 0..9 a..o are 0..24 semitones. ties: s slides
  int pat = 0, trk = 0;
  Str hits, notes, ties;
};
// Toll Plaza, 133: straight and rolling. Rust Belt, 138: hard, few notes. Night Shift Dub, 122: chords in fog. Broken Meter, 128: electro.
const Bar TUNE_A[] = {
    {0, 0, "X...X...X...X...", "", ""}, {0, 3, "..x...x...x...x.", "", ""}, {0, 5, "......-..x....-.", "", ""},
    {1, 0, "X...X...X...X...", "", ""}, {1, 3, "-.x.-.x.-.x.-.x-", "", ""}, {1, 5, "...x..-..x....x.", "", ""}, {1, 6, "x.xX..x.xx.X..x.", "0000003000070050", "..s.....s......."},
    {2, 0, "X...X...X...X...", "", ""}, {2, 2, "....X.......X...", "", ""}, {2, 3, "x-.-x-.-x-.-x-.-", "", ""}, {2, 4, "..X...X...X...X.", "", ""}, {2, 5, "...x..-..x....x.", "", ""}, {2, 6, "x.xXx.x.xx.X.xx.", "0000c03000070a50", "..s.....s....s.."},
    {3, 3, "-.-.-.-.-.-.-.-.", "", ""}, {3, 6, "x..x..x..x..x.x.", "000300700a00c0f0", "...s.....s......"}, {3, 7, "X.....x...X.....", "0000003000500000", ""},
    {4, 0, "X...X...X...X..x", "", ""}, {4, 1, "...............-", "", ""}, {4, 2, "....X.......X..-", "", ""}, {4, 3, "x-x-x-x-x-x-x-x-", "", ""}, {4, 4, "..X...X...X...X.", "", ""}, {4, 5, "..xx..-x.x..x.x.", "", ""}, {4, 6, "xxxXx.xXxx.Xxxx.", "0c000030c0070a53", ".s.s....s....s.."}, {4, 7, "...X......X.....", "0003000000500000", ""},
    {5, 0, "X...X...X.X.XXXX", "", ""}, {5, 1, "....x..-x.x.xxXX", "", ""}, {5, 4, "..X...X...X...X.", "", ""}, {5, 6, "x.x.x.x.xxxxXXXX", "000030507070acfa", "............sss."}};
const Bar TUNE_B[] = {
    {0, 0, "X...X...X...X...", "", ""}, {0, 1, "................", "", ""}, {0, 3, "x.x.x.x.x.x.x.x.", "", ""},
    {1, 0, "X...X...X...X...", "", ""}, {1, 3, "xx-xxx-xxx-xxx-x", "", ""}, {1, 5, "x..x..x..x..x...", "", ""}, {1, 6, "xx.xx.xx.xx.xx.X", "0010010010010013", "...............s"},
    {2, 0, "X..xX...X..xX...", "", ""}, {2, 2, "....X.......X...", "", ""}, {2, 3, "xx-xxx-xxx-xxx-x", "", ""}, {2, 4, "..X...X...X...X.", "", ""}, {2, 5, "x..x..x..x..x...", "", ""}, {2, 6, "xx.xX.xx.xx.xX.X", "0010c10010010d13", "....s........s.s"},
    {3, 2, "................", "", ""}, {3, 5, "x..x..x..x..x...", "", ""}, {3, 6, "xx.xx.xx.xx.xx.X", "0010010010010013", "...............s"}, {3, 7, "X...............", "1000000000000000", ""},
    {4, 0, "X..xX...X..xX.x.", "", ""}, {4, 1, "....-..-....-.-x", "", ""}, {4, 2, "....X.......X...", "", ""}, {4, 3, "xxxxxxxxxxxxxxxx", "", ""}, {4, 4, "..X...X...X...X.", "", ""}, {4, 6, "xXxxXxxXxxXxXxXx", "0c100c1001c0d010", ".s...s....s.s.s."}, {4, 7, "......X.......X.", "0000001000000000", ""},
    {5, 0, "X.X.X.X.XXXXXXXX", "", ""}, {5, 1, "x.x.x.x.xxxxXXXX", "", ""}, {5, 6, "xxxxxxxxXXXXXXXX", "0000111133336666", "................"}};
const Bar TUNE_C[] = {
    {0, 0, "X...X...X...X...", "", ""}, {0, 3, "..-...-...-...-.", "", ""}, {0, 7, "...X......x.....", "0000000000000000", ""},
    {1, 0, "X...X...X...X...", "", ""}, {1, 3, "..x..-x...x..-x.", "", ""}, {1, 5, "..........-.....", "", ""}, {1, 6, "x.....x...x.....", "0000000000300000", ""}, {1, 7, "...X......x.....", "0000000000000000", ""},
    {2, 0, "X...X...X...X...", "", ""}, {2, 2, "....x.......x...", "", ""}, {2, 3, "-.x.-.x.-.x.-.xx", "", ""}, {2, 4, "......x.......x.", "", ""}, {2, 6, "x.....x...x..x..", "00000000003007a0", ""}, {2, 7, "...X......x..-..", "0003000000300300", ""},
    {3, 3, "....-.......-...", "", ""}, {3, 5, "......-.........", "", ""}, {3, 7, "X..x......X.....", "5005000000300000", ""},
    {4, 0, "X...X...X...X...", "", ""}, {4, 1, "..........-.....", "", ""}, {4, 2, "....x.......x...", "", ""}, {4, 3, "-xx.-xx.-xx.-xxx", "", ""}, {4, 4, "......x.......x.", "", ""}, {4, 5, "...-......-..-..", "", ""}, {4, 6, "x..x..x...x..x..", "00000000005003a0", ""}, {4, 7, "...X..-...x.....", "0005005000300000", ""},
    {5, 0, "X.......X.......", "", ""}, {5, 7, "X..x..X..x..X...", "0003005007000a00", ""}, {5, 4, "..............X.", "", ""}};
const Bar TUNE_D[] = {
    {0, 0, "X.....x...X.....", "", ""}, {0, 1, "....X.......X...", "", ""}, {0, 3, "x.xxx.xxx.xxx.xx", "", ""},
    {1, 0, "X..x..x...X.....", "", ""}, {1, 1, "....X.......X...", "", ""}, {1, 3, "x.xxx.xxx.xxx.xx", "", ""}, {1, 5, "..x..x..x...x...", "", ""}, {1, 6, "X.xx..X...xx..x.", "000c000000070050", ""},
    {2, 0, "X..x..x...X..x..", "", ""}, {2, 1, "....X..-....X...", "", ""}, {2, 2, "............X...", "", ""}, {2, 3, "x-xxx-xxx-xxx-xx", "", ""}, {2, 4, "..............x.", "", ""}, {2, 5, "..x..x..x...x...", "", ""}, {2, 6, "X.xxx.X..xxx.xx.", "000c0000003c0750", "...........s...."}, {2, 7, "x.....x.........", "0000003000000000", ""},
    {3, 1, "....X.......X...", "", ""}, {3, 5, "x.x..x..x.x..x..", "", ""}, {3, 7, "X.....X...X.....", "0000003000500000", ""},
    {4, 0, "X..x..x...X..x.x", "", ""}, {4, 1, "....X..-.-..X..-", "", ""}, {4, 2, "....X.......X...", "", ""}, {4, 3, "xxxxxxxxxxxxxxxx", "", ""}, {4, 4, "......x.......x.", "", ""}, {4, 5, "x.x..x..x.x..x..", "", ""}, {4, 6, "XxXx..XxX.xXx.Xx", "0c0c000c003c07a5", ".s.....s...s...."}, {4, 7, "x.....x...x.....", "0000003000500000", ""},
    {5, 0, "X..x..x.X.x.XXX.", "", ""}, {5, 1, "....X.....X.xxxX", "", ""}, {5, 6, "X.xx..X...XXXXXX", "000c0000000357ac", "..........sssss."}};

int tuneLen(int t) { return t == 0 ? 28 : t == 1 ? 27 : t == 2 ? 28 : 30; }
int noteOf(int c) { return c >= 97 ? c - 87 : c - 48; }
void subLoad(int t) {
  const bool on = Q.playing;
  const num vol = Q.volume;
  Song s;
  for (int k = 0; k < 40; k++) {
    Bar b;
    if (t == 0 && k < tuneLen(0)) b = TUNE_A[k];
    else if (t == 1 && k < tuneLen(1)) b = TUNE_B[k];
    else if (t == 2 && k < tuneLen(2)) b = TUNE_C[k];
    else if (t == 3 && k < tuneLen(3)) b = TUNE_D[k];
    else break;
    for (int i = 0; i < STEPS; i++) {
      Step &q = s.pat[b.pat][b.trk][i];
      const int c = ord(b.hits, i);
      q.vel = c == 45 ? 1 : c == 120 ? 2 : c == 88 ? 3 : 0;
      if (len(b.notes)) q.note = noteOf(ord(b.notes, i));
      if (len(b.ties)) q.slide = ord(b.ties, i) == 115;
    }
  }
  //                level tune decay tone pan send
  const num T[] = {.90, 0, .42, .45, 0, 0,     .62, 0, .40, .55, -.05, .12, .62, 0, .38, .50, .08, .22, .46, 0, .30, .55, .22, .04, .46, 0, .34, .50, -.18, .10, .50, 0, .45, .55, -.38, .30, .66, 0, .42, .40, 0, .16, .52, 0, .36, .42, .10, .55,
                   .90, -1, .50, .62, 0, .03,  .60, 0, .34, .70, 0, .10,    .62, 0, .30, .62, 0, .18,   .46, 0, .20, .74, .42, .03,  .48, 0, .28, .66, -.36, .10,  .52, 3, .40, .70, .4, .24,  .70, 0, .30, .46, 0, .10, .46, 0, .50, .46, 0, .5,
                   .82, 0, .52, .26, 0, 0,     .46, 0, .30, .40, .1, .3,    .54, 0, .40, .50, .14, .42,  .52, 0, .26, .66, .42, .16, .50, 0, .40, .60, -.42, .26,   .36, -2, .5, .4, -.5, .6,   .66, 0, .50, .16, 0, .04, .78, 0, .52, .46, 0, .74,
                   .84, 0, .54, .54, 0, .02,   .74, 0, .36, .68, 0, .18,    .56, 0, .34, .5, .1, .22,   .52, 0, .22, .70, .40, .04, .42, 0, .36, .5, -.2, .1,   .40, 0, .34, .5, .42, .26,  .76, 0, .36, .50, 0, .14, .56, 0, .3, .56, -.1, .46};
  const int kit[] = {1, 1, 1, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 1};
  //                bpm swing drive reso pump echo room root
  const num G_[] = {133, .10, .34, .46, .55, .30, .20, 33, 138, .0, .48, .56, .62, .22, .16, 31, 122, .16, .40, .20, .62, .55, .42, 29, 128, .06, .36, .42, .30, .28, .24, 32};
  for (int i = 0; i < TRACKS; i++) {
    Trk &k = s.trk[i];
    const int a = (t * TRACKS + i) * 6;
    k.level = T[a];
    k.tune = T[a + 1];
    k.decay = T[a + 2];
    k.tone = T[a + 3];
    k.pan = T[a + 4];
    k.send = T[a + 5];
    k.kit = kit[t * TRACKS + i];
  }
  s.bpm = G_[t * 8];
  s.swing = G_[t * 8 + 1];
  s.drive = G_[t * 8 + 2];
  s.reso = G_[t * 8 + 3];
  s.pump = G_[t * 8 + 4];
  s.echo = G_[t * 8 + 5];
  s.room = G_[t * 8 + 6];
  s.root = int(G_[t * 8 + 7]);
  const int chain[] = {0, 1, 1, 2, 2, 2, 4, 4, 3, 3, 1, 2, 4, 4, 4, 5};
  for (int i = 0; i < CHAIN; i++) s.chain[i] = chain[i];
  s.chainN = 16;
  s.follow = true;
  s.cue = 2;
  s.playing = on;
  s.volume = vol;
  Q = s;
  D.tune = t;
  D.title = TUNE_NAME[t];
}
void subMake() {
  if (D.made) return;
  D.made = true;
  subLoad(0);
}
void subPost() {
  subMake();
  synth().post(Q);
}
int patNow() { return synth().step() >= 0 && Q.follow ? idiv(synth().step(), STEPS) : Q.cue; }
void playStop() {
  Q.playing = !Q.playing;
  subPost();
}
void subWidget(num x, num y, num w, num h) {
  subMake();
  glassPanel(x, y, w, h, 26);
  const int st = synth().step();
  for (int t = 0; t < 8; t++)
    for (int i = 0; i < 16; i++) {
      const bool on = Q.pat[patNow()][t][i].vel > 0;
      const bool now = st >= 0 && st % STEPS == i;
      rr(x + 18 + i * 10.7, y + 18 + t * 10.7, 8, 8, 2.4, on ? TRK_C[t] : WHITE, on ? (now ? 1 : .80) : now ? .28 : .08);
    }
  disc(x + w - 36, y + h - 34, 21, PINE);
  if (Q.playing) {
    rr(x + w - 43, y + h - 43, 5, 18, 2, INK);
    rr(x + w - 34, y + h - 43, 5, 18, 2, INK);
  } else
    tri(x + w - 42, y + h - 44, x + w - 42, y + h - 24, x + w - 26, y + h - 34, INK);
  txt("Sublevel", x + 18, y + h - 42, 16, 12, PAPER);
  txt(fitTxt(D.title, 13.5, 112), x + 18, y + h - 22, 13.5, 10, MUTE);
  if (tap(x + w - 64, y + h - 62, 60, 60)) {
    playStop();
    blip(BL_TAP);
  } else if (tap(x, y, w, h)) {
    blip(BL_OPEN);
    S.act = A_SUB;
  }
}
void mutate() {  // a few notes change; the kick keeps its feet
  const int p = Q.cue;
  for (int k = 0; k < 7; k++) {
    const int t = 1 + int(rnd() * 7), i = int(rnd() * 16);
    Step &s = Q.pat[p][t][i];
    if (t >= V_ACID) {
      const int scale[] = {0, 0, 3, 5, 7, 10, 12, 15};
      s.note = scale[int(rnd() * 8)];
      if (rnd() < .5) s.vel = s.vel ? 0 : 1 + int(rnd() * 3);
      s.slide = t == V_ACID && rnd() < .25;
    } else if (t == V_CLAP || t == V_SNARE) {
      if (i % 4 != 0) s.vel = s.vel ? 0 : 1;
    } else
      s.vel = s.vel ? 0 : 1 + int(rnd() * 2);
  }
}
void padTile(num x, num y, num w, num h, int c, bool on, num glow_ = 0) {
  rr(x, y, w, h, 5, on ? c : 0x322f3b);
  if (on) grad(x, y, w, h * .5, 5, WHITE, WHITE, .14);
  if (glow_ > 0) rr(x, y, w, h, 5, WHITE, glow_);
}
void subDraw() {
  subMake();
  if (hasKey(KEY_A)) playStop();
  bool dirty = false;
  grad(0, 0, 720, 840, 0, 0x211f28, 0x121116);
  const int st = synth().step(), pat = Q.cue, playPat = st >= 0 ? idiv(st, STEPS) : -1, col = st >= 0 ? st % STEPS : -1;
  if (st != D.prev) {
    if (st >= 0)
      for (int t = 0; t < 8; t++)
        if (Q.pat[playPat][t][col].vel > 0 && !Q.trk[t].mute) D.pop[t] = 1;
    D.prev = st;
  }
  for (int t = 0; t < 8; t++) D.pop[t] = damp(D.pop[t], 0, 9, dtNow);
  // ---- transport
  {
    const bool d = held(16, 52, 60, 48);
    grad(16, 52, 60, 48, 12, Q.playing ? 0x62d884 : 0xffc23c, Q.playing ? 0x2f9c55 : 0xe08a14, d ? .8 : 1);
    if (Q.playing) rr(37, 67, 18, 18, 3, INK);
    else tri(38, 64, 38, 88, 60, 76, INK);
    if (tap(16, 52, 60, 48)) {
      Q.playing = !Q.playing;
      dirty = true;
    }
    rr(84, 52, 206, 48, 12, 0x0c0b10);
    txt(fitTxt(D.title, 18, 126), 187, 69, 18, 12, PINE, 0);
    txt(Q.follow ? "song" : "loop", 187, 89, 12.5, 11, MUTE, 0);
    txt("\210", 102, 76, 17, 14, PAPER, 0);
    txt("\207", 272, 76, 17, 14, PAPER, 0);
    const int go = tap(84, 52, 46, 48) ? 3 : tap(244, 52, 46, 48) ? 1 : 0;
    if (go) {
      subLoad((D.tune + go) % 4);
      dirty = true;
      blip(BL_TAP);
    }
    rr(298, 52, 124, 48, 12, 0x0c0b10);
    if (held(298, 52, 124, 48) && !P.hit && P.dy != 0) {
      Q.bpm = clamp(Q.bpm - P.dy * .3, 60, 200);
      dirty = true;
    }
    txt(str(int(Q.bpm + .5)), 360, 71, 26, 12, PAPER, 0);
    txt("BPM  drag", 360, 90, 11.5, 11, MUTE, 0);
    if (tap(298, 52, 32, 48)) {
      Q.bpm = fmax(60, floor(Q.bpm + .5) - 1);
      dirty = true;
    }
    if (tap(390, 52, 32, 48)) {
      Q.bpm = fmin(200, floor(Q.bpm + .5) + 1);
      dirty = true;
    }
    txt("\206", 312, 71, 18, 12, MUTE, 0);
    txt("+", 408, 71, 18, 12, MUTE, 0);
    if (button(430, 52, 74, 48, Q.follow ? "SONG" : "LOOP", Q.follow ? 0x4f9cff : 0x3a3745, Q.follow ? INK : PAPER, 14, 12)) {
      Q.follow = !Q.follow;
      dirty = true;
    }
    if (button(510, 52, 90, 48, "MUTATE", 0x5a3fb0, PAPER, 14, 12)) {
      mutate();
      dirty = true;
    }
    if (button(606, 52, 98, 48, "CLEAR " + sub("ABCDEFGH", pat, 1), 0x3a3745, PAPER, 14, 12)) {
      for (int t = 0; t < TRACKS; t++)
        for (int i = 0; i < STEPS; i++) Q.pat[pat][t][i] = Step();
      dirty = true;
    }
  }
  // ---- the song: sixteen links of the chain, over the steps
  const num gx = 130, gw = 36;
  txt("CHAIN", 24, 120, 12.5, 13, MUTE);
  for (int i = 0; i < CHAIN; i++) {
    const num x = gx + i * gw;
    const bool on = i < Q.chainN;
    rr(x, 108, gw - 4, 24, 6, on ? 0x3d3a48 : 0x1c1a22);
    if (on) txt(sub("ABCDEFGH", Q.chain[i], 1), x + 16, 120, 14, 13, Q.follow ? PAPER : MUTE, 0);
    if (tap(x, 106, gw - 4, 28)) {  // choose the pattern in hand; again on the same one ends the chain there
      if (i >= Q.chainN) {
        for (int k = Q.chainN; k <= i; k++) Q.chain[k] = pat;
        Q.chainN = i + 1;
      } else if (Q.chain[i] == pat && i > 0 && i == Q.chainN - 1) Q.chainN = i;
      else Q.chain[i] = pat;
      dirty = true;
      blip(BL_KEY);
    }
  }
  // ---- the grid
  const num gy = 140, gh = 36;
  if (!P.down) D.paint = false;
  for (int t = 0; t < TRACKS; t++) {
    const num y = gy + t * gh;
    const bool sel = D.sel == t;
    if (sel) rr(12, y - 1, 696, gh - 1, 8, WHITE, .07);
    rr(16, y + 3, 6, gh - 9, 3, TRK_C[t], Q.trk[t].mute ? .3 : 1);
    if (D.pop[t] > .02) glow(19, y + gh * .5, 24, TRK_C[t], D.pop[t]);
    txt(TRK_NAME[t], 30, y + 16, 13.5, sel ? 14 : 12, Q.trk[t].mute ? 0x6a6676 : PAPER);
    if (tap(12, y, 80, gh)) {
      D.sel = t;
      blip(BL_N + t);
    }
    rr(96, y + 7, 26, 20, 6, Q.trk[t].mute ? STOP : 0x322f3b);
    txt("M", 109, y + 17, 12, 14, Q.trk[t].mute ? WHITE : MUTE, 0);
    if (tap(94, y + 2, 32, gh - 4)) {
      Q.trk[t].mute = !Q.trk[t].mute;
      dirty = true;
    }
    for (int i = 0; i < STEPS; i++) {
      const num x = gx + i * gw;
      Step &s = Q.pat[pat][t][i];
      const bool now = i == col && playPat == pat;
      padTile(x, y + 2, gw - 4, gh - 6, s.vel == 1 ? mix(0x322f3b, TRK_C[t], .5) : TRK_C[t], s.vel > 0, now ? (s.vel ? .5 : .16) : 0);
      if (!s.vel && idiv(i, 4) % 2 == 0) rr(x, y + 2, gw - 4, gh - 6, 5, WHITE, .035);
      if (s.vel == 3) disc(x + gw - 10, y + 9, 2.4, WHITE);
      if (s.slide && s.vel) ln(x + 6, y + gh - 10, x + gw + 2, y + gh - 10, 3, WHITE, .8);
      if (uiOn && P.down && within(P.x, P.y, x, y, gw, gh) && within(P.sx, P.sy, gx, gy, gw * 16, gh * 8)) {
        if (!D.paint) {  // the first one decides what the rest of the stroke does
          D.paint = true;
          D.brush = s.vel ? 0 : i % 4 == 0 ? 3 : 2;
          D.lane = t;
        }
        if (t == D.lane && (s.vel > 0) != (D.brush > 0)) {
          s.vel = D.brush;
          D.sel = t;
          dirty = true;
          if (D.brush && !Q.playing) blip(BL_N + t);
        }
      }
    }
  }
  for (int i = 1; i < 4; i++) ln(gx + i * 4 * gw - 2, gy + 2, gx + i * 4 * gw - 2, gy + gh * 8 - 4, 1, WHITE, .16);
  // ---- patterns
  const num py = 434;
  for (int i = 0; i < PATTERNS; i++) {
    const num x = 16 + i * 60;
    const bool on = pat == i, live = playPat == i;
    if (button(x, py, 54, 36, sub("ABCDEFGH", i, 1), on ? PINE : 0x322f3b, on ? INK : PAPER, 18, 10)) {
      if (D.copy >= 0 && D.copy != i) {
        for (int t = 0; t < TRACKS; t++)
          for (int k = 0; k < STEPS; k++) Q.pat[i][t][k] = cp(Q.pat[D.copy][t][k]);
        say("Pattern copied");
      }
      D.copy = -1;
      Q.cue = i;
      dirty = true;
    }
    if (live) rr(x + 12, py + 30, 30, 3, 1.5, LEAF);
  }
  if (button(500, py, 92, 36, D.copy >= 0 ? "to\217" : "COPY", D.copy >= 0 ? LEAF : 0x3a3745, D.copy >= 0 ? INK : PAPER, 14, 10)) D.copy = D.copy >= 0 ? -1 : pat;
  if (button(598, py, 106, 36, "REC PADS", D.rec ? STOP : 0x3a3745, PAPER, 14, 10)) D.rec = !D.rec;
  // ---- the chosen track: loudness of each hit, or its notes
  const int t = D.sel;
  Trk &k = Q.trk[t];
  const bool notes = t >= V_ACID;
  const num ly = 480, lh = 84;
  txt(TRK_NAME[t], 24, ly + 14, 16, 14, TRK_C[t]);
  const Str kits = t == V_ACID ? (k.kit ? Str("SQUARE") : Str("SAW")) : t == V_STAB ? (k.kit ? Str("GLASS") : Str("ANALOG")) : k.kit ? Str("909") : Str("808");
  if (button(20, ly + 28, 98, 28, kits, 0x4a4656, PAPER, 15, 9)) {
    k.kit = 1 - k.kit;
    dirty = true;
    blip(BL_N + t);
  }
  txt(notes ? "drag notes" : "drag loudness", 24, ly + 70, 12, 10, MUTE);
  rr(gx - 4, ly, gw * 16 + 4, lh, 8, 0x0c0b10);
  if (notes)
    for (int i = 0; i < 3; i++) ln(gx, ly + lh - 6 - i * 36, gx + gw * 16 - 6, ly + lh - 6 - i * 36, 1, WHITE, .10);
  for (int i = 0; i < STEPS; i++) {
    Step &s = Q.pat[pat][t][i];
    const num x = gx + i * gw;
    if (uiOn && P.down && within(P.sx, P.sy, gx, ly, gw * 16, lh) && P.x >= x && P.x < x + gw) {
      const num v = sat((ly + lh - 6 - P.y) / (lh - 12));
      if (notes) {
        const int n = int(v * 24 + .5);
        if (n != s.note || !s.vel) {
          s.note = n;
          if (!s.vel) s.vel = 2;
          dirty = true;
          if (!Q.playing) blip(BL_N + t, 1 + n / 100.0);
        }
      } else {
        const int n = v < .08 ? 0 : v < .42 ? 1 : v < .76 ? 2 : 3;
        if (n != s.vel) {
          s.vel = n;
          dirty = true;
        }
      }
    }
    if (notes) {
      const num y = ly + lh - 9 - s.note * 3.0;
      if (s.vel) {
        rr(x, y - 4, gw - 4, 9, 4, TRK_C[t], s.vel == 1 ? .55 : 1);
        if (s.vel == 3) rr(x, y - 4, gw - 4, 9, 4, WHITE, .35);
        txt(NOTE[(Q.root + s.note) % 12], x + 16, s.note > 18 ? y + 13 : y - 12, 11.5, 12, PAPER, 0, .9);
      }
      if (s.slide && s.vel) ln(x + gw - 8, y, x + gw + 4, y, 3, WHITE);
    } else if (s.vel) rr(x, ly + lh - 6 - s.vel * 24, gw - 4, s.vel * 24, 4, TRK_C[t], .5 + s.vel * .16);
    if (i == col && playPat == pat) rr(x, ly, gw - 4, lh, 4, WHITE, .08);
  }
  // ---- its knobs, and the ones for everything
  const num ky = 602;
  const num a0 = k.level, a1 = k.tune, a2 = k.decay, a3 = k.tone, a4 = k.pan, a5 = k.send;
  k.level = knob(k.level, 48, ky, 23, "LEVEL", TRK_C[t], 0);
  k.tune = knob((k.tune + 12) / 24, 114, ky, 23, "TUNE", TRK_C[t]) * 24 - 12;
  if (fabs(k.tune) < .35) k.tune = 0;
  k.decay = knob(k.decay, 180, ky, 23, "DECAY", TRK_C[t], 0);
  k.tone = knob(k.tone, 246, ky, 23, "TONE", TRK_C[t], 0);
  k.pan = knob((k.pan + 1) * .5, 312, ky, 23, "PAN", TRK_C[t]) * 2 - 1;
  k.send = knob(k.send, 378, ky, 23, "SEND", TRK_C[t], 0);
  if (a0 != k.level || fabs(a1 - k.tune) > 1e-9 || a2 != k.decay || a3 != k.tone || fabs(a4 - k.pan) > 1e-9 || a5 != k.send) dirty = true;
  if (t == V_ACID) {
    const num r0 = Q.reso;
    Q.reso = knob(Q.reso, 444, ky, 23, "RESO", 0x9fe0ff, 0);
    if (r0 != Q.reso) dirty = true;
    if (button(484, ky - 18, 104, 36, "SLIDES", 0x34506e, PAPER, 14, 10)) {
      for (int i = 0; i < STEPS; i++) Q.pat[pat][t][i].slide = Q.pat[pat][t][i].vel > 0 && rnd() < .3;
      dirty = true;
    }
  } else
    for (int i = 0; i < 8; i++) {  // meters
      const num v = sat(synth().meter(i) * 1.1);
      rr(440 + i * 18, ky - 24, 12, 52, 4, 0x0c0b10);
      rr(440 + i * 18, ky + 28 - 52 * v, 12, fmax(3, 52 * v), 4, TRK_C[i]);
    }
  rr(608, ky - 27, 96, 32, 10, 0x322f3b);
  txt("ROOT " + NOTE[Q.root % 12], 656, ky - 11, 14.5, 13, PAPER, 0);
  if (tap(608, ky - 27, 48, 32)) {
    Q.root = imax(24, Q.root - 1);
    dirty = true;
  }
  if (tap(656, ky - 27, 48, 32)) {
    Q.root = imin(45, Q.root + 1);
    dirty = true;
  }
  if (button(608, ky + 10, 96, 28, "808 / 909", 0x4a4656, PAPER, 13, 9)) {  // the whole kit
    const int n = 1 - Q.trk[0].kit;
    for (int i = 0; i < V_ACID; i++) Q.trk[i].kit = n;
    dirty = true;
    say(n ? "The 909 side: snap and grit" : "The 808 side: boom and air");
  }
  // ---- the bottom row: filter pad, master, pads
  const num by = 656, bh = 150;
  rr(16, by, 190, bh, 14, 0x0c0b10);
  if (held(16, by, 190, bh)) {
    Q.cut = clamp((P.x - 24) / 174, 0, 1);
    D.xy = clamp((by + bh - 8 - P.y) / (bh - 16), 0, 1);
    Q.echo = D.xy;
    dirty = true;
  } else if (D.xy > 0 || fabs(Q.cut - .5) > .001) {
    if (P.up && within(P.sx, P.sy, 16, by, 190, bh)) {  // letting go brings it back
      Q.cut = .5;
      dirty = true;
      D.xy = 0;
    }
  }
  for (int i = 0; i < 9; i++)
    for (int j = 0; j < 7; j++) {
      const num x = 28 + i * 20.8, y = by + 14 + j * 20.3, d = hypot(x - (24 + Q.cut * 174), y - (by + bh - 8 - Q.echo * (bh - 16)));
      disc(x, y, 1.6 + 3.4 * exp(-d * d / 900) * (1 + S.energy), mix(0x4a4656, PINE, exp(-d * d / 2200)));
    }
  ring(24 + Q.cut * 174, by + bh - 8 - Q.echo * (bh - 16), 10, 3, PAPER);
  txt(Q.cut < .49 ? "LOW PASS" : Q.cut > .51 ? "HIGH PASS" : "FILTER", 111, by + bh - 13, 12, 13, PAPER, 0, .8);
  txt("ECHO", 28, by + 16, 11, 13, PAPER, -1, .6);
  const num m0 = Q.drive, m1 = Q.pump, m2 = Q.echo, m3 = Q.room, m4 = Q.swing, m5 = Q.volume;
  Q.drive = knob(Q.drive, 244, by + 28, 23, "DRIVE", PINE, 0);
  Q.pump = knob(Q.pump, 310, by + 28, 23, "PUMP", PINE, 0);
  Q.echo = knob(Q.echo, 376, by + 28, 23, "ECHO", PINE, 0);
  Q.room = knob(Q.room, 244, by + 104, 23, "ROOM", PINE, 0);
  Q.swing = knob(Q.swing, 310, by + 104, 23, "SWING", PINE, 0);
  Q.volume = knob(Q.volume, 376, by + 104, 23, "VOLUME", LEAF, 0);
  if (m0 != Q.drive || m1 != Q.pump || m2 != Q.echo || m3 != Q.room || m4 != Q.swing || m5 != Q.volume) dirty = true;
  for (int i = 0; i < 8; i++) {
    const num x = 420 + (i % 4) * 72, y = by + idiv(i, 4) * 77, h = 71;
    const bool d = held(x, y, 66, h);
    grad(x, y, 66, h, 12, mix(0x3a3745, TRK_C[i], d ? 1 : .30 + .7 * D.pop[i]), mix(0x24222b, TRK_C[i], d ? .9 : .14 + .6 * D.pop[i]));
    edge(x, y, 66, h, 12, 1, WHITE, .16);
    txt(TRK_NAME[i], x + 33, y + h - 14, 12, 13, PAPER, 0);
    if (struck(x, y, 66, h)) {
      blip(BL_N + i);
      D.pop[i] = 1;
      if (D.rec && col >= 0) {
        Step &s = Q.pat[playPat][i][col];
        s.vel = 2;
        dirty = true;
      }
    }
  }
  if (dirty) subPost();
}
bool subGive(Item &it) {
  subMake();
  it.kind = IT_BEAT;
  it.tint = 0xff8a4a;
  it.name = D.title + " " + sub("ABCDEFGH", Q.cue, 1);
  it.a = int(Q.bpm + .5);
  Str d;
  num top = 0;
  for (int i = 0; i < STEPS; i++) {
    num v = 0;
    for (int t = 0; t < TRACKS; t++) {
      const Step &s = Q.pat[Q.cue][t][i];
      v += s.vel * (t == 0 ? 1.5 : t > 5 ? 1 : .6);
      d += str(s.vel) + chr(97 + s.note) + (s.slide ? "s" : ".");
    }
    it.loop[i] = v;
    top = fmax(top, v);
  }
  for (int i = 0; i < 16; i++) it.loop[i] = fmax(.06, it.loop[i] / fmax(1, top));
  it.data = d;
  return top > 0;
}
Str subTake(const Item &it) {
  subMake();
  const int p = Q.cue;
  Str r;
  if (it.kind == IT_NUMBER) {
    num v = fabs(savedNumber(it.data));
    if (v < 1e-9) v = 120;
    while (v < 60) v *= 2;
    while (v > 200) v /= 2;
    Q.bpm = v;
    r = it.name + " makes " + fix(v, 1) + " BPM";
  } else if (it.kind == IT_BEAT && len(it.data) >= STEPS * TRACKS * 3) {
    for (int i = 0; i < STEPS; i++)
      for (int t = 0; t < TRACKS; t++) {
        const int k = (i * TRACKS + t) * 3;
        Step &s = Q.pat[p][t][i];
        s.vel = int(clamp(ord(it.data, k) - 48, 0, 3));
        s.note = int(clamp(ord(it.data, k + 1) - 97, 0, 24));
        s.slide = ord(it.data, k + 2) == 115;
      }
    r = "Pattern " + sub("ABCDEFGH", p, 1) + " is now " + it.name;
  } else {  // anything else is heard as a bassline in a minor scale
    const int scale[] = {0, 3, 5, 7, 10, 12, 15, 17, 19};
    num mean = 0;
    for (int i = 0; i < 16; i++) mean += it.loop[i] / 16;
    for (int i = 0; i < 16; i++) {
      const num v = it.loop[i];
      Step &s = Q.pat[p][V_ACID][i];
      s.note = scale[int(clamp(v * 8.99, 0, 8))];
      s.vel = v > mean * 1.35 ? 3 : v > mean * .62 || i % 4 == 2 ? 2 : 0;
      s.slide = i < 15 && fabs(it.loop[i + 1] - v) > .22 && s.vel > 0;
    }
    D.sel = V_ACID;
    r = "A bassline from " + it.name;
  }
  subPost();
  return r;
}
// ============================================================================
//  WALLS, the page of The Strip, and Read Me.
// ============================================================================
void wallsDraw() {
  wallpaper(0, 0, 720, 840);
  rr(0, 0, 720, 840, 0, 0x0a0910, .62);
  txt("Walls", 34, 84, 34, 12, PAPER);
  txt("Grown by the phone, never the same twice", 34, 116, 15, 10, PAPER, -1, .75);
  const num was = tS, wx = tX, wy = tY;
  for (int i = 0; i < 6; i++) {
    const num x = 34 + (i % 3) * 222, y = 140 + idiv(i, 3) * 232, w = 208, h = 176;
    const bool on = S.wall == i;
    shade(x, y + 6, w, h, 18, 14, BLACK, .5);
    tX = wx + (x + w * .5 - 360 * w / 720.0) * was;
    tY = wy + (y + h * .5 - 420 * w / 720.0) * was;
    tS = was * w / 720;
    const num v0 = (840 - h / (w / 720.0)) * .5;
    wall(i, S.wallT + i * 40, i == 5 ? hourNow() : S.react ? S.energy : 0, PAL_A[S.pal], PAL_B[S.pal], 0, v0, 720, 840 - 2 * v0);
    tS = was;
    tX = wx;
    tY = wy;
    edge(x, y, w, h, 4, on ? 4 : 1, on ? PINE : WHITE, on ? 1 : .3);
    if (on) {
      disc(x + w - 20, y + 20, 13, PINE);
      txt("\221", x + w - 20, y + 20, 17, 16, INK, 0);
    }
    txt(WALL_NAME[i], x + 2, y + h + 17, 16, 12.5, PAPER);
    txt(fitTxt(WALL_WHAT[i], 12.5, w), x + 2, y + h + 37, 12.5, 10, PAPER, -1, .65);
    if (tap(x, y, w, h + 44)) {
      S.wall = i;
      blip(BL_TAP);
    }
  }
  txt("Colours", 34, 628, 17, 12.5, PAPER);
  for (int i = 0; i < 6; i++) {
    const num x = 34 + i * 111, y = 646;
    grad(x, y, 98, 42, 21, PAL_A[i], PAL_B[i]);
    edge(x, y, 98, 42, 21, S.pal == i ? 3.5 : 1, S.pal == i ? WHITE : WHITE, S.pal == i ? 1 : .3);
    txt(PAL_NAME[i], x + 49, y + 21, 14, 13, INK, 0, .8);
    if (tap(x, y, 98, 42)) {
      S.pal = i;
      blip(BL_TAP);
    }
  }
  txt("Speed", 34, 728, 17, 12.5, PAPER);
  S.speed = slider(S.speed / 3, 110, 728, 250, PINE) * 3;
  if (chip(400, 710, 286, 36, S.react ? "Moves with the music" : "Keeps its own time", S.react)) S.react = !S.react;
  txt("Six drawings, six palettes. Take a loop from The Strip and it picks one for you.", 34, 780, 14, 10, PAPER, -1, .7);
}
Scroll stripRoll;
int stripSel = -1;
const Str PATHS[] = {"photo  \207  bassline, garden, race, tempo", "beat  \207  garden, race course, a letter", "place  \207  bassline, garden, a letter", "number  \207  tempo, a race, a place", "drive  \207  bassline, hedges, a sum", "slither  \207  drum line, a race, a letter"};
void stripDraw() {
  grad(0, 0, 720, 840, 0, 0x17131f, 0x07060a);
  glow(360, 230, 420, len(strip) ? last(strip).tint : 0x6a48d0, .28);
  if (stripSel >= len(strip)) stripSel = len(strip) - 1;
  if (stripSel < 0 && len(strip)) stripSel = len(strip) - 1;
  Item none;
  const bool any = stripSel >= 0;
  ribbon3(360, 226, 100, S.t * .7, any ? strip[stripSel] : none, any);
  txt("The Strip", 360, 66, 30, 13, PAPER, 0);
  txt(any ? strip[stripSel].name : Str("One side. No other app."), 360, 392, 22, 12, any ? strip[stripSel].tint : PAPER, 0);
  txt(any ? "a " + ITEM_NAME[strip[stripSel].kind] + ", as sixteen steps" : Str("Nothing on it yet"), 360, 418, 15, 10, MUTE, 0);
  for (int i = 0; i < 8; i++) {
    const num x = 24 + (i % 4) * 170, y = 444 + idiv(i, 4) * 92;
    const bool has = i < len(strip), on = has && i == stripSel;
    rr(x, y, 162, 84, 16, on ? strip[i].tint : WHITE, on ? .24 : .07);
    edge(x, y, 162, 84, 16, on ? 2 : 1, on ? strip[i].tint : WHITE, on ? 1 : .12);
    if (!has) {
      txt("free", x + 81, y + 42, 14, 10, 0x5a5664, 0);
      continue;
    }
    loopArt(strip[i], x + 12, y + 10, 138, 38);
    txt(fitTxt(strip[i].name, 14, 142), x + 81, y + 66, 14, 11, PAPER, 0);
    if (tap(x, y, 162, 84)) {
      stripSel = i;
      blip(BL_STRIP, .6);
    }
  }
  if (any) {
    // where to: open an app with this in hand
    const int to[] = {A_SUB, A_SNAKE, A_MINI, A_MAPS, A_MAIL, A_CALC, A_WALLS};
    txt("Give it to", 34, 652, 16, 12, PAPER);
    for (int i = 0; i < 7; i++) {
      const num x = 34 + i * 84;
      iconArt(to[i], x, 670, 64);
      if (tap(x - 6, 664, 78, 84)) {
        const Item it = cp(strip[stripSel]);
        openApp(to[i]);
        say(takeNow(it));
        return;
      }
    }
    if (button(622, 676, 78, 52, "Drop", 0x3a2430, 0xff9aa8, 15, 16)) cut(strip, stripSel);
  } else {
    for (int i = 0; i < 6; i++) txt(PATHS[i], 360, 650 + i * 21, 15, 10.5, PAPER, 0, .75);
  }
  txt("In any app, touch the turning band at the top to put things on or take them off", 360, 786, 13.5, 10, MUTE, 0);
}
const Str GUIDE[] = {
    "#The special feature: The Strip", "Phones are full of walls. A photo lives in one app, a beat in another, and between them there is a clipboard that remembers one thing and understands none of it.",
    "A Moebius strip has only one side. Start drawing a line on the front and you end up on the back without crossing an edge. The Strip works the same way: whatever one app makes, every other app can use, and there is no app that is \"the other side\".",
    "Everything on it is kept as sixteen numbers between 0 and 1, plus what it was to begin with. Sixteen is a bar of music, the columns of a photo, the legs of a drive, the words of a sentence. So every app needs to learn only one thing, and ten apps get along in every combination.",
    "#Try this", "1. Take a photo. Touch the band at the top, then \"Put it on\". Open Sublevel, touch the band, tap the photo: that skyline is now a bassline.",
    "2. Put the pattern on, open Snake Cubed, take it: the beat grows as hedges.", "3. Work out 7 \204 19 in the Calculator and give it to Sublevel: 133 beats a minute.", "4. Drive round the block in Gridlock Mini, then mail the drive to Vic. He will have opinions.",
    "#The apps", "Gridlock Mini: an island city from above. Six jobs, traffic, police, a paint shop that asks nothing. Arrows or WASD, Space, Shift, Enter. Or the stick and the buttons.",
    "Snake Cubed: a garden on six sides. Up is always up in the picture. A whole pineapple is worth ten.", "Camera: live, with twelve pictures. If they cannot be saved, a yellow bar says so and why.",
    "OOrwell Maps: every street, the way there, turn by turn. Tap anywhere to go there.", "Mail: offline. Letters stay here. People answer.", "Calculator: brackets, functions, memory and a paper tape.",
    "Sublevel: eight voices of the 808 and 909 family, an acid line and chords, made up sample by sample. Space starts and stops.", "Walls: six wallpapers that are formulas, not films.",
    "#How it is made", "One set of sources. In a browser it runs as JavaScript, in GRIDLOCK '02 as C++. Both hand the same triangles to the same shader. No libraries, no images, no fonts, no samples, no network.", "Ominous Industries OS\200"};
const int GUIDE_N = 21;
Scroll guideRoll;
void guideDraw() {
  grad(0, 0, 720, 840, 0, 0xfbf5e6, 0xf3e9d0);
  rr(0, 0, 720, 44, 0, 0x3a3020);
  num y = 64 - guideRoll.y, h = 200;
  clip(0, 44, 720, 796);
  pineapple(92, y + 74, 130);
  txt("Read Me", 176, y + 50, 46, 13, INK);
  txt("Ominous Industries OS\200 for IFONE", 178, y + 92, 18, 10.5, 0x7a6a48);
  y += 160;
  for (int i = 0; i < GUIDE_N; i++) {
    const Str s = GUIDE[i];
    if (ord(s, 0) == 35) {
      y += 14;
      txt(sub(s, 1), 40, y + 18, 24, 13.5, 0xc2501c);
      y += 44;
      h += 58;
    } else {
      const num d = para(s, 40, y, 17.5, 10.3, 0x2c2618, 640, 26) + 12;
      y += d;
      h += d;
    }
  }
  unclip();
  scroll(guideRoll, 0, 44, 720, 796, h + 90);
  if (hasKey(KEY_DOWN)) guideRoll.y = guideRoll.y + 80;
  if (hasKey(KEY_UP)) guideRoll.y = fmax(0, guideRoll.y - 80);
  scrollBar(guideRoll, 712, 50, 760, h + 90);
}

// ============================================================================
//  Keeping things: one line of text for the host to store.
// ============================================================================
Str esc(const Str &s) {  // letters, digits and a few signs stay; the rest becomes %xx
  const Str hex = "0123456789abcdef";
  Str o;
  for (int i = 0; i < len(s); i++) {
    const int c = ord(s, i) & 255;
    if ((c >= 48 && c <= 57) || (c >= 65 && c <= 90) || (c >= 97 && c <= 122) || c == 46 || c == 45 || c == 95) o += sub(s, i, 1);
    else o += "%" + sub(hex, c >> 4, 1) + sub(hex, c & 15, 1);
  }
  return len(o) ? o : Str("%");
}
Str unesc(const Str &s) {
  const Str hex = "0123456789abcdef";
  Str o;
  for (int i = 0; i < len(s); i++) {
    if (ord(s, i) != 37) o += sub(s, i, 1);
    else if (i + 2 < len(s)) {
      o += chr(imax(0, find(hex, sub(s, i + 1, 1))) * 16 + imax(0, find(hex, sub(s, i + 2, 1))));
      i += 2;
    }
  }
  return o;
}
Vec<Str> words;
int wordAt = 0;
Str nextWord() {
  wordAt++;
  return wordAt <= len(words) ? words[wordAt - 1] : Str("0");
}
num nextNum() { return savedNumber(nextWord()); }
int nextInt(int lo, int hi) { return int(clamp(nextNum(), lo, hi)); }
Str itemText(const Item &it) {
  Str o = str(it.kind) + " " + str(it.tint) + " " + str(it.a) + " " + esc(it.name) + " " + esc(it.data) + " " + fix(it.x, 1) + " " + fix(it.z, 1);
  for (int i = 0; i < 16; i++) o += " " + fix(it.loop[i], 3);
  return o;
}
Item itemRead() {
  Item it;
  it.kind = nextInt(0, 7);
  it.tint = nextInt(0, 0xffffff);
  it.a = nextInt(-1000000000, 1000000000);
  it.name = sub(unesc(nextWord()), 0, 60);
  it.data = sub(unesc(nextWord()), 0, 1200);
  it.x = nextNum();
  it.z = nextNum();
  for (int i = 0; i < 16; i++) it.loop[i] = clamp(nextNum(), 0, 1);
  return it;
}
Str sysSave() {
  subMake();
  mailMake();
  Str o = "IFONE1 " + str(S.wall) + " " + str(S.pal) + " " + fix(S.speed, 2) + " " + (S.react ? "1" : "0");
  o += " " + str(M.cash) + " " + str(M.done) + " " + str(M.best) + " " + str(N.best) + " " + general(C.mem, 12) + " " + (C.deg ? "1" : "0");
  // the song
  o += " " + str(D.tune) + " " + esc(D.title) + " " + fix(Q.bpm, 2) + " " + fix(Q.swing, 3) + " " + fix(Q.drive, 3) + " " + fix(Q.reso, 3) + " " + fix(Q.pump, 3) + " " + fix(Q.echo, 3) + " " + fix(Q.room, 3) + " " + fix(Q.volume, 3) + " " + str(Q.root) + " " + str(Q.cue) + " " + (Q.follow ? "1" : "0") + " " + str(Q.chainN);
  for (int i = 0; i < CHAIN; i++) o += " " + str(Q.chain[i]);
  for (int t = 0; t < TRACKS; t++) {
    const Trk &k = Q.trk[t];
    o += " " + fix(k.level, 3) + " " + fix(k.tune, 2) + " " + fix(k.decay, 3) + " " + fix(k.tone, 3) + " " + fix(k.pan, 3) + " " + fix(k.send, 3) + " " + str(k.kit) + " " + (k.mute ? "1" : "0");
  }
  for (int p = 0; p < PATTERNS; p++) {
    Str q;
    for (int t = 0; t < TRACKS; t++)
      for (int i = 0; i < STEPS; i++) {
        const Step &s = Q.pat[p][t][i];
        q += chr(65 + s.vel * 2 + (s.slide ? 1 : 0)) + chr(97 + s.note);
      }
    o += " " + q;
  }
  o += " " + str(len(strip));
  for (const Item &it : strip) o += " " + itemText(it);
  const int n = imin(60, len(letters));
  o += " " + str(n);
  for (int i = 0; i < n; i++) {
    const Letter &l = letters[i];
    o += " " + str(l.box) + " " + str(l.who) + " " + (l.read ? "1" : "0") + " " + esc(l.subject) + " " + esc(l.text) + " " + esc(l.when) + " " + (l.has ? "1" : "0");
    if (l.has) o += " " + itemText(l.it);
  }
  return o + " END";
}
void sysLoad(const Str &s) {
  words.clear();
  wordAt = 0;
  int a = 0;
  while (a < len(s)) {
    int b = find(s, " ", a);
    if (b < 0) b = len(s);
    if (b > a) words.push_back(sub(s, a, b - a));
    a = b + 1;
  }
  if (nextWord() != "IFONE1" || last(words) != "END") return;  // cut short or somebody else's: start fresh
  subMake();
  mailMake();
  S.wall = nextInt(0, 5);
  S.pal = nextInt(0, 5);
  S.speed = clamp(nextNum(), 0, 3);
  S.react = nextInt(0, 1) > 0;
  M.cash = nextInt(0, 99999999);
  M.done = nextInt(0, JOB_N);
  M.best = nextInt(0, 99999999);
  N.best = nextInt(0, 999999);
  C.mem = nextNum();
  C.deg = nextInt(0, 1) > 0;
  D.tune = nextInt(0, 3);
  D.title = sub(unesc(nextWord()), 0, 40);
  Q.bpm = clamp(nextNum(), 60, 200);
  Q.swing = sat(nextNum());
  Q.drive = sat(nextNum());
  Q.reso = sat(nextNum());
  Q.pump = sat(nextNum());
  Q.echo = sat(nextNum());
  Q.room = sat(nextNum());
  Q.volume = sat(nextNum());
  Q.root = nextInt(24, 45);
  Q.cue = nextInt(0, PATTERNS - 1);
  Q.follow = nextInt(0, 1) > 0;
  Q.chainN = nextInt(1, CHAIN);
  for (int i = 0; i < CHAIN; i++) Q.chain[i] = nextInt(0, PATTERNS - 1);
  for (int t = 0; t < TRACKS; t++) {
    Trk &k = Q.trk[t];
    k.level = sat(nextNum());
    k.tune = clamp(nextNum(), -12, 12);
    k.decay = sat(nextNum());
    k.tone = sat(nextNum());
    k.pan = clamp(nextNum(), -1, 1);
    k.send = sat(nextNum());
    k.kit = nextInt(0, 1);
    k.mute = nextInt(0, 1) > 0;
  }
  for (int p = 0; p < PATTERNS; p++) {
    const Str q = nextWord();
    if (len(q) != TRACKS * STEPS * 2) continue;
    for (int t = 0; t < TRACKS; t++)
      for (int i = 0; i < STEPS; i++) {
        Step &c = Q.pat[p][t][i];
        const int v = int(clamp(ord(q, (t * STEPS + i) * 2) - 65, 0, 7));
        c.vel = v >> 1;
        c.slide = (v & 1) > 0;
        c.note = int(clamp(ord(q, (t * STEPS + i) * 2 + 1) - 97, 0, 24));
      }
  }
  strip.clear();
  const int ns = nextInt(0, 8);
  for (int i = 0; i < ns; i++) strip.push_back(itemRead());
  letters.clear();
  const int nl = nextInt(0, 60);
  for (int i = 0; i < nl; i++) {
    Letter l;
    l.box = nextInt(0, 3);
    l.who = nextInt(0, 7);
    l.read = nextInt(0, 1) > 0;
    l.subject = sub(unesc(nextWord()), 0, 80);
    l.text = sub(unesc(nextWord()), 0, 1200);
    l.when = sub(unesc(nextWord()), 0, 12);
    l.has = nextInt(0, 1) > 0;
    if (l.has) l.it = itemRead();
    letters.push_back(l);
  }
  subPost();
}
void sysBoot(int s) {
  seed(s);
  bakeFont();
  if (!len(dotZ)) bootMake();
  subPost();
}
void sysOpen(const Str &id) {
  if (!len(id)) {
    goHome();
    return;
  }
  for (int i = 0; i < A_N; i++)
    if (APP_ID[i] == id) openApp(i);
}
void sysPointer(int phase, num x, num y) {
  if (phase == 3) {  // the window lost the focus, or the phone was taken away: nothing half done may land later
    P.down = P.hit = P.up = P.drag = false;
    events.clear();
    clearKeys();
    wheelY = 0;
    return;
  }
  Ev e;
  e.phase = phase;
  e.x = x;
  e.y = y;
  if (len(events) < 200) events.push_back(e);
}
void sysKey(int code, bool down) {
  if (S.closing || code < 1 || code > 15) return;
  if (down && len(pressed) < 40) pressed.push_back(code);
  keyOn[code] = down;
}
void sysText(int c) {
  if (S.closing || c < 32 || len(typed) >= 200) return;
  if (c < 127) typed += chr(c);
  else if (S.app == A_CALC) {
    // The browser supplies Unicode code points. Convert familiar operators to keypad glyphs.
    // Keep an invalid token for unknown characters so two numbers cannot silently join.
    if (c == 0xd7 || c == 0xb7) typed += "*";
    else if (c == 0xf7) typed += "/";
    else if (c == 0x2212) typed += "-";
    else if (c == 0x3c0) typed += chr(0x8c);
    else if (c == 0x221a) typed += chr(0x8b);
    else typed += "?";
  }
}
// Closing apps still draw. Only the active editor can claim the keyboard.
bool editingText() { return (S.app == A_MAIL && B.writing) || (S.app == A_MAPS && G.search); }
bool sysWantsText() { return S.ready && !S.closing && (S.app == A_CALC || editingText()); }
bool sysWantsKeys() { return S.ready && S.app >= 0; }
// ---- the face it shows to the host -----------------------------------------
const Atlas &atlas() {
  bakeFont();
  return ATLAS;
}
const Str &shaderVS() { return VS; }
const Str &shaderFS() { return FS; }
void OS::boot(Host *h, int s) {
  H = h;
  sysBoot(s);
}
void OS::power(num u) { S.fold = clamp(u, 0, 1); }
void OS::pointer(int phase, num x, num y) { sysPointer(phase, x, y); }
void OS::wheel(num dy) { wheelY += dy; }
void OS::key(int code, bool down) { sysKey(code, down); }
void OS::text(char c) { sysText((uint8_t)c); }
void OS::tick(num dt) {
  sysTick(dt);
  if (wantClose) closeRequested = true;
  wantClose = false;
}
bool OS::ready() const { return S.ready; }
bool OS::wantsText() const { return sysWantsText(); }
bool OS::wantsKeys() const { return sysWantsKeys(); }
const Frame &OS::draw() {
  sysDraw();
  return F;
}
void OS::restore(const Shot &s) {
  if (s.slot >= 0 && s.slot < PHOTOS) addShot(s, 0);
}
void OS::open(const Str &app) { sysOpen(app); }
Str OS::save() const { return sysSave(); }
void OS::load(const Str &s) { sysLoad(s); }
}  // namespace IFone

// ---- IFONE. A two-leaf handset, drawn into the same picture as the live city. ----
namespace IFoneCase {
struct Body {
  struct Vertex { vec3 p,n,c; vec2 uv; float mat; };
  std::vector<Vertex> v;
  std::vector<uint32_t> i;
  uint32_t put(vec3 p, vec3 n, vec3 color, int material=4, vec2 uv={0,0}) {
    v.push_back({p,n,color,uv,(float)material});
    return (uint32_t)v.size()-1;
  }
  bool indexed = false;
  void tri(uint32_t a,uint32_t b,uint32_t c) {
    if (!indexed) i.insert(i.end(), {a, b, c});
  }
  void quad(uint32_t a,uint32_t b,uint32_t c,uint32_t d) {tri(a,b,c);tri(a,c,d);}
};

// Millimetres in the phone's frame. The right leaf is fixed in the right hand. The cover
// turns on a spindle slightly above the glass, leaving room for the two bezels when shut.
struct Chassis {
  Body &m;
  // A machined profile, with independent radii at the two ends of the folding display.
  void plate(float x0, float x1, float y0, float y1, float z0, float z1, float rl, float rr, float bevel, vec3 c, int surface,
             int back = -1, int edge = 0) {
    constexpr int steps = 10, sides = 4 * (steps + 1);
    const uint32_t first = (uint32_t)m.v.size();
    float ch = std::min(bevel, (z1 - z0) * .49f);
    for (int k = 0; k < 6; k++) {
      const bool top = k >= 3;
      const float a = PI * .25f * (k < 3 ? k - 2 : k - 3);
      float sa = sinf(a), ca = cosf(a), dd = ch * (1 - ca), z = (top ? z1 - ch : z0 + ch) + ch * sa;
      const int mat = k == 0 ? (back < 0 ? edge : back) : k == 5 ? surface : edge;
      for (int r = 0; r < 4; ++r) {
        const bool right = r == 0 || r == 3;
        float rad = right ? rr : rl, x = right ? x1 - rad : x0 + rad, y = r < 2 ? y1 - rad : y0 + rad;
        for (int s = 0; s <= steps; s++) {
          const float p = (r + s / (float)steps) * PI * .5f, cx = cosf(p), cy = sinf(p);
          float xx = x + (rad - dd) * cx, yy = y + (rad - dd) * cy;
          m.put({xx, yy, z}, {ca * cx, ca * cy, sa}, c, mat, {xx, yy});
        }
      }
    }
    for (int k = 0; k < 5; k++)
      for (int s = 0; s < sides; s++) {
        uint32_t a = first + k * sides + s, b = first + k * sides + (s + 1) % sides;
        m.quad(a, b, b + sides, a + sides);
      }
    for (int k : {0, 5}) {
      const uint32_t a = first + k * sides;
      const int mat = k ? surface : back < 0 ? edge : back;
      const float x = (x0 + x1) * .5f, y = (y0 + y1) * .5f;
      uint32_t t = m.put({x, y, k ? z1 : z0}, {0, 0, k ? 1.f : -1.f}, c, mat, {x, y});
      for (int i = 0; i < sides; i++) m.tri(t, a + i, a + (i + 1) % sides);
    }
  }
  void circle(float x, float y, float z, float r_, float h, vec3 c, int mat) {
    plate(x - r_, x + r_, y - r_, y + r_, z, z + h, r_, r_, std::min(h * .3f, .29f), c, mat, mat, mat);
  }
  size_t build() {
    const vec3 bezel = rgb(0x0d1016), rim = rgb(0x7d8c9f), shell = rgb(0x353e4d);
    plate(-74, -.33f, -86, 86, -6, -.62f, 11, 1.3f, .84f, rim, 0);
    plate(-73.22f, -1.08f, -85.24f, 85.24f, -6.19f, -5.77f, 10.36f, 1.08f, .32f, shell, 0, 8);
    plate(-73.3f, -.06f, -85.3f, 85.3f, -.68f, -.07f, 10.4f, .4f, .24f, bezel, 1);
    plate(-70.1f, .02f, -82.1f, 82.1f, -.12f, 0, 7.85f, .09f, .09f, bezel, 2, 1, 1);
    // Sapphire windows, brushed rings, the flash and a recessed ranging sensor.
    plate(-47, -5, 40, 82, -8.13f, -6.0f, 10.6f, 10.6f, .72f, rgb(0x262d3b), 1, 1);
    for (vec2 p : {vec2{-16.9f, 70.0f}, vec2{-16.9f, 51.2f}, vec2{-35.2f, 60.5f}}) {
      circle(p.x, p.y, -9.60f, 8.86f, 1.62f, rim, 0);
      circle(p.x, p.y, -9.85f, 7.99f, .42f, bezel, 1);
      circle(p.x, p.y, -9.98f, 6.40f, .20f, rgb(0x3d4558), 0);
      circle(p.x, p.y, -10.02f, 6.02f, .13f, rgb(0x13182d), 9);
      circle(p.x, p.y, -10.08f, 3.63f, .10f, rgb(0x030916), 9);
    }
    circle(-35.2f, 74.4f, -8.26f, 3.07f, .22f, rgb(0xe4d2a3), 10);
    circle(-35.2f, 46.9f, -8.26f, 3.08f, .22f, rgb(0x151925), 1);
    circle(-42.3f, 47.1f, -8.29f, .72f, .22f, bezel, 1);
    const size_t moving = m.v.size();
    plate(.33f, 74, -86, 86, -6, -.62f, 1.3f, 11, .84f, rim, 0);
    plate(.06f, 73.3f, -85.3f, 85.3f, -.68f, -.07f, .4f, 10.4f, .24f, bezel, 1);
    plate(-.02f, 70.1f, -82.1f, 82.1f, -.12f, 0, .09f, 7.85f, .09f, bezel, 2, 1, 1);
    // Along the spine the articulated barrels are hidden by the flexible screen when flat.
    for (int j = 0; j < 5; j++) {
      float y = -84 + j * 33.60f;
      plate(-2.20f, 2.2f, y, y + 33.46f, -5.7f, -.81f, 1.96f, 1.96f, 1.86f, j & 1 ? shell : rim, 0);
    }
    for (float y : {25.f, 42.f, -4.f}) {
      float size = y < 0 ? 9 : 6.9f;
      plate(73.88f, 74.92f, y - size, y + size, -4.5f, -2.25f, .5f, .5f, .43f, y < 0 ? rgb(0xd58b54) : rim, 0);
    }
    plate(29, 47, 83.1f, 84.28f, -.09f, -.045f, .56f, .56f, .012f, rgb(0x030408), 3);
    circle(54, 83.6f, -.09f, 1.16f, .065f, rgb(0x132038), 9);
    return moving;
  }
};

  // Millimetres in a right-hand grip. The opposite hand rolls from a low pinch
  // under the cover to a side grip, in the moving leaf's own frame.
  struct PhoneGrip {
    Body &m;
    const bool left;
    vec3 skin, cuff;
    float fold, cs, sn, roll, cr, sr, close, pull, tx, ty, flex, slide;
    PhoneGrip(Body &b, bool l, float open, float reach, vec3 s, vec3 c) : m(b), left(l), skin(s), cuff(c) {
      fold = PI * open;
      cs = cosf(fold);
      sn = sinf(fold);
      roll = l ? .5f * PI * (1 - smooth(.10f, .97f, open)) : 0;
      cr = cosf(roll);
      sr = sinf(roll);
      close = l ? 1 - smooth(.02f, .175f, open) : 0;
      pull = l ? 1 - reach : 0;
      flex = sinf(fold) + pull;
      slide = (l ? 1.4f : -2.2f) * sinf(2 * fold);
      tx = l ? 50 + 30.8f * smooth(.035f, .73f, open) : 80.8f;
      ty = l ? -94.5f + 70 * smooth(.15f, .95f, open) : 12;
    }
    // A cross section along the radius, metacarpals or phalanges. Section
    // orientation follows the tangent. Shallow paired grooves mark flexion.
    struct Joint {
      vec3 p;
      float w, d, tone = 1, twist = 0;
    };
    struct Frame {
      vec3 p, u, v;
      float tone;
    };
    enum Region { PALM, THUMB, FINGERS, FABRIC, BAND };
    static vec3 warm(vec3 s, float t) { return s * vec3{1 + .044f * t, 1 - .088f * t, 1 - .094f * t}; }
    static void frame(Frame *a, const Joint *j, int count, float side = 1) {
      for (int i = 0; i < count; ++i) {
        vec3 t0 = norm(j[std::max(1, i)].p - j[std::max(0, i - 1)].p);
        vec3 t1 = norm(j[std::min(count - 1, i + 1)].p - j[std::min(count - 2, i)].p);
        vec3 t = norm(t0 + t1), u = norm(cross(t, {0, 0, side})), v = cross(u, t);
        float c = cosf(j[i].twist), s = sinf(j[i].twist);
        a[i] = {j[i].p, (u * c - v * s) * j[i].w, (v * c + u * s) * j[i].d, j[i].tone};
      }
    }
    vec3 pose(vec3 p, Region region) const {
      float u = p.x - 80.8f, h = p.y - 12;
      if (left) {
        // The wrist stays on the cover side until the leaf is nearly flat.
        p.z -= sr * smooth(84, 121, p.x) * (22 + .36f * p.z);
        if (region == THUMB) p.z -= close * (11.4f + .085f * h);
      }
      p.x = tx + cr * u + sr * h;
      p.y = ty + cr * h - sr * u;
      // A soft contact at the back and the bevel. Skin wraps the edge rather
      // than clipping into the housing. Keep the screen side of the grip free.
      float x = p.x - 63, y = -p.y - 75;
      vec2 n = {std::max(0.f, x), std::max(0.f, y)};
      float l = len(n), gap = l + std::min(std::max(x, y), 0.f) - 11.2f;
      if (gap < 2) {
        n = l > .0001f ? n * (1 / l) : (x > y ? vec2{1, 0} : vec2{0, 1});
        bool front = region == THUMB;
        float z = front ? .20f - p.z : p.z + 6.27f;
        // Move only as far as the nearest free face. The small rounding at
        // equal distances keeps a pad from snapping between edge and glass.
        float a = z + gap;
        float k = std::max(0.f, .5f * (z - gap - sqrtf(a * a + .04f)));
        p.x += k * n.x;
        p.y -= k * n.y;
        p.z += front ? k : -k;
      }
      if (!left) return p;
      // Pivot at (0, .7) and approach from out of frame. The first finger
      // catches the underside before there is room between the two panels.
      float lift = sinf(PI * pull);
      vec3 q{p.x * cs + (p.z - .7f) * sn, p.y, .7f + p.x * sn - (p.z - .7f) * cs};
      if (region == THUMB && openGap(q)) q.y = std::min(q.y, -86.3f);
      return q + vec3{-187 * pull, -134 * pull - 17 * lift, 31 * pull + 10 * lift};
    }
    bool openGap(vec3 q) const { return close > 0 && q.z < .25f && q.x > -.3f && q.x < 74.3f; }
    // Positions are final before normals are reconstructed. Soft contacts,
    // taper and creases therefore shade correctly while the hand moves.
    template <class F>
    void surface(int rows, int cols, bool loop, Region region, int mat, F sample) {
      const uint32_t base = (uint32_t)m.v.size();
      for (int i = 0; i < rows; ++i)
        for (int k = 0; k < cols; ++k) {
          vec3 p, color;
          sample(i, k, p, color);
          m.put(pose(p, region), {}, color, mat);
        }
      for (int i = 0; i < rows; ++i)
        for (int k = 0; k < cols; ++k) {
          const uint32_t q = base + i * cols + k;
          uint32_t a = k ? q - 1 : loop ? q + cols - 1 : q;
          uint32_t b = k + 1 < cols ? q + 1 : loop ? q - cols + 1 : q;
          const vec3 du = m.v[b].p - m.v[a].p;
          const vec3 dv = m.v[i + 1 < rows ? q + cols : q].p - m.v[i ? q - cols : q].p;
          m.v[q].n = norm(left ? cross(dv, du) : cross(du, dv));
          if (i + 1 < rows && (loop || k + 1 < cols)) {
            if (left) m.quad(q, q + cols, b + cols, b);
            else m.quad(q, b, b + cols, q + cols);
          }
        }
    }
    void skinSurface(const Frame *a, int count, int seg, Region region) {
      surface(count, seg, true, region, 4, [&](int i, int k, vec3 &p, vec3 &c) {
        const Frame &r = a[i];
        float theta = TAU * k / seg, u = sinf(theta), v = cosf(theta);
        float f = float(i) / (count - 1);
        // Flatten the fleshy undersides and crown the back of each digit.
        float width = 1 + .046f * v * v - .033f * v;
        float depth = 1 + (v > 0 ? .08f : .155f) * u * u;
        if (region == PALM) {
          const float belly = smooth(.34f, .58f, f) * smooth(.91f, .62f, f);
          width += .064f * belly * u;
          depth += belly * (.15f * u - .18f * v * v);
        }
        p = r.p + r.u * (u * width) + r.v * (v * depth);
        float tint = .22f - .16f * v + (region != PALM ? .42f * smooth(.72f, .98f, f) : 0);
        c = warm(skin, tint) * (r.tone * (.96f + .04f * v));
      });
    }
    // Arched nail plate, cuticle, milky half-moon and a thin ivory free edge.
    void nail(const Frame *a, float root, float tip, float width, bool thumb) {
      static const float progress[] = {0, .032f, .095f, .20f, .43f, .70f, .885f, .926f, .973f, 1};
      const int cols = thumb ? 13 : 9;
      surface(10, cols, false, thumb ? THUMB : FINGERS, 5, [&](int i, int k, vec3 &p, vec3 &c) {
        float s = progress[i], x = 2.f * k / (cols - 1) - 1, xx = x * x;
        float r = .11f * xx + .035f * xx * xx;
        float t = lerp(root, tip, s + r * (1 - 2 * s));
        int j = (int)t;
        float f = t - j, ang = x * width * (.94f + .06f * sinf(PI * s));
        vec3 u = lerp(a[j].u, a[j + 1].u, f), v = lerp(a[j].v, a[j + 1].v, f);
        float ca = cosf(ang), sa = sinf(ang), lift = .46f - .16f * xx;
        if (!i || i == 9 || !k || k == cols - 1) lift = -.16f;
        p = lerp(a[j].p, a[j + 1].p, f) + u * (sa * (1 + .046f * ca * ca - .033f * ca))
            + v * (ca * (1 + .08f * sa * sa)) + norm(u * sa + v * ca) * lift;
        vec3 bed = lerp(skin * vec3{1.1f, .86f, .91f}, rgb(0xe4aa9d), .57f);
        c = lerp(bed, rgb(0xf1d1bc), i >= 7 ? .80f : i == 2 ? .33f * (1 - xx) : .03f);
        c *= (1 - .08f * xx) * (!i || i == 9 || !k || k == cols - 1 ? .74f : 1);
      });
    }
    void palm() {
      const Joint j[] = {
          {{170, -148, 48}, 29, 23}, {{152, -114, 32}, 28, 22}, {{135, -88, 19}, 25.8f, 20},
          {{126, -73, 11}, 24.7f, 18.4f}, {{120, -62, 6}, 24.3f, 17.5f, .95f}, {{117, -56.2f, 3.9f}, 24.1f, 17.5f},
          {{116.6f, -55.4f, 3.5f}, 24, 17.1f, .88f}, {{116, -54.4f, 3}, 24.2f, 17.55f}, {{112, -48, .2f}, 25, 18.8f},
          {{106, -40, -4}, 26.4f, 20.6f, 1, .14f}, {{100, -31, -8}, 26.8f, 21.3f, 1, .21f},
          {{95, -21, -11}, 25.4f, 20.8f, 1, .25f}, {{91, -10, -13}, 23.8f, 18.5f, .99f, .22f},
          {{88, 0, -15.5f}, 21.1f, 16, .97f, .18f}, {{87, 10, -17.5f}, 17.1f, 13.5f, .95f, .13f},
          {{85, 17, -18.6f}, 13.8f, 11, .94f}, {{84, 22.8f, -18}, 9.5f, 8.2f, .94f},
          {{84, 25.4f, -18}, 5.6f, 4.9f}, {{84, 26.4f, -18}, .8f, .7f}};
      Frame a[19];
      frame(a, j, 19);
      skinSurface(a, 19, 24, PALM);
    }
    void thumb() {
      Joint j[] = {
          {{118, -59, -1}, 13.5f, 12.2f, .96f}, {{113, -51, 3.2f}, 16.6f, 13.5f, 1},
          {{108, -42, 8.6f}, 18.6f, 14.8f, 1}, {{103, -33, 12.6f}, 18.2f, 14.1f, 1},
          {{97.5f, -24, 15.1f}, 16.4f, 13.5f, 1}, {{93.3f, -17.5f, 15.2f}, 14.5f, 12.4f},
          {{91.8f, -14.6f, 14.9f}, 14.1f, 12.05f, .96f}, {{89.5f, -10.7f, 14}, 12.9f, 11.35f},
          {{87, -5.7f, 12.3f}, 11.7f, 10.1f}, {{85.8f, -3.2f, 11.6f}, 11.6f, 10.3f, .99f},
          {{85.3f, -2.1f, 11.3f}, 11.5f, 10, .87f}, {{84.9f, -1.2f, 11}, 11.6f, 10.3f},
          {{84.6f, -.3f, 10.8f}, 11.3f, 9.9f, .90f}, {{84.1f, .8f, 10.5f}, 11.3f, 10.15f},
          {{83.3f, 3.4f, 9.9f}, 10.8f, 9.55f}, {{82.2f, 6.7f, 9.4f}, 10.2f, 9.2f},
          {{81.3f, 10.2f, 8.9f}, 10, 8.9f}, {{80.7f, 13.9f, 8.4f}, 9.8f, 8.6f},
          {{80.3f, 17, 7.9f}, 9.45f, 8.2f}, {{80.1f, 19.7f, 7.6f}, 8.6f, 7.5f},
          {{80, 21.6f, 7.4f}, 7.1f, 6.2f}, {{80, 23.25f, 7.3f}, 4.9f, 4.3f},
          {{80, 24.2f, 7.25f}, 2.9f, 2.6f}, {{80, 24.6f, 7.23f}, .35f, .35f}};
      for (auto &q : j) {
        float t = smooth(-43, 9, q.p.y);
        q.p.y += slide * t;
        q.p.x += t * (2.4f * close + 1.6f * flex);
        q.p.z += t * (.8f * flex + 2.5f * pull);
        q.twist = -.13f - t * .14f;
      }
      Frame a[24];
      frame(a, j, 24);
      const size_t start = m.v.size();
      skinSurface(a, 24, 20, THUMB);
      // The thumb pad grows out of the heel of the hand. Carry the palm's
      // shading over the base, then recover the thumb's own knuckle normals.
      vec3 heel = pose({118, -57, 2}, PALM);
      vec3 axis = norm(pose({92, -17, -11}, PALM) - heel);
      for (int i = 0; i < 9 * 20; i++) {
        auto &v = m.v[start + i];
        vec3 delta = v.p - heel;
        vec3 radial = norm(delta - axis * dot(delta, axis));
        v.n = norm(lerp(v.n, radial, .88f * smooth(9, 3, float(i / 20))));
      }
      nail(a, 14.1f, 20.4f, .81f, true);
    }
    void finger(int i) {
      static const float yy[] = {26, 5.3f, -14.6f, -33.2f}, ends[] = {16, 8, 15, 32};
      static const float radii[] = {9.1f, 9.6f, 9.1f, 7.9f}, slopes[] = {.13f, .035f, -.05f, -.154f};
      const float y = yy[i], w = radii[i], d = w * .90f, r = slopes[i];
      const float tuck = sr * (i == 1 ? 17 : 13) + pull * (4 + 1.5f * i);
      const float end = ends[i] + tuck, first = 67.f + 1.75f * i + .36f * tuck;
      float root = 94 + i * 2.6f;
      Joint j[18];
      auto station = [&](int k, float x, float lift, float z, float width, float depth, float tone = 1.f) {
        j[k] = {{x, y + r * (72 - x) + lift, z}, width * w, depth * d, tone, .08f * (i - 1)};
      };
      station(0, root, i ? 3 : -14, -12, .87f, .9f);
      station(1, lerp(root, first, .32f), i ? .9f : -5, -17.6f, 1.12f, 1.14f);
      station(2, lerp(root, first, .64f), 0, -19.3f, 1.09f, 1.15f);
      station(3, first, 0, -18.2f, 1.00f, 1.03f);
      station(4, lerp(first, end, .20f), .1f, -17.7f, 1.01f, 1.06f);
      station(5, lerp(first, end, .28f), .3f, -17, 1.05f, 1.09f);
      station(6, lerp(first, end, .32f), .4f, -16.8f, 1.03f, 1.04f, .895f);
      station(7, lerp(first, end, .37f), .6f, -16.6f, 1.03f, 1.065f);
      station(8, lerp(first, end, .52f), .9f, -15.9f, .92f, .945f);
      station(9, lerp(first, end, .59f), .9f, -15.6f, .955f, .975f);
      station(10, lerp(first, end, .625f), .85f, -15.3f, .94f, .94f, .89f);
      station(11, lerp(first, end, .67f), .9f, -15.1f, .93f, .98f);
      station(12, lerp(first, end, .74f), .8f, -15.0f, .90f, .973f);
      station(13, lerp(first, end, .85f), .6f, -14.8f, .89f, .957f);
      station(14, lerp(first, end, .91f), .4f, -14.8f, .82f, .86f);
      station(15, lerp(first, end, .965f), .1f, -14.7f, .62f, .68f);
      station(16, lerp(first, end, .99f), .025f, -14.6f, .34f, .4f);
      station(17, end, 0, -14.6f, .08f, .09f);
      Frame a[18];
      frame(a, j, 18, -1);
      skinSurface(a, 18, 12, FINGERS);
      nail(a, 11.35f, 15.1f, .755f, false);
    }
    void sleeve() {
      const vec3 wrist{119, -60, 5}, t = norm(vec3{.525f, -.81f, .435f});
      vec3 u = norm(cross(t, {0, 0, -1})), v = cross(t, u);
      // The knit cuff overlaps a creased shirt with a turned, stitched hem.
      const float folds[][4] = {
          {7, 24, 17, .50f}, {6.5f, 25.8f, 19.5f, .8f}, {7.3f, 27.1f, 20.9f, 1.08f}, {9, 27.6f, 21.6f, 1},
          {11, 27.4f, 21.5f, .82f}, {12, 27.8f, 22.1f, 1}, {18, 28.5f, 22.6f, .90f}, {20, 28, 22.1f, .74f},
          {21, 28.8f, 22.6f, .88f}, {22.5f, 29.3f, 23.2f, 1}, {24, 28.9f, 22.7f, .72f}, {25, 28.3f, 22.1f, .52f},
          {24.7f, 30, 23.7f, .68f}, {24, 32.2f, 25.7f, .95f}, {26, 34, 26.9f, 1.04f}, {31, 35, 27, 1},
          {35, 33, 25.4f, .86f}, {38, 31.7f, 25, .75f}, {42, 34.6f, 27, .96f}, {55, 36, 30.6f, 1},
          {71, 37, 31.7f, .92f}, {92, 40, 35, .9f}, {138, 44, 38, .82f}};
      surface(23, 40, true, FABRIC, 6, [&](int i, int k, vec3 &p, vec3 &c) {
        float a = -TAU * k / 40, h = folds[i][0], e = smooth(22, 38, h);
        float seam = sinf(3 * a + .15f * h) * .6f + .38f * sinf(5 * a - .06f * h);
        float rib = (k % 2 ? -.32f : .25f) * (1 - e), arc = sinf(a + .34f) * 1.8f;
        float warp = rib + e * (seam * 2.7f + sinf(7 * a + h * .08f) * 1.2f);
        p = wrist + t * (h + arc + 3.4f * e * sinf(2 * a)) + u * ((folds[i][1] + warp) * sinf(a)) + v * ((folds[i][2] + warp) * cosf(a));
        c = (cuff * .96f + rgb(0x171719) * .12f) * (folds[i][3] + .035f * seam + rib * .08f);
      });
      if (left) return;
      // A leather inlay between two rolled gold edges follows the wrist.
      const float band[][3] = {{-3.1f, -.3f, .52f}, {-3.5f, .8f, .82f}, {-3, 1.6f, 1}, {-2.4f, 1.8f, .97f}, {-1.9f, 1.3f, .65f},
                               {-1.5f, 1.55f, .9f}, {1.7f, 1.55f, 1}, {2.1f, 1.3f, .72f}, {2.5f, 1.8f, 1}, {3, 1.6f, 1}, {3.5f, .8f, .86f}, {3.6f, -.4f, .64f}};
      surface(12, 36, true, BAND, 7, [&](int i, int k, vec3 &p, vec3 &c) {
        float a = -TAU * k / 36, h = band[i][0], r = band[i][1];
        p = wrist + t * (h + sinf(a) * 1.25f) + u * ((24.5f + r) * sinf(a)) + v * ((17.8f + r) * cosf(a));
        c = (i == 5 || i == 6 ? rgb(0x4c3021) : rgb(0xe7be78)) * band[i][2];
      });
    }
    void draw() {
      palm();
      for (int i = 0; i < 4; ++i) finger(i);
      thumb();
      sleeve();
    }
  };
  static void hands(Body &m, float open, float reach, vec3 skin, vec3 cuff) {
    m.v.reserve(m.v.size() + 7040);
    if (!m.indexed) m.i.reserve(m.i.size() + 39840);
    PhoneGrip(m, false, open, reach, skin, cuff).draw();
    PhoneGrip(m, true, open, reach, skin, cuff).draw();
  }

// Hardware is rigid. Keep the fixed leaf and rotate only the cover from
// its rest pose each time. The two grips bend but their topology is fixed.
struct Handset : Body {
  struct Rest { vec3 p, n; };
  std::vector<Rest> cover;
  size_t chassis = 0;
  void assemble() {
    v.reserve(23000);
    i.reserve(127000);
    cover.resize(Chassis{*this}.build());
    for (size_t j = 0; j < cover.size(); ++j) cover[j] = {v[j].p, v[j].n};
    chassis = v.size();
  }
  void pose(float open, float reach, vec3 skin, vec3 cuff) {
    const float a = PI * (1 - open), cs = cosf(a), sn = sinf(a);
    auto turn = [=](vec3 p) { return vec3{p.x * cs + p.z * sn, p.y, p.z * cs - p.x * sn}; };
    for (size_t j = 0; j < cover.size(); ++j) {
      v[j].p = turn(cover[j].p - vec3{0, 0, .7f}) + vec3{0, 0, .7f};
      v[j].n = turn(cover[j].n);
    }
    v.resize(chassis);
    hands(*this, open, reach, skin, cuff);
  }
};

static const char *VS_POCKET = R"GLSL(
layout(location=0) in vec3 aP;
layout(location=1) in vec3 aN;
layout(location=2) in vec3 aC;
layout(location=3) in vec2 aU;
layout(location=4) in float aMat;
uniform mat4 uModel, uClip;
out vec3 p, n, c, body;
out vec2 uv;
flat out int kind;
void main(){
  vec4 q=uModel*vec4(aP,1.);
  p=q.xyz; n=(uModel*vec4(aN,0.)).xyz; c=aC; uv=aU; body=aP; kind=int(aMat+.5);
  gl_Position=uClip*q;
}
)GLSL";

static const char *FS_POCKET = R"GLSL(
in vec3 p, n, c, body;
in vec2 uv;
flat in int kind;
out vec4 colour;
uniform sampler2D uGlass, uRoad;
uniform float uRise, uOpen, uNight;
uniform vec2 uPointer;
uniform float uPress;
float shine(float x, float w) {return exp(-x*x/w);}
float tooth(vec2 p,vec2 a,vec2 b,float w){
  vec2 e=b-a;
  float t=clamp(dot(p-a,e)/dot(e,e),0.,1.);
  return length(p-a-t*e)-w*sqrt(max(.0001,1.-t*t));
}
// Stamped stainless pineapple, with a bite in the right edge and five leaves.
vec2 crest(vec2 a){
  vec2 v=(a-vec2(36.8,-7.2))*.091;
  vec2 q=vec2(v.x,v.y*.86);
  float fruit=length(q*vec2(1.+q.y*.06,1.))-.94;
  float bite=length(v-vec2(.975,.24))-.48;
  fruit=max(fruit,-bite);
  vec2 b=vec2(abs(v.x),v.y);
  float leaf=min(tooth(b,vec2(.055,1.20),vec2(.055,2.14),.155),tooth(b,vec2(.19,1.18),vec2(.57,1.88),.146));
  leaf=min(leaf,tooth(b,vec2(.41,1.07),vec2(.88,1.53),.144));
  vec2 checks=fract(mat2(1.65,-1.65,1.3,1.3)*v+.5)-.5;
  float edge=min(fruit,leaf);
  float etch=smoothstep(.35,.48,max(abs(checks.x),abs(checks.y)))*step(fruit,0.);
  return vec2(1.-smoothstep(-.02,.02,edge),etch);
}
void main(){
  vec3 N=normalize(n), V=normalize(-p), S=reflect(-V,N);
  float f=clamp(dot(N,V),0.,1.), rim=pow(1.-f,4.);
  vec3 L=normalize(vec3(-.57,.79,.64));
  vec3 h=normalize(L+V);
  float glint=clamp(dot(N,h),0.,1.);
  vec3 bounce=texture(uRoad,clamp(vec2(.5,.53)+S.xy*vec2(.39,.44),vec2(.002),vec2(.998))).rgb;
  vec3 tint=mix(vec3(1.,.957,.93),vec3(.69,.75,.93),uNight);
  float hi=shine(S.y-.62-.18*S.x,.020)+.63*shine(S.y+.78+.17*S.x,.007);
  float sl=shine(S.x-.3*S.y+.34,.0008);
  vec3 sky=mix(vec3(.12,.14,.18),vec3(.72,.79,.94),smoothstep(-.16,.52,S.y));
  vec3 refl=mix(sky,.25+.75*bounce,.38)+hi*.66+sl*.39;
  float diffuse=.57+.43*clamp(dot(N,L),-.6,1.);
  vec3 col=c*diffuse*tint;
  if(kind==2) {
    vec2 t=uv/vec2(140.,164.)+.5;
    float fold=exp(-uv.x*uv.x*.19);
    vec3 screen=texture(uGlass,t).rgb;
    float h=shine(t.x-.37*t.y+.01,.038), bias=clamp(1.-uOpen,0.,1.);
    col=screen*(1.-fold*.044)+vec3(.013,.018,.024)*(.44+.42*h)+refl*(.009+.13*rim+.032*bias);
    col+=.009*fold*sign(uv.x);
    vec2 a=vec2(t.x,1.-t.y)*vec2(720.,840.)-uPointer;
    float d=length(a), ring=9.-2.2*uPress;
    col=mix(col,vec3(.02,.03,.07),.74*(1.-smoothstep(1.8,3.8,abs(d-ring))));
    col=mix(col,vec3(.97,.98,1.),.96*(1.-smoothstep(.65,1.7,abs(d-ring))));
    col+=vec3(.16,.29,.34)*shine(d,.85*ring*ring);
  } else if(kind==4 || kind==5 || kind==6) {
    // Broad wrap light on the fingers and the glow of the screen on the thumb pads.
    float soft=clamp(.49+.51*dot(N,L),0.,1.);
    float back=pow(max(0.,dot(-N,L)),2.);
    float shadow=1.-.24*(1.-smoothstep(1.,11.,abs(abs(body.x)-74.)))*(1.-smoothstep(1.,12.,abs(body.z)));
    float light=smoothstep(-7.,6.,body.z)*(1.-smoothstep(72.,116.,abs(body.x)));
    col=c*tint*(.37+.78*soft)*shadow+(1.-soft)*vec3(.084,.019,.012);
    // Gather the light from the nearest strip of glass. Pale maps and bright
    // wall colours leave a different cast on the hands than the dark player.
    if(light>.001 && uOpen>.20) {
      float edge=body.x>0. ? .89 : .11;
      float here=clamp(.5+body.y/164.,.145,.855);
      vec3 spill=texture(uGlass,vec2(edge,here-.11)).rgb+texture(uGlass,vec2(edge,here+.11)).rgb
                +texture(uGlass,vec2(edge,here)).rgb+texture(uGlass,vec2(mix(edge,.5,.5),here)).rgb;
      float inward=clamp(.46-.54*N.x*sign(body.x),.08,1.);
      col+=light*smoothstep(.20,.89,uOpen)*(.26+.74*inward)*
           (vec3(.024,.037,.062)+spill*(.023+.034*uNight));
    }
    if(kind==6){
      float weave=sin(dot(body,vec3(3.21,.87,1.02)))*sin(dot(body,vec3(.93,-2.61,.14)));
      col=col*(1.+.041*weave)+rim*.11;
    } else {
      float pores=fract(sin(dot(floor(body*3.1),vec3(12.31,73.2,45.11)))*319.736);
      col+=vec3(.08,.02,.008)*back+vec3(.14,.125,.11)*rim+.018*(pores-.5);
      col+=kind==5 ? .27*pow(glint,68.)+.06*refl : vec3(.114,.095,.073)*pow(glint,24.);
    }
  } else if(kind==8) {
    vec2 logo=crest(vec2(-uv.x,uv.y));
    float grain=fract(sin(dot(floor(uv*5.),vec2(12.,18.)))*1263.1);
    float brushed=shine(S.x-.38*S.y+.14,.12);
    col=col*.91+.10*refl+.075*brushed+.019*(grain-.5);
    vec3 bright=vec3(.85,.89,.97)*(.55+.35*brushed)+refl*.28;
    col=mix(col,bright*(1.-.17*logo.y),logo.x);
  } else if(kind==9) {
    float hot=shine(S.x+.07,.018)*shine(S.y-.35,.012);
    col=c+.075*refl+refl*rim*.35+vec3(.16,.45,.81)*hot+.05*hi;
  } else if(kind==10) {
    col=c*.97+.08*refl;
  } else if(kind==0 || kind==7) {
    col=c*(.48+.62*refl)+refl*(.08+rim*.27)+pow(glint,88.)*.48;
  } else if(kind==1) {
    col=col*.72+refl*(.055+.42*rim)+.13*pow(glint,125.);
  }
  colour=vec4(max(col,vec3(0.)),1.);
}
)GLSL";

static const char *FS_FOCUS = R"GLSL(
in vec2 q; out vec4 o;
uniform sampler2D uStreet, uNear;
uniform float uLift;
void main(){
  vec4 h=texture(uNear,q);
  if(h.a>.999){o=vec4(h.rgb,1.);return;}
  vec2 step0=vec2(1.)/vec2(textureSize(uStreet,0));
  vec2 r=step0*float(textureSize(uStreet,0).y)*uLift*.00375;
  vec3 rgb=texture(uStreet,q).rgb*.16;
  vec2 arm=vec2(.0,1.);
  for(int k=0;k<8;k++){
    rgb+=texture(uStreet,q+r*arm).rgb*.105;
    arm=mat2(.7071068,.7071068,-.7071068,.7071068)*arm;
  }
  rgb*=1.-uLift*(.10+.48*dot(q-.5,q-.5));
  o=vec4(h.rgb+(1.-h.a)*rgb,1.);
}
)GLSL";

struct Panel {
  Prog paint;
  GLuint vao = 0, vb = 0, font = 0, ms = 0, colour = 0, depth = 0;
  Target page;
  void init() {
    using namespace IFone;
    paint = makeProg("IFONE applications", shaderVS().c_str(), shaderFS().c_str(), "", false, false);
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vb);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vb);
    size_t off = 0;
    for (int i = 0; i < 5; i++) {
      int n = i == 0 ? 3 : i == 1 ? 2 : 4;
      glEnableVertexAttribArray(i);
      glVertexAttribPointer(i, n, i < 3 ? GL_FLOAT : GL_UNSIGNED_BYTE, i >= 3, sizeof(IFone::Vtx), (void *)off);
      off += n * (i < 3 ? sizeof(float) : 1);
    }
    const auto &face = IFone::atlas();
    // Build the strip's lettering, lighting and floor tables with the
    // font during loading. Leave saves and audio off until the first F2.
    if (IFone::dotZ.empty()) IFone::bootMake();
    glActiveTexture(GL_TEXTURE0 + TU_A);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    font = makeTex(face.w, face.h, GL_R8, GL_RED, GL_UNSIGNED_BYTE, face.px.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  }
  void releaseTargets() {
    if (ms) {
      glDeleteFramebuffers(1, &ms);
      glDeleteRenderbuffers(1, &colour);
      glDeleteRenderbuffers(1, &depth);
      Renderer::freeTarget(page);
      ms = colour = depth = 0;
    }
  }
  void resize(int scale) {
    if (!vao) init();
    if (page.w == 720 * scale) return;
    releaseTargets();
    const int w = scale * 720, h = scale * 840;
    page = Renderer::makeTarget(w, h, GL_RGBA8, false);
    glGenFramebuffers(1, &ms);
    glBindFramebuffer(GL_FRAMEBUFFER, ms);
    auto attach = [&](GLuint &b, GLenum slot, GLenum format) {
      glGenRenderbuffers(1, &b);
      glBindRenderbuffer(GL_RENDERBUFFER, b);
      glRenderbufferStorageMultisample(GL_RENDERBUFFER, scale > 1 ? 2 : 4, format, w, h);
      glFramebufferRenderbuffer(GL_FRAMEBUFFER, slot, GL_RENDERBUFFER, b);
    };
    attach(colour, GL_COLOR_ATTACHMENT0, GL_RGBA8);
    attach(depth, GL_DEPTH_ATTACHMENT, GL_DEPTH_COMPONENT32F);
  }
  void draw(const IFone::Frame &f, float time, GLuint scene, const GLuint *photos) {
    const int s = page.w / 720;
    glBindFramebuffer(GL_FRAMEBUFFER, ms);
    glViewport(0, 0, page.w, page.h);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    if(!gMetal) glDisable(GL_FRAMEBUFFER_SRGB);
    glDepthMask(GL_TRUE);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_SCISSOR_TEST);
    glDepthFunc(GL_LEQUAL);
    paint.use();
    paint.v2("uScr", 720, 840);
    paint.f("uPx", 1.f / s);
    paint.f("uT", time);
    paint.i("uTex", TU_A);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vb);
    glBufferData(GL_ARRAY_BUFFER, f.v.size() * sizeof(IFone::Vtx), f.v.data(), GL_STREAM_DRAW);
    for (const auto &b : f.b) {
      const int slot = b.tex - IFone::TX_PHOTO;
      GLuint tex = b.tex == IFone::TX_CAM ? scene : slot >= 0 && slot < IFone::PHOTOS ? photos[slot] : font;
      Renderer::tex(TU_A, GL_TEXTURE_2D, tex);
      glScissor(b.sx * s, (840 - b.sy - b.sh) * s, b.sw * s, b.sh * s);
      if (b.clearDepth) glClear(GL_DEPTH_BUFFER_BIT);
      if (b.depth) glEnable(GL_DEPTH_TEST);
      else glDisable(GL_DEPTH_TEST);
      glDrawArrays(GL_TRIANGLES, b.first, b.count);
    }
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, ms);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, page.fb);
    glBlitFramebuffer(0, 0, page.w, page.h, 0, 0, page.w, page.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
  }
};

// Draw the city once, before the HUD. The viewfinder and a shutter press both use
// that frame. An independent lens and depth buffer keep the hands in front of it.
struct Stage {
  Target road, near_;
  Prog surface, focus;
  Panel panel;
  Handset mesh;
  float lastOpen = -1, lastReach = -1;
  vec3 lastSkin{}, lastCuff{};
  static constexpr float hingeStart = .245f;
  GLuint vao = 0, vb = 0, ib = 0;
  void init() {
    if (vao) return;
    // Precompile during the city's loading screen. Allocate the photo and scene targets only on demand.
    panel.init();
    surface = makeProg("IFONE titanium and glass", VS_POCKET, FS_POCKET, "", false, false);
    focus = makeProg("IFONE focus", VS_FULL, FS_FOCUS, "", false, false);
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vb);
    glGenBuffers(1, &ib);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vb);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ib);
    size_t at = 0;
    for (int j = 0; j < 5; j++) {
      int n = j < 3 ? 3 : j == 3 ? 2 : 1;
      glEnableVertexAttribArray(j);
      glVertexAttribPointer(j, n, GL_FLOAT, GL_FALSE, sizeof(Body::Vertex), (void *)at);
      at += n * sizeof(float);
    }
    mesh.assemble();
  }
  void releaseTargets() {
    Renderer::freeTarget(road);
    Renderer::freeTarget(near_);
    panel.releaseTargets();
  }
  GLuint prepare(int w, int h) {
    if (!vao) init();
    glActiveTexture(GL_TEXTURE0 + TU_A);
    if (w != road.w || h != road.h) {
      Renderer::freeTarget(road);
      Renderer::freeTarget(near_);
      road = Renderer::makeTarget(w, h, GL_RGBA8, false);
      near_ = Renderer::makeTarget(w, h, GL_RGBA8, true);
    }
    panel.resize(h > 1250 ? 2 : 1);
    return road.fb;
  }
  // Some drivers finish compiling a shader the first time a particular
  // framebuffer and depth state use it. Exercise those paths behind the
  // loading screen without opening any apps, running sound or reading photos.
  void warm(GLuint fb) {
    prepare(320, 180);
    glBindFramebuffer(GL_FRAMEBUFFER, road.fb);
    glViewport(0, 0, road.w, road.h);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    IFone::Frame f;
    f.v.resize(3);
    f.v[1].x = f.v[2].y = 24;
    f.b.push_back({0, 3, IFone::TX_FONT});
    f.b.push_back({0, 3, IFone::TX_CAM, true, true});
    GLuint photos[IFone::PHOTOS]{};
    draw(fb, 0, 1, {360, 420}, 0, f, photos);
    releaseTargets();
    glBindFramebuffer(GL_FRAMEBUFFER, fb);
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0);
  }
  void draw(GLuint target, float t, float motion, vec2 mouse, float press, const IFone::Frame &f, const GLuint *shots) {
    const int w = road.w, h = road.h;
    panel.draw(f, t, road.tex, shots);
    const float lift = smooth(0, .28f, motion), open = smooth(hingeStart, .758f, motion), reach = smooth(.092f, .29f, motion);
    const float settle = smooth(.47f, 1, motion), swing = sinf(open * PI);
    // The wrist lifts the closed cover first. Draw the hinge toward the centre
    // of the frame while the left leaf swings through and both hands settle.
    const float x = -37 * (1 - smooth(.15f,.89f,open)) + 42 * (1 - lift) + sinf(t * 1.17f) * .32f;
    const float y = -248 * (1 - lift) - 5 * swing - 2 * settle + .44f * sinf(1.51f * t);
    // A touch rocks both leaves about the grip. The force depends on where it landed.
    const float z = -350 - 58 * (1 - settle) - 41 * swing - 1.24f * press;
    const float roll = -.17f * (1 - lift) + .061f * (1 - open) - .077f * swing + .0022f * sinf(.96f * t);
    const float turn = -.28f * (1 - lift) + .172f * (1 - open) + .23f * swing + .0036f * sinf(1.23f * t) + .008f * press * (mouse.x / 360 - 1);
    const float pitch = -.46f * (1 - lift) + .105f * (1 - open) + .013f + .003f * cosf(1.24f * t) + .006f * press * (mouse.y / 420 - 1);
    mat4 model = mTrans({x, y, z}) * mQuat(qaxis({0,0,1},roll)) * mQuat(qaxis({1,0,0},pitch)) * mQuat(qaxis({0,1,0},turn));
    const float a = w / (float)h;
    mat4 clip = mPersp(2 * atanf(std::max(93.f, 81.f / a) / 350), a, 28, 1200);
    glBindFramebuffer(GL_FRAMEBUFFER, near_.fb);
    glViewport(0, 0, w, h);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    glClearColor(0,0,0,0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glBindVertexArray(vao);
    // When the grip settles, only the wrist matrix, finger light and screen
    // change. Keep the articulated pose on the GPU until a joint moves.
    const vec3 skin = player.look.skin, cuff = player.look.top;
    auto same = [](vec3 a, vec3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; };
    if (open != lastOpen || reach != lastReach || !same(skin, lastSkin) || !same(cuff, lastCuff)) {
      mesh.pose(open, reach, skin, cuff);
      glBindBuffer(GL_ARRAY_BUFFER, vb);
      glBufferData(GL_ARRAY_BUFFER, mesh.v.size() * sizeof(Body::Vertex), mesh.v.data(), GL_STREAM_DRAW);
      if (!mesh.indexed) {
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh.i.size() * sizeof(uint32_t), mesh.i.data(), GL_STATIC_DRAW);
        mesh.indexed = true;
      }
      lastOpen = open;
      lastReach = reach;
      lastSkin = skin;
      lastCuff = cuff;
    }
    surface.use();
    surface.m("uModel", model);
    surface.m("uClip", clip);
    surface.f("uOpen", open);
    surface.f("uNight", gEnv.night());
    surface.v2("uPointer", mouse.x, mouse.y);
    surface.f("uPress", press);
    surface.i("uGlass", TU_A);
    surface.i("uRoad", TU_B);
    Renderer::tex(TU_A, GL_TEXTURE_2D, panel.page.tex);
    Renderer::tex(TU_B, GL_TEXTURE_2D, road.tex);
    glDrawElements(GL_TRIANGLES, (GLsizei)mesh.i.size(), GL_UNSIGNED_INT, nullptr);
    glBindFramebuffer(GL_FRAMEBUFFER, target);
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(R.emptyVao);
    focus.use();
    focus.i("uStreet", TU_A);
    focus.i("uNear", TU_B);
    focus.f("uLift", lift);
    Renderer::tex(TU_A, GL_TEXTURE_2D, road.tex);
    Renderer::tex(TU_B, GL_TEXTURE_2D, near_.tex);
    glDrawArrays(GL_TRIANGLES, 0, 3);
  }
};

}  // namespace IFoneCase

namespace IFone {
static std::tm localClock() {
  std::time_t now = std::time(nullptr);
  std::tm q{};
#ifdef _WIN32
  localtime_s(&q, &now);
#else
  localtime_r(&now, &q);
#endif
  return q;
}
struct Gallery {
  // The framebuffer and a Windows bitmap both start with the bottom row. Use a simple,
  // uncompressed 24-bit export so the image opens in the OS without a codec or library.
  struct Picture {
    Shot info;
    bool exported = false, unreadable = false;
    int w = 0, h = 0;
    Str file;
    Vec<uint8_t> rgb;
    void sample() {
      uint64_t r = 0, g = 0, b = 0, column[16] = {}, count[16] = {};
      for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
          const uint8_t *q = rgb.data() + ((size_t)j * w + i) * 3;
          int l = i * 16 / w;
          r += q[0]; g += q[1]; b += q[2];
          column[l] += 54 * q[0] + 183 * q[1] + 19 * q[2];
          count[l]++;
        }
      uint64_t total = (uint64_t)w * h;
      info.tint = (int)((r / total << 16) | (g / total << 8) | b / total);
      for (int j = 0; j < 16; j++) info.loop[j] = count[j] ? column[j] / (65280. * count[j]) : 0.;
      info.ok = true;
    }
    static int stride(int w) { return (w * 3 + 3) & ~3; }
    Str header() const {
      Str data(54, 0);
      auto put = [&](int off, uint32_t v) {
        for (int i = 0; i < 4; i++) data[off + i] = (char)(v >> (8 * i));
      };
      data[0] = 'B'; data[1] = 'M';
      put(2, 54 + h * stride(w)); put(10, 54); put(14, 40);
      put(18, w); put(22, h); put(26, 1 + (24 << 16)); put(34, h * stride(w));
      return data;
    }
    bool write(const Str &dir) const {
      if (dir.empty()) return false;
      Str data = header();
      data.resize(54 + h * stride(w));
      for (int j = 0; j < h; j++) {
        char *d = data.data() + 54 + j * stride(w);
        const uint8_t *s = rgb.data() + (size_t)j * w * 3;
        for (int k = 0; k < w * 3; k += 3) d[k] = (char)s[k + 2], d[k + 1] = (char)s[k + 1], d[k + 2] = (char)s[k];
      }
      return Saves::write(dir, file.c_str(), data);
    }
    static Str read(const Str &path, long limit, bool *missing = nullptr) {
#ifdef _WIN32
      FILE *f = _wfopen(plat::utf16(path.c_str()).c_str(), L"rb");
#else
      FILE *f = fopen(path.c_str(), "rb");
#endif
      if (missing) *missing = !f && errno == ENOENT;
      Str s;
      if (f) {
        long n;
        if (!fseek(f, 0, SEEK_END) && (n = ftell(f)) > 0 && n <= limit && !fseek(f, 0, SEEK_SET)) {
          s.resize(n);
          if (fread(s.data(), 1, (size_t)n, f) != (size_t)n) s.clear();
        }
        fclose(f);
      }
      return s;
    }
    bool restore(const Str &dir) {
      // Only accept our own bounded format, even after files have been replaced on disk.
      if (file.size() > 64 || file.compare(0, 6, "IFONE-") || file.size() < 12 ||
          file.compare(file.size() - 4, 4, ".bmp") || file.substr(6, file.size()-10).find_first_not_of("0123456789-") != Str::npos) return false;
      bool missing = false;
      Str buf = read(dir + "/" + file, 54 + 2560 * 2560 * 3, &missing);
      unreadable = buf.empty() && !missing;
      if (buf.size() < 54) return false;
      auto get = [&](int off) {
        const auto *p = (const uint8_t *)buf.data() + off;
        return (uint32_t)p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
      };
      if (get(18) < 1 || get(18) > 2560 || get(22) < 1 || get(22) > 2560) return false;
      w = (int)get(18); h = (int)get(22);
      if (buf.size() != 54 + (size_t)stride(w) * h || buf.compare(0, 54, header())) return false;
      rgb.resize((size_t)w * h * 3);
      for (int j = 0; j < h; j++) {
        const uint8_t *src = (const uint8_t *)buf.data() + 54 + j * stride(w);
        uint8_t *d = rgb.data() + (size_t)j * w * 3;
        for (int k = 0; k < w * 3; k += 3) d[k] = src[k + 2], d[k + 1] = src[k + 1], d[k + 2] = src[k];
      }
      sample();
      info.saved = true;
      return true;
    }
  };
  Str root, album, last, error;
  Str names[PHOTOS], caption[PHOTOS], date[PHOTOS];
  GLuint photo[PHOTOS] = {};
  bool keepName[PHOTOS] = {};
  int request = -1;
  bool pending = false;
  Shot result;
  std::future<Picture> writer, loader;
  std::future<bool> settings;
  bool indexError = false;
  int restoreAt = 0;
  template<class T> static bool ready(const std::future<T> &job) {
    return job.valid() && job.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
  }
  void start(OS &os, const Str &dir) {
    if (dir.empty()) { error = "No save folder. Photos last until exit."; return; }
    root = dir;
    error.clear();
    album = root + "/IFONE Photos";
#ifdef _WIN32
    _wmkdir(plat::utf16(root.c_str()).c_str());
    _wmkdir(plat::utf16(album.c_str()).c_str());
    if (_waccess(plat::utf16(album.c_str()).c_str(), 2))
#else
    for (size_t i = 1; i <= album.size(); i++)
      if (i == album.size() || album[i] == '/') mkdir(album.substr(0, i).c_str(), 0755);
    if (::access(album.c_str(), W_OK | X_OK))
#endif
      error = "Photo folder is read-only. Photos last until exit.";
    bool missing = false;
    Str data = Picture::read(root + "/ifone.txt", 1024 * 1024, &missing);
    if (missing) return;
    // Do not replace an unreadable or unsupported phone index with a fresh empty album.
    const size_t end = data.find('\n', 8);
    if (data.compare(0, 15, "IFONE 1\nIFONE1 ") || end == Str::npos || end < 19 ||
        data.compare(end - 4, 4, " END") || data.back() != '\n' ||
        std::count(data.begin(), data.end(), '\n') != 2 + 3 * PHOTOS) {
      root.clear();
      album.clear();
      error = "Existing IFONE index unavailable. Saving disabled this session.";
      return;
    }
    size_t i = 8;
    auto line = [&]() -> Str {
      size_t e = data.find('\n', i);
      if (e == Str::npos) return {};
      Str q = data.substr(i, e - i); i = e + 1; return q;
    };
    Str state = line();
    if (!state.empty()) os.load(state);
    for (int j = 0; j < PHOTOS; j++) {
      names[j] = line(); caption[j] = line(); date[j] = line();
      if (names[j].size() > 64 || caption[j].size() > 128 || date[j].size() > 64) names[j].clear();
    }
  }
  void drop(int slot) {
    if (slot < 0 || slot >= PHOTOS) return;
    if (photo[slot]) glDeleteTextures(1, &photo[slot]);
    photo[slot] = 0;
    if (keepName[slot]) return;  // a temporary replacement must not orphan the previous file
    names[slot].clear(); date[slot].clear(); caption[slot].clear();
  }
  void install(Picture &p) {
    const int slot = p.info.slot;
    if (photo[slot]) glDeleteTextures(1, &photo[slot]);
    glActiveTexture(GL_TEXTURE0 + TU_A);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    std::vector<uint8_t> px((size_t)p.w*p.h*4,255);
    for(size_t i=0;i<px.size()/4;i++) memcpy(&px[4*i],&p.rgb[3*i],3);
    photo[slot] = makeTex(p.w, p.h, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  }
  Str manifest(OS &os, const Picture *add = nullptr) const {
    Str data = "IFONE 1\n" + os.save() + "\n";
    for (int j = 0; j < PHOTOS; j++) {
      if (add && add->info.slot == j)
        data += add->file + "\n" + add->info.where + "\n" + add->info.when + "\n";
      else
        data += names[j] + "\n" + caption[j] + "\n" + date[j] + "\n";
    }
    return data;
  }
  void capture(const Target &road, OS &os) {
    if (request < 0 || writer.valid() || pending) return;
    Picture p;
    const int slot = p.info.slot = request;
    request = -1;
    const float size = std::min(1.f, 2560.f / std::max(road.w, road.h));
    p.w = std::max(1, (int)lroundf(road.w * size));
    p.h = std::max(1, (int)lroundf(road.h * size));
    glActiveTexture(GL_TEXTURE0 + TU_A);
    // Metal resolves MSAA but has no arbitrary scaling blit. Read once on shutter, then pack the bounded album image.
    glBindFramebuffer(GL_READ_FRAMEBUFFER,road.fb);
    std::vector<uint8_t> rgba((size_t)road.w*road.h*4);
    glReadPixels(0,0,road.w,road.h,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
    p.rgb.resize((size_t)p.w*p.h*3);
    for(int y=0;y<p.h;y++) for(int x=0;x<p.w;x++)
      memcpy(&p.rgb[((size_t)y*p.w+x)*3],&rgba[((size_t)(y*road.h/p.h)*road.w+x*road.w/p.w)*4],3);
    drop(slot);
    install(p);
    p.info.where = gMap.nameAt(hero.p);
    std::tm now = localClock();
    p.info.when = fmt("%04d-%02d-%02d %02d:%02d", now.tm_year + 1900, now.tm_mon + 1, now.tm_mday, now.tm_hour, now.tm_min);
    long long id = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    p.file = fmt("IFONE-%lld-%02d.bmp", id, slot);
    // The file and the album entry must both succeed before the OS can show "Saved".
    // Take the OS snapshot here, then serialize index writes on the worker, never the GL thread.
    last = manifest(os, &p);
    writer = std::async(std::launch::async, [p = std::move(p), dir = album, base = root,
                         data = last, prior = std::move(settings)]() mutable {
      p.sample();
      p.exported = p.write(dir);
      if (prior.valid()) prior.wait();
      p.info.saved = p.exported && data.size() <= 1024 * 1024 && Saves::write(base, "ifone.txt", data);
      return std::move(p);
    });
  }
  bool finishShot(bool wait) {
    if (!writer.valid() || (!wait && !ready(writer))) return false;
    Picture p = writer.get();
    result = p.info;
    pending = true;
    if (!result.saved) {
      last.clear();
      error = p.exported ? "BMP exported, but the album entry could not be saved." : "Could not write photo. In memory until exit.";
    } else {
      indexError = false;
      keepName[result.slot] = false;
      names[result.slot] = p.file;
      caption[result.slot] = result.where;
      date[result.slot] = result.when;
      error.clear();
    }
    return true;
  }
  void pump(OS &os) {
    if (ready(loader)) {
      Picture p = loader.get();
      const int j = p.info.slot;
      if (p.file == names[j] && !photo[j]) {
        if (p.info.ok) { install(p); os.restore(p.info); }
        else if (p.unreadable) keepName[j] = true;  // retry on restart unless a new picture is saved
        else names[j].clear();
      }
    }
    // One file at a time; a new exposure always wins over a late restore.
    while (!loader.valid() && restoreAt < PHOTOS) {
      int j = restoreAt++;
      if (names[j].empty() || photo[j]) continue;
      Picture p;
      p.file = names[j]; p.info.slot = j; p.info.when = date[j]; p.info.where = caption[j];
      loader = std::async(std::launch::async, [p = std::move(p), dir = album]() mutable {p.restore(dir); return std::move(p);});
    }
  }
  void keep(OS &os, bool quit = false) {
    if (root.empty() || writer.valid()) return;
    if (settings.valid()) {
      if (!quit && !ready(settings)) return;
      indexError = !settings.get();
      if (indexError) last.clear();
    }
    Str data = manifest(os);
    if (data.size() > 1024 * 1024) {
      indexError = true;
      return;
    }
    if (data == last) return;
    last = data;
    if (quit) {
      if (!Saves::write(root, "ifone.txt", data)) {
        last.clear();
        fprintf(stderr, "IFONE: failed to update ifone.txt at shutdown. The previous index is intact.\n");
      }
    } else settings = std::async(std::launch::async, [dir = root, data = std::move(data)] {return Saves::write(dir,"ifone.txt", data);});
  }
};
struct Shell : Host {
  IFoneCase::Stage stage;
  Gallery gallery;
  OS os;
  bool started = false, raised = false, pressed = false, camera = false, shifted = false;
  float motion = 0, t = 0, saveIn = 0, cursorVisible = 0, repeatIn = 0, zoom = 1, yaw = 0, pitch = 0, aspect = 16.f / 9;
  float touchAge = 1;
  bool warned = false;
  int repeating = 0, forwarding[261] = {};
  vec2 cursor{360,420};
  bool active() const { return raised || motion > 0; }
  int calendarYear = -1, calendarDay = -1;
  bool h24 = true;
  Str dayLabel;
  // Do not change the process locale. The game's numbers and saves use decimal points.
  void calendar(const std::tm &q) {
    calendarYear = q.tm_year;
    calendarDay = q.tm_yday;
    char date[128]{};
#ifdef _WIN32
    dayLabel = plat::regionalDate(q.tm_year + 1900, q.tm_mon + 1, q.tm_mday, h24);
    if (!dayLabel.empty()) return;
#else
    char style[96]{};
    // Ask for an evening time whose hour is unambiguous in either notation.
    std::tm probe = q;
    probe.tm_hour = 23; probe.tm_min = 17; probe.tm_sec = 45;
    if (locale_t local = newlocale(LC_TIME_MASK, "", nullptr)) {
      if (!strftime_l(style, sizeof style, "%X", &probe, local)) style[0] = 0;
      if (!strftime_l(date, sizeof date, "%a %d %b", &q, local)) date[0] = 0;
      freelocale(local);
    }
    h24 = strstr(style, "11") == nullptr;
#endif
    if (!date[0]) std::strftime(date, sizeof date, "%a %d %b", &q);
    dayLabel = date;
  }
  void clock(Clock &c) override {
    std::tm q = localClock();
    c.year = 1900 + q.tm_year;
    c.mon = q.tm_mon + 1;
    c.day = q.tm_mday;
    c.wday = q.tm_wday;
    c.hour = q.tm_hour;
    c.min = q.tm_min;
    c.sec = q.tm_sec;
    if (calendarYear != q.tm_year || calendarDay != q.tm_yday) calendar(q);
    c.date = dayLabel;
    c.h24 = h24;
  }
  // Camera.freeSlot() can only see photos the async loader has already handed to the OS.
  int camState() override { return gallery.loader.valid() || gallery.restoreAt < PHOTOS ? 0 : 1; }
  num camAspect() override { return aspect; }
  void camOpen(bool on) override {
    camera = on;
    // A new viewfinder starts at 1x in both versions of IFONE.
    L.zoom = zoom = 1;
    if (!on) yaw = pitch = 0;
  }
  void camAim(num dx, num dy, num z) override {
    if (!std::isfinite(dx) || !std::isfinite(dy) || !std::isfinite(z)) return;
    yaw = fmodf(yaw + (float)dx * PI / 180.f, TAU);
    pitch = ::clampf(pitch + (float)dy * PI / 180.f, -1.32f, 1.32f);
    zoom = ::clampf((float)z, 1, 8);
  }
  void camShoot(int slot) override {
    if (slot >= 0 && slot < PHOTOS && gallery.request < 0 && !gallery.writer.valid() && !gallery.pending) gallery.request = slot;
  }
  bool camDone(Shot &s) override {
    if (!gallery.pending) return false;
    s = gallery.result;
    gallery.pending = false;
    return true;
  }
  void photoDrop(int slot) override { gallery.drop(slot); }
  Str storage() override { return gallery.error; }
  void city(City &c) override {
    c = City{};
    c.x0 = MAP_X0; c.z0 = MAP_Z0; c.x1 = MAP_X1; c.z1 = MAP_Z1;
    c.way.reserve(gMap.road.size());
    for (const Road &r : gMap.road) {
      c.way.push_back({r.name, (int)r.kind, r.hw, {}});
      auto &pts = c.way.back().p;
      pts.reserve(r.p.size());
      for (vec3 p : r.p) pts.push_back({p.x, p.z});
    }
    c.area.reserve(gMap.block.size() + 140);
    auto rect = [&](int kind, num l, num t, num r, num b) {
      l = std::max(l, c.x0); t = std::max(t, c.z0);
      r = std::min(r, c.x1); b = std::min(b, c.z1);
      if (l < r && t < b) c.area.push_back({kind, {{l,t}, {r,t}, {r,b}, {l,b}}});
    };
    auto disc = [&](int kind, float x, float z, float rx, float rz) {
      c.area.push_back({kind, {}});
      for (int i = 0; i < 24; ++i) {
        float a = ::TAU * i / 24;
        c.area.back().p.push_back({x + rx * cosf(a), z + rz * sinf(a)});
      }
    };
    rect(4, c.x0, c.z0, NJ_SHORE, c.z1);
    rect(4, SHORE_W, c.z0, SHORE_E, c.z1);
    rect(0, NJ_SHORE, c.z0, SHORE_W, c.z1);
    rect(0, SHORE_E, c.z0, c.x1, c.z1);
    rect(1, PARK_X0, PARK_Z0, PARK_X1, PARK_Z1);
    disc(0, POND.x, POND.y, POND_R, POND_R);
    for (const auto &b : gMap.block) {
      if (b.special == BK_PARK || (b.special == BK_BRYANT && b.n == 41)) continue;
      for (const auto &pad : b.pad) {
        c.area.push_back({2, {}});
        for (auto v : pad) c.area.back().p.push_back({v.x, v.y});
      }
      if (b.special == BK_BRYANT) {
        rect(1, b.x0 + 7, b.z0 + 8, b.x0 + 84, b.z1 - 8);
        rect(3, b.x0 + 96, b.z0 + 10, b.x1 - 8, b.z1 - 10);
      } else if (b.special == BK_GARDEN) {
        disc(3, (b.x0 + b.x1) * .5f - 14, (b.z0 + b.z1) * .5f, 34, 25);
      } else if (b.special != BK_CITY && b.special != BK_SKATE && b.special != BK_TIMES) {
        for (const auto &pad : b.pad) {
          auto footprint = insetPoly(pad, [](vec2) { return 6.f; });
          if (footprint.size() < 3) continue;
          c.area.push_back({3, {}});
          for (vec2 v : footprint) c.area.back().p.push_back({v.x, v.y});
        }
      }
    }
    for (int k = -1; k < 9; ++k)
      for (int i = 0; i < 4; ++i) {
        rect(2, i < 3 ? NJ_AV[i] + 8 : c.x0, k < 0 ? -1240 : NJ_ST[k] + 8,
             i == 0 ? NJ_TOP - 6 : NJ_AV[i-1] - 8, NJ_ST[k+1] - 8);
      }
    rect(3, PIT_X0, PIT_Z0, PIT_X1, PIT_Z1);
    rect(4, NJ_SHORE, YARD_Z0, YARD_X, YARD_Z1);
    rect(3, NJ_SHORE, 482, YARD_X - 30, 545);
    rect(3, NJ_SHORE, 636, YARD_X - 60, 694);
    for (float z : {-452.f, -402.f, -352.f}) rect(4, NJ_SHORE, z, -1186, z+6);
    struct Pier { float west, a, b; int cover; };
    static const Pier piers[] = {{-606,-902,-866,3}, {-700,-676,-618,3}, {-700,-314,-232,3}, {-556,-140,-124,0},
      {-700,2,23,0}, {-650,168,214,1}, {-590,262,274,0}, {-560,320,331,0}, {-520,414,424,0},
      {-540,466,524,3}, {-630,618,676,0}, {-690,772,830,1}, {-566,926,966,0}, {-600,1000,1050,3}};
    for (const auto &p : piers) {
      rect(4, p.west, p.a, SHORE_W, p.b);
      if (p.cover) rect(p.cover, p.west+6, p.a+5, SHORE_W - (p.cover == 1 ? 40 : 14), p.b-5);
    }
    c.area.push_back({3, {{-488,30}, {-618,27}, {-690,37}, {-702,40}, {-702,52}, {-690,56}, {-638,67}, {-512,67}, {-488,61}}});
    for (const auto &m : chart.marks) c.spot.push_back({m.name, m.tier, m.p.x, m.p.y});
    for (const auto &m : chart.fixed)
      if (m.icon == BI_HOSPITAL || m.icon == BI_PRECINCT)
        c.spot.push_back({m.name, m.icon == BI_HOSPITAL ? 2 : 3, m.p.x, m.p.z});
    for (int i = 1; i < SPOT_N; ++i) c.spot.push_back({SPOTS[i].name, 1, SPOTS[i].p.x, SPOTS[i].p.z});
  }

  void where(Fix &f) override {
    f = {hero.p.x, hero.p.z, hero.yaw, ::len(::flat(hero.v)), hero.riding()};
  }

  // Keep the expensive lane search off the drawing thread. The worker only reads the
  // road network, which is immutable after W.init(). The player and streamed solids
  // are sampled here on the game thread, never in the worker.
  struct PhonePath {
    vec3 from{}, to{1e9f, 0, 0}, heading{};
    bool riding = false;
    std::vector<vec3> line;
  } nav;
  std::future<PhonePath> navJob;
  static vec3 navPoint(num px, num pz) {
    float x = ::clampf((float)px, MAP_X0, MAP_X1), z = ::clampf((float)pz, MAP_Z0, MAP_Z1);
    float h = W.cell.empty() ? terrainY(x, z) : W.ground(x, z, 200).y;
    if (x >= NJ_AV[0] && x <= avX(A10) && fabsf(z - BR_Z) <= BR_HW) h = bridgeY(x);
    return {x, std::max(0.f, h), z};
  }
  static PhonePath directions(vec3 a, vec3 b, vec3 dir, bool riding) {
    PhonePath path{a, b, dir, riding, {}};
    auto p = gMap.route(a, b, dir);
    if (p.empty()) {
      // The short-range lane index does not reach into parks, piers and the quarry.
      // Project to the closest actual street at either end, then ask the same router.
      auto street = [](vec3 pos) {
        float best = 1e30f;
        vec3 q = pos;
        for (const auto &road : gMap.road)
          for (size_t i = 1; i < road.p.size(); ++i) {
            vec3 x = road.p[i-1], v = road.p[i] - x;
            vec3 span = ::flat(v);
            float t = ::sat(::dot(::flat(pos-x), span) / std::max(.001f, ::dot(span, span)));
            vec3 candidate = x + v * t;
            float d = ::dot(candidate-pos, candidate-pos);
            if (d < best) { best = d; q = candidate; }
          }
        return q;
      };
      vec3 start = street(a), end = street(b);
      p = gMap.route(start, end, dir);
      if (p.empty()) return path;
    }
    // Merge tiny turn samples and straight runs to keep the overlay cheap to draw.
    auto &line = path.line;
    line.push_back(a);
    for (vec3 v : p) {
      if (::len(::flat(v - line.back())) < 1.f) continue;
      while (line.size() > 1) {
        vec3 u = ::flat(line.back() - line[line.size()-2]), w = ::flat(v - line.back());
        if (::dot(u, w) <= 0 || fabsf(u.x*w.z - u.z*w.x) > .6f * ::len(u+w)) break;
        line.pop_back();
      }
      line.push_back(v);
    }
    if (line.size() > 1 && ::len(::flat(b-line.back())) < 1.f) line.back() = b;
    else line.push_back(b);
    return path;
  }
  bool route(num x, num z, Vec<Pt> &out) override {
    out.clear();
    if (!std::isfinite(x) || !std::isfinite(z) || gMap.lane.empty()) return true;
    // Convert once. Requests are doubles, but the lane graph uses float coordinates.
    x = ::clampf((float)x, MAP_X0, MAP_X1);
    z = ::clampf((float)z, MAP_Z0, MAP_Z1);
    vec3 a = hero.p, dir{};
    bool riding = hero.riding();
    if (riding) dir = ::len(::flat(hero.v)) > 3 ? ::norm(::flat(hero.v)) : ::yawDir(hero.yaw);
    auto matches = [&](const PhonePath &p) { return p.riding == riding && x == p.to.x && z == p.to.z; };
    if (navJob.valid() && navJob.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
      auto fresh = navJob.get();
      if (matches(fresh)) nav = std::move(fresh);  // discard a superseded request
    }
    bool same = matches(nav);
    float moved = ::len(::flat(a - nav.from));
    if (!navJob.valid() && (!same || moved > (riding ? 18.f : 8.f) || (riding && ::dot(dir, nav.heading) < 0)))
      navJob = std::async(std::launch::async, directions, a, navPoint(x, z), dir, riding);
    if (!same || moved > 50) return false;
    if (nav.line.size() < 2) return !navJob.valid();
    // Keep the start attached to the live player while an updated route is pending.
    const auto &p = nav.line;
    size_t first = 0;
    float best = 1e9f;
    for (size_t i = 0; i + 1 < p.size() && i < 12; ++i) {
      vec3 e = ::flat(p[i+1]-p[i]), v = ::flat(a-p[i]);
      float t = ::sat(::dot(v,e) / std::max(.001f, ::dot(e,e)));
      float d = ::len(v-e*t);
      if (d < best) { best = d; first = i; }
    }
    out.reserve(p.size() - first);
    out.push_back({a.x, a.z});
    for (size_t i = first + 1; i < p.size(); ++i) out.push_back({p[i].x, p[i].z});
    return true;
  }
  void pin(bool on, num x, num z) override {
    if (on && (!std::isfinite(x) || !std::isfinite(z))) return;
    if (on) {
      vec3 q = navPoint(x, z);
      if (gDash.pinOn && ::len(q-gDash.pin) < .01f) return;
      gDash.pin = q;
    } else if (!gDash.pinOn) return;
    gDash.pinOn = on;
    // The radar, pause map, and save data already share gDash.pin. A mission
    // remains the active guidance line while its objective takes precedence.
    if (!gDash.goalOn) {
      chart.way.clear();
      chart.wayAt = 0;
      chart.rn = 0;
      chart.wayT = 9;
    }
  }
  void release() {
    os.pointer(3, cursor.x, cursor.y);  // cancels the gesture and resets the keyboard
    pressed = false;
    touchAge = 1;
    shifted = false;
  }
  void type(int c) {
    char v = (char)c;
    if (shifted) {
      if (v >= 'a' && v <= 'z') v -= 'a' - 'A';
      else {
        static const char *from = "1234567890-=[]\\;',./`", *to = "!@#$%^&*()_+{}|:\"<>?~";
        if (const char *p = strchr(from, v)) v = to[p - from];
      }
    }
    os.text(v);
  }
  void resetKeys() override {
    for (int &k : forwarding) k = 0;
    repeating = 0;
  }
  bool forwarded(int code) const {
    for (int other : forwarding)
      if (other == code) return true;
    return false;
  }
  void input(int c, bool d) {
    if (!started || c <= 0 || c > 260) return;
    if (c == 260) shifted = d;
    if (!d) {
      const int previous = forwarding[c];
      forwarding[c] = 0;
      if (previous && !forwarded(previous)) os.key(previous, false);
      if (repeating == c) repeating = 0;
      return;
    }
    if (c == 27 && !os.ready()) { raised = false; return; }
    if (!raised || !os.ready()) return;
    const bool text = os.wantsText(), game = os.wantsKeys();
    if (c >= 32 && c < 127 && text) {
      type(c);
      repeating = c;
      repeatIn = .38f;
      return;
    }
    int k = c == 27 ? KEY_BACK : c == 8 ? KEY_BKSP : c == 9 ? KEY_TAB : (c == '\r' || c == '\n') ? KEY_ENTER :
            c == 256 || (game && c == 'a') ? KEY_LEFT : c == 258 || (game && c == 'd') ? KEY_RIGHT :
            c == 257 || (game && c == 'w') ? KEY_UP : c == 259 || (game && c == 's') ? KEY_DOWN :
            c == 32 ? KEY_A : c == 260 && !text ? KEY_B : 0;
    if (k) {
      if (!forwarded(k)) os.key(k, true);  // W and Up can be held at the same time
      forwarding[c] = k;
      if (text && c == 8) repeating = c, repeatIn = .38f;
    } else if (c >= 32 && c < 127 && !game) type(c);
  }
  void frame(Input &in, float dt, bool allowed) {
    if (in.hit[K_PHONE] && allowed) {
      raised = !raised;
      if (raised && !started) {
        started = true;
        os.boot(this, 2002);
        gallery.start(os, saves.off ? Str() : saves.dir);
        audioReady.store(true, std::memory_order_release);
      }
      if (!raised) release();
      else cursorVisible = 0;
    }
    in.hit[K_PHONE] = false;
    if (!started) return;
    if (gallery.finishShot(false)) saveIn = 0;
    if (os.closeRequested || !allowed) {
      if (raised) release();
      raised = os.closeRequested = false;
    }
    bool owned = active();
    if (owned) {
      t += dt;
      motion = ::sat(motion + dt * (raised ? 1.f / 2.45f : -1.f / .88f));
      os.power(motion);
      if (raised && os.ready()) {
        cursorVisible -= dt;
        touchAge = std::min(1.f, touchAge + dt);
        if (in.mx || in.my || in.hit[K_FIRE]) {
          cursorVisible = 2.35f;
          cursor.x = ::clampf(cursor.x + in.mx * 1.16f, 0, 719.99f);
          cursor.y = ::clampf(cursor.y + in.my * 1.16f, 0, 839.99f);
          os.pointer(1, cursor.x, cursor.y);
        }
        if (!pressed && in.hit[K_FIRE]) {
          os.pointer(0, cursor.x, cursor.y);
          pressed = true;
          touchAge = 0;
        }
        if (pressed && !in.down[K_FIRE]) os.pointer(2, cursor.x, cursor.y), pressed = false;
        if (in.hit[K_AIM]) os.key(KEY_BACK, true), os.key(KEY_BACK, false);
        if (repeating && os.wantsText() && (repeatIn -= dt) <= 0) {
          repeatIn = .049f;
          if (repeating == 8) os.key(KEY_BKSP, false), os.key(KEY_BKSP, true);
          else type(repeating);
        }
      }
      // The game still advances at 120 Hz. A held key or shutter press must not escape on close.
      in.mx = in.my = 0;
      memset(in.hit, 0, sizeof in.hit);
      if (!active()) {
        release();
        stage.releaseTargets();
        in = Input();
        saveIn = 0;
      }
    }
    // The sequencer has its own audio clock. A folded phone needs no UI ticks, even while a photo is pending.
    if (owned) {
      // The shutter cannot accept another press while the previous frame is being written.
      if (gallery.writer.valid() || gallery.request >= 0) L.busy = std::max(L.busy, num(.25));
      os.tick(dt);
    }
    // Collect the last settings write even if the player already folded the phone.
    if ((owned || saveIn <= 0 || gallery.settings.valid()) && (saveIn -= dt) <= 0) {
      gallery.keep(os);
      saveIn = 3.f;
    }
    // Settings, mail and patterns share the photo index. A failure matters
    // even if the player never opens Camera. Warn once per opening.
    if (!raised || (!gallery.root.empty() && !gallery.indexError))
      warned = false;
    else if (!warned && os.ready() && S.sayT <= 0) {
      say("IFONE cannot save changes. They may be lost on exit.");
      warned = true;
    }
  }
  bool nearEye() const { return motion >= .155f && hero.mode != PM_RAGDOLL && hero.mode != PM_ENTER; }
  void lens(View &v, ::Snap &s) const {
    if (!active()) return;
    float a = ::smooth(.015f,.22f,motion);
    vec3 dir = ::norm(v.at-v.eye);
    if (s.mode != PM_RAGDOLL && s.mode != PM_ENTER) {
      vec3 eye = s.sk.j[J_HEAD] + vec3{0,.052f,0} + ::yawDir(hero.yaw) * .067f;
      vec3 look = ::yawDir(mcam.yaw) * cosf(mcam.pitch) + vec3{0,-sinf(mcam.pitch),0};
      if ((s.mode == PM_CAR || s.mode == PM_BIKE) && s.veh >= 0 && s.veh < VEH_MAX) {
        const VehS &ride = s.veh_[s.veh];
        if (ride.kind >= 0) {
          // Follow the actual driver's head and the deformation of the seat, on either side of the cabin.
          const bool car = VEH[ride.kind].cls == VC_CAR;
          vec3 head = car ? driverSkel(ride).j[J_HEAD] : s.sk.j[J_HEAD];
          eye = head + qrot(ride.q, {.079f,.043f,0});
          look = qrot(ride.q, {1,-.027f,0});
        }
      }
      v.eye = ::lerp(v.eye,eye,a);
      // Arc in yaw, even if the previous chase camera was looking exactly backwards.
      float from = atan2f(dir.z, dir.x), turn = atan2f(look.z, look.x) - from;
      float bearing = from + atan2f(sinf(turn), cosf(turn)) * a;
      float elevation = ::lerp(asinf(::clampf(dir.y,-1,1)), asinf(::clampf(look.y,-1,1)), a);
      dir = ::yawDir(bearing) * cosf(elevation) + vec3{0,sinf(elevation),0};
    }
    if (camera) {
      float y = atan2f(dir.z, dir.x) + yaw, p = ::clampf(asinf(::clampf(dir.y,-1,1)) + pitch, -1.4f,1.4f);
      dir = ::yawDir(y) * cosf(p) + vec3{0,sinf(p),0};
      v.fov = 2 * atanf(tanf(v.fov * .5f) / zoom);
    }
    v.at = v.eye + dir * 12;
    v.dof = 0;
    if (nearEye()) v.live = false, s.flags |= SNF_HIDE;
  }
  void present(GLuint fb, int w, int h) {
    aspect = w / (float)h;
    gallery.pump(os);
    // The tap handler runs inside draw(). Submit it before the next event can quit the game.
    // The boot clock advances in tick(). Both screens face inward while the
    // hinge is shut. Build the first visible frame at its actual boot time.
    static const Frame blank;
    const Frame &screen = motion <= IFoneCase::Stage::hingeStart && !os.ready() ? blank : os.draw();
    gallery.capture(stage.road, os);
    vec2 mouse = cursorVisible > 0 || pressed ? cursor : vec2{-200,-200};
    const float pulse = ::smooth(0, .032f, touchAge) * (1 - ::smooth(.032f, .174f, touchAge));
    stage.draw(fb, t, motion, mouse, std::max(pulse, pressed ? .47f : 0.f), screen, gallery.photo);
  }
  void quit() {
    if (!started) return;
    gallery.finishShot(true);
    gallery.keep(os,true);
  }
};
static Shell phone;
static void savePhone() { phone.quit(); }
static bool takingKeys() { return phone.active(); }
static void key(int code, bool down) { phone.input(code, down); }
static void release() { if (phone.started) phone.release(); }
}  // namespace IFone
