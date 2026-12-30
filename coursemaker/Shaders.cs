// GT5 Course Maker: the 3D view's shaders. All light is worked out in plain (linear) numbers and turned into screen colours
// at the end of each one, so the edges can be smoothed by the graphics card.
namespace Gt5CourseMaker
{
    static class Shaders
    {
        const string Head = @"#version 330 core
uniform mat4 uVP, uView; uniform vec3 uEye, uSun, uSunCol, uZenith, uHaze, uBounce; uniform float uFog, uExposure, uCloud, uWet, uNight, uTime, uLift, uGrey; vec3 soft(vec3 a){ a*=uLift; return mix(a,vec3(dot(a,vec3(.3,.59,.11))),uGrey); }
uniform mat4 uSh[3]; uniform sampler2DArrayShadow uShadow; uniform sampler2D uRough; uniform vec3 uLampAt, uLampDir, uReach; uniform float uLamp;
";
        const string Light = @"
vec3 sky(vec3 d){ float h=max(d.y,0.); float m=max(dot(d,uSun),0.);
  vec3 c=mix(uHaze,uZenith,1.-exp(-h*4.6)); c+=uSunCol*(pow(m,6.)*.045+pow(m,48.)*.10)*(1.-uCloud*.8)*exp(-h*1.2); return c; }
vec3 tone(vec3 c){ c*=uExposure; c=(c*(2.51*c+.03))/(c*(2.43*c+.59)+.14); c=mix(vec3(dot(c,vec3(.3,.59,.11))),c,.97); return pow(clamp(c,0.,1.),vec3(1./2.2)); }
float shade(vec3 p, vec3 n, float dist){
  int k = dist<uReach.x ? 0 : dist<uReach.y ? 1 : 2; if(dist>uReach.z) return 1.;
  for(;k<3;k++){ vec4 q=uSh[k]*vec4(p+n*(k==0?.05:k==1?.16:.6),1.); vec3 s=q.xyz*.5+.5; if(any(lessThan(s.xy,vec2(.01)))||any(greaterThan(s.xy,vec2(.99)))||s.z>1.) continue;
    float a=0.; float t=1./2048.; for(int y=-1;y<=1;y++) for(int x=-1;x<=1;x++) a+=texture(uShadow,vec4(s.xy+vec2(x,y)*t*1.2,float(k),s.z-.0006)); a/=9.;
    return k==2? mix(a,1.,smoothstep(uReach.z*.74,uReach.z,dist)) : a; }
  return 1.; }
vec3 lamps(vec3 p, vec3 n){ if(uLamp<=0.) return vec3(0.); vec3 v=p-uLampAt; float d=length(v); vec3 l=v/max(d,.01); float c=dot(l,uLampDir); vec2 e=vec2(dot(l,normalize(vec3(-uLampDir.z,0.,uLampDir.x))),l.y-uLampDir.y);
  float b=exp(-e.x*e.x*9.)*exp(-max(e.y+.02,0.)*30.)*step(0.,c); return vec3(1.,.95,.84)*uLamp*b*max(dot(n,-l),.12)*26./(1.+d*d*.012); }
vec3 lit(vec3 albedo, vec3 n, vec3 p, float sh, float ao){ float d=max(dot(n,uSun),0.); vec3 amb=soft(mix(uBounce,uZenith*.62+uHaze*.42,n.y*.5+.5)); return albedo*(uSunCol*d*sh+amb*ao+lamps(p,n)); }
vec3 haze(vec3 c, vec3 p){ vec3 v=p-uEye; float d=length(v); vec3 r=v/max(d,.001); float f=1.-exp(-pow(d*uFog,1.25)); return mix(c,sky(normalize(vec3(r.x,max(r.y,.02),r.z))),f); }
";
        const string GroundVs = Head + @"
in vec3 aPos, aNrm; in vec4 aDat, iA; out vec3 P,N; out vec4 D,E;
void main(){ P=aPos; N=aNrm; D=aDat; E=iA; gl_Position=uVP*vec4(aPos,1.); }";
        const string GroundFs = Head + Light + @"
in vec3 P,N; in vec4 D,E; out vec4 O;
uniform vec3 cGrass,cGrass2,cField,cDirt,cRock,cRoad,cWood; uniform float uFields,uSnow,uSea; uniform int uSurface; uniform float uLine,uGoal; uniform float uBlue; uniform float uInset,uYellow; uniform vec4 uMark; uniform float uClosed;
float rough(vec2 p,float s,int c){ vec4 t=texture(uRough,p/s); return c==0?t.r:c==1?t.g:c==2?t.b:t.a; }
float edge(float a,float w,float x){ float f=max(fwidth(x),.0001); return clamp((w-abs(x-a))/f+.5,0.,1.); }
vec3 land(vec3 p, vec3 n, float off, float wood, out float bump){
  float a=rough(p.xz,310.,1), b=rough(p.xz,61.,1), c=rough(p.xz,9.5,1), d=rough(p.xz,2.1,1), f=rough(p.xz,.9,0);
  vec3 g=mix(cGrass,cGrass2,smoothstep(.25,.75,a*.55+b*.45));
  // fields in patches of their own colour, with rows
  vec2 q=mat2(.93,.37,-.37,.93)*p.xz; q+=vec2(26.,-18.)*a; vec2 cell=floor(q/vec2(170.,120.)); float h=fract(sin(dot(cell,vec2(12.98,78.2)))*43758.5);
  float inField=step(h,uFields)*smoothstep(16.,40.,off)*(1.-smoothstep(.2,.6,wood)); vec2 fr=fract(q/vec2(170.,120.)); inField*=smoothstep(0.,.015,min(min(fr.x,1.-fr.x),min(fr.y,1.-fr.y)));
  float h2=fract(h*57.3); vec3 fc=mix(cField,mix(cGrass,cGrass2,h2),step(.55,h2)*.8)*(.86+.3*fract(h*13.7)); float rows=sin((h2>.5?q.x:q.y)*3.9)*.5+.5; float far=length(p-uEye); fc*=1.-.17*rows*exp(-far*.012);
  g=mix(g,fc,inField*.9);
  float blades=rough(p.xz,.31,1), straw=rough(p.xz*vec2(1.,1.3),1.15,1); g*=.46+.26*b+.24*c+.22*d*exp(-far*.01)+(.34*(blades-.5)+.30*(straw-.5))*exp(-far*.035); g=mix(g,g*vec3(1.13,1.05,.78),smoothstep(.55,.8,c)*.6);
  g=mix(g,mix(mix(cGrass2*.42,cDirt*.5,.45),cWood,smoothstep(260.,800.,far))*(.7+.6*c),smoothstep(.3,.8,wood)*mix(.75,.6,smoothstep(500.,2500.,far))*(1.-uSnow*.4));
  float steep=smoothstep(.80,.60,n.y); if(uSnow>.5) steep=max(steep,smoothstep(.955,.86,n.y+(b-.5)*.09+(c-.5)*.05)*smoothstep(150.,500.,off)); g=mix(g,cRock*(.6+.7*c)*(.8+.4*d),steep*(1.-.12*uSnow));
  bump=(d-.5)*.5+(f-.5)*.35; if(uSnow>.5) g*=1.-.05*c; return g; }
void main(){
  vec3 n=normalize(N); float dist=length(P-uEye); float bump=0.; vec3 col; float ao=1., gloss=0., spec=.0; float near=exp(-dist*.03);
  bool strip=D.w>.5; float off=strip?E.w:D.x, wood=strip?D.w-1.:D.y; { float wn=rough(P.xz,37.,1)*.6+rough(P.xz,9.,1)*.4; wood=clamp(wood+(wn-.5)*5.5*wood*(1.-wood),0.,1.); }
  col=land(P,n,off,wood,bump);
  if(strip){
    float u=D.x, v=D.y, hw=D.z, au=abs(u);
    float w1=rough(vec2(u,v),7.3,1), w2=rough(vec2(u,v),1.7,1), g0=rough(vec2(u,v),.55,0), pebble=rough(vec2(u,v),2.2,2);
    // the ground beside the road: worn earth and gravel, then grass
    float worn=smoothstep(2.6,.2,au-hw+ (w1-.5)*2.4 + (w2-.5)*.8); vec3 earth=mix(cDirt,cDirt*vec3(1.12,1.08,1.),w1)*(.66+.3*w2+.34*pebble); if(uSnow>.5) earth=cGrass*(.86+.12*w2);
    col=mix(col,earth,worn*.92); bump=mix(bump,(pebble-.4)*.9,worn);
    float r=clamp((hw-au)/max(fwidth(u),.004)+.5,0.,1.);
    vec3 road; float rb=0.; float lineAt=E.x*hw; float dry=1.-uWet;
    float track=exp(-pow((u-lineAt-.78)/.42,2.))+exp(-pow((u-lineAt+.78)/.42,2.)); float band=exp(-pow((u-lineAt)/2.1,2.));
    if(uSurface==0){
      float g1=rough(vec2(u,v),1.31,0); float grain=.5+(g0-.5)*.62*exp(-dist*.05)+(g1-.5)*.75*exp(-dist*.022); road=cRoad*(.60+.20*w1+.14*w2+.62*(grain-.5)+.28*(1.-pebble)*exp(-dist*.05)*.5);
      float seam=smoothstep(.035,.0,abs(u-hw*.02+.1*(w1-.5))); road*=1.-.28*seam*step(.35,w1);
      float patchy=step(.80,rough(vec2(floor(u/3.4)*3.4,floor(v/9.)*9.),173.,3)); road*=1.-.13*patchy;
      road*=1.-.20*band-.12*track*(.6+.8*w1); road=mix(road,road*vec3(1.05,1.02,.97),w1);
      rb=(grain-.5)*.8+(w2-.5)*.25; spec=.10+.10*band; gloss=24.;
      float wear=smoothstep(.22,.5,w2*.6+g0*.5+.12*w1);
      vec3 paint=vec3(.78,.78,.75)*(.86+.2*w1);
      float ln=edge(hw-uInset+.07*(w1-.5)+.03*(w2-.5),.085,au)*wear;
      float atLine=v-uLine;
      if(uBlue>.5 && u<0. && atLine>-230. && atLine<200. && abs(atLine)>1.5){ float sl=fract((v-(u+hw)*1.1)/6.5); road=mix(road,vec3(.10,.36,.72)*(.85+.3*w2),edge(hw-1.35,.24,-u)*step(sl,.42)*wear*.95); }
      road=mix(road,paint,ln*.92); if(uYellow>.5) road=mix(road,vec3(.66,.25,.02)*(.86+.2*w1),edge(.11,.05,au)*wear*.92);
      road*=1.-.62*smoothstep(350.,1300.,dist);             // from far above it stands out, as on a map
      if(abs(v-uGoal)<.6){ vec2 gq=floor(vec2(u,v-uGoal)/.6); road=mix(road,mix(vec3(.82),vec3(.03),mod(gq.x+gq.y,2.)),(.8+.2*wear)*step(au,hw-.35)); }
      if(atLine>-190. && atLine<150.){
        float dash=edge(0.,.07,u)*step(fract(v/9.),.42)*wear*(1.-uYellow); road=mix(road,paint,dash*.85*step(.7,abs(atLine)));
        float ck=step(abs(atLine),.6); vec2 cq=floor(vec2(u,atLine)/.6); float dark=mod(cq.x+cq.y,2.); road=mix(road,mix(vec3(.82),vec3(.03),dark),ck*(.8+.2*wear)*step(au,hw-.35));
        float slot=(-atLine-7.); if(slot>0. && slot<128.){ float k=floor(slot/8.), side=mod(k,2.)<.5?1.:-1., z=slot-k*8.; float cu=u-side*hw*.42; float bar=step(z,.16)*step(abs(cu),1.25)+step(z,1.1)*(edge(1.25,.07,abs(cu))); road=mix(road,paint,min(1.,bar)*.9*wear); }
      }
    } else if(uSurface==1){
      float peb=mix(.5,pebble,exp(-dist*.02)); road=cRoad*(.55+.30*w1+.26*w2+.20*peb+.10+.2*(g0-.5)); float ruts=exp(-pow((abs(u-lineAt*.6)-1.05)/.5,2.)); road=mix(road,road*vec3(1.18,1.14,1.06),ruts*.55); road*=1.-.18*exp(-pow((u-lineAt*.6)/.45,2.)); float soft=smoothstep(hw,hw-1.6,au+(w1-.5)*1.3); road=mix(earth*.96,road,soft); rb=(peb-.4)*.45+(g0-.5)*.7; spec=.02; gloss=8.;
    } else {
      float ruts=exp(-pow((abs(u-lineAt*.6)-1.)/.62,2.)); road=cRoad*(.70+.18*w1+.14*w2+.10*(g0-.5)); float str=rough(vec2(u*2.2,v*.07),1.7,1); road=mix(road,vec3(.20,.245,.30)*(.8+.4*w2),clamp(ruts*.75*smoothstep(.15,.6,w1+.25)+smoothstep(.52,.72,str)*.30,0.,.8)); float soft=smoothstep(hw+.1,hw-.7,au+(w1-.5)*.8); road=mix(cGrass*.95,road,soft); rb=(w2-.5)*.9+(g0-.5)*.4; spec=.16; gloss=36.;
    }
    float kerb=u>0.?E.y:E.z;
    if(kerb>.02 && uSurface==0){ float k=edge(hw+.35,.5,au); float st=step(.5,fract(v/3.)); vec3 kc=mix(vec3(.74,.73,.70),vec3(.52,.035,.04),st)*(.75+.35*w2)*(1.-.18*w1); col=mix(col,kc,k); if(k>.5){ bump=0.; spec=.12; gloss=20.; } }
    col=mix(col,road,r); bump=mix(bump,rb,r); if(r<.5&&kerb<.02) spec=0.;
    float wet=uWet*r; col*=1.-.45*wet; ao=1.-.25*smoothstep(1.2,0.,abs(au-hw))*(1.-r)*.5;
    if(uMark.w>0.){ float m=abs(v-uMark.x); if(uClosed>0.) m=min(m,uClosed-m); float g2=smoothstep(uMark.y,uMark.y*.35,m)*uMark.w; col=mix(col,vec3(.9,.09,.10),g2*r*.42); }
  }
  float bn=bump*near; vec3 dx=dFdx(P), dy=dFdy(P); vec3 r1=cross(dy,n), r2=cross(n,dx); float det=dot(dx,r1); vec3 gr=sign(det)*(dFdx(bn)*r1+dFdy(bn)*r2); n=normalize(abs(det)*n-.06*gr);
  float sh=shade(P,normalize(N),dist)*(1.-.0*uCloud);
  if(wood>.3) sh*=mix(1.,.55,smoothstep(150.,420.,dist)*smoothstep(.3,.8,wood));
  vec3 c=lit(col,n,P,sh,ao); vec3 e=normalize(uEye-P); vec3 hv=normalize(e+uSun);
  if(spec>0.) c+=uSunCol*sh*spec*pow(max(dot(n,hv),0.),gloss)*(1.-uCloud*.7);
  if(strip && uWet>0. && abs(D.x)<D.z){ float pud=smoothstep(.45,.7,rough(D.xy,11.,1)*.7+rough(D.xy,3.,1)*.3); vec3 wn=normalize(mix(n,vec3(0.,1.,0.),.55+.4*pud)); float fr=.03+.97*pow(1.-max(dot(e,wn),0.),5.); c=mix(c,sky(reflect(-e,wn)),fr*uWet*(.45+.55*pud)); }
  O=vec4(tone(haze(c,P)),1.); }";

        const string SolidFs = Head + Light + @"
in vec3 P,N; in vec4 D,E; out vec4 O; uniform sampler2DArray uBoards;
void main(){ vec3 n=normalize(N); vec3 e=normalize(uEye-P); if(dot(n,e)<0.&&D.w>.5&&D.w<1.5) n=-n; float dist=length(P-uEye); int m=int(D.w+.5); vec3 a=D.rgb; float sp=0.;
  if(m==3){ a=pow(texture(uBoards,vec3(D.xy,D.z)).rgb,vec3(2.2)); }
  else if(m!=2){ float r=texture(uRough,(P.xz+P.y*vec2(.7,.3))/2.7).g; a*=.86+.28*r; }
  float sh=shade(P,n,dist); vec3 c=lit(a,n,P,sh,1.-.25*max(-n.y,0.));
  if(m==1){ vec3 r=reflect(-e,n); float f=.10+.5*pow(1.-max(dot(e,n),0.),4.); c=mix(c,sky(vec3(r.x,max(r.y,0.),r.z))*.8,f); c+=uSunCol*sh*pow(max(dot(r,uSun),0.),40.)*.7; }
  if(m==2) c=a*3.2; if(m==3) c+=a*uNight*.5;
  O=vec4(tone(haze(c,P)),1.); }";

        const string TreeVs = Head + @"
in vec3 aPos, aNrm; in vec4 aDat, iA, iB; out vec3 P,N; out vec4 D; out float T; uniform float uH; uniform float uSway;
void main(){ float s=iA.w/uH; float c=cos(iB.x), q=sin(iB.x); vec3 p=aPos*s; p=vec3(c*p.x+q*p.z,p.y,-q*p.x+c*p.z); N=vec3(c*aNrm.x+q*aNrm.z,aNrm.y,-q*aNrm.x+c*aNrm.z);
  float f=aPos.y/uH; p.x+=sin(uTime*1.3+iA.x*.3+aPos.y*.7)*.05*f*f*uSway*s; p.z+=cos(uTime*1.1+iA.z*.3+aPos.x)*.05*f*f*uSway*s; P=iA.xyz+p; D=aDat; T=iB.y; gl_Position=uVP*vec4(P,1.); }";
        const string Leafy = @"
vec3 leaf(vec3 a, vec3 n, vec3 p, float deep, float sh){ float d=dot(n,uSun); vec3 e=normalize(p-uEye); float through=pow(max(dot(e,uSun),0.),4.)*.30*deep; float k=max(0.,(d+.35)/1.35); vec3 amb=soft(mix(uBounce,uZenith*.62+uHaze*.42,n.y*.5+.5));
  return a*(uSunCol*(k*sh*(.35+.65*deep)+through*sh)+amb*(.30+.70*deep)+lamps(p,-e)*.5); }";
        const string TreeFs = Head + Light + Leafy + @"
in vec3 P,N; in vec4 D; in float T; out vec4 O; uniform sampler2DArray uLeaf; uniform vec3 cDark,cLight; uniform float uFlat, uSnowy;
void main(){ vec3 n=normalize(N); float dist=length(P-uEye); vec3 a; float al=1.;
  if(D.w<-.5){ float r=texture(uRough,D.xy*vec2(1.,.2)).g; a=vec3(.20,.155,.115)*(.5+.9*r); }
  else { vec4 t=texture(uLeaf,vec3(D.xy,D.w)); al=t.a; a=mix(cDark,cLight,clamp(t.r*.85+(D.z-.6)*.35+(T-.5)*.3,0.,1.)); a*=mix(vec3(.9,1.02,.92),vec3(1.12,1.,.85),T); if(uSnowy>.5) a=mix(a,vec3(.80,.86,.93),smoothstep(.15,.6,n.y+t.r*.35-.3)); }
  float w=fwidth(al); al=clamp((al-.42)/max(w,.02)+.5,0.,1.); if(al<.3) discard;
  if(uFlat>.5){ O=vec4(pow(a,vec3(1./2.2))*(.55+.45*D.z),1.); return; }
  float sh=shade(P,n*2.,dist); vec3 c=D.w<-.5?lit(a,n,P,sh,.7):leaf(a,n,P,D.z,sh); O=vec4(tone(haze(c,P)),al); }";

        // Trees further off: one picture of each, turned to the eye.
        const string CardVs = Head + @"
in vec4 iA, iB; out vec3 P,N; out vec2 U; out float T; uniform float uH, uW, uLayer; uniform vec3 uSide, uUp;
void main(){ vec2 q=vec2((gl_VertexID==1||gl_VertexID==2||gl_VertexID==4)?1.:0.,(gl_VertexID==2||gl_VertexID==4||gl_VertexID==5)?1.:0.); float s=iA.w/uH; vec2 v=vec2((q.x-.5)*uW*s,q.y*uH*1.04*s);
  P=iA.xyz+uSide*v.x+mix(vec3(0.,1.,0.),uUp,.6*(1.-abs(uUp.y)))*v.y; vec3 f=cross(uSide,uUp); N=normalize(uSide*(q.x-.5)*1.7+vec3(0.,1.,0.)*(q.y-.25)*1.1+f*.55); U=vec2(q.x,q.y); T=iB.y; gl_Position=uVP*vec4(P,1.); }";
        const string CardFs = Head + Light + Leafy + @"
in vec3 P,N; in vec2 U; in float T; out vec4 O; uniform sampler2DArray uCards; uniform float uLayer;
void main(){ vec4 t=texture(uCards,vec3(U,uLayer)); if(t.a<.35) discard; vec3 a=pow(t.rgb/max(t.a,.01),vec3(2.2)); a*=mix(vec3(.86,.98,.88),vec3(1.12,1.02,.86),T); float dist=length(P-uEye); vec3 n=normalize(N);
  float sh=shade(P,n*3.,dist); vec3 c=leaf(a*1.25,n,P,.85,sh*mix(1.,.86,smoothstep(100.,500.,dist))); O=vec4(tone(haze(c,P)),clamp((t.a-.35)*3.,0.,1.)); }";

        const string TuftVs = Head + @"
in vec4 iA, iB; out vec3 P; out vec2 U; out float T; out float Y; uniform float uFar;
void main(){ int c=gl_VertexID/6, k=gl_VertexID%6; vec2 q=vec2((k==1||k==2||k==4)?1.:0.,(k==2||k==4||k==5)?1.:0.); float d=distance(iA.xyz,uEye); float s=iA.w*smoothstep(uFar,uFar*.6,d); float a=iB.x+float(c)*1.5708; vec3 r=vec3(cos(a),0.,sin(a));
  P=iA.xyz+r*(q.x-.5)*s*1.5+vec3(0.,q.y*s,0.); float w=q.y*q.y*s*.16; P.x+=sin(uTime*1.7+iA.x*.8)*w; P.z+=cos(uTime*1.3+iA.z*.8)*w; U=vec2(q.x,1.-q.y); T=iB.y; Y=q.y; gl_Position=uVP*vec4(P,1.); }";
        const string TuftFs = Head + Light + Leafy + @"
in vec3 P; in vec2 U; in float T,Y; out vec4 O; uniform sampler2DArray uLeaf; uniform vec3 cGrass,cGrass2,cDry;
void main(){ vec4 t=texture(uLeaf,vec3(U,2.)); float al=clamp((t.a-.4)/max(fwidth(t.a),.02)+.5,0.,1.); if(al<.3) discard; float dist=length(P-uEye); vec3 a=mix(mix(cGrass,cGrass2,T),cDry,smoothstep(.62,.95,fract(T*7.3))*.75)*(.55+.75*t.r)*(.55+.6*Y); float sh=shade(P,vec3(0.,.4,0.),dist); vec3 c=leaf(a,vec3(0.,1.,0.),P,.5+.5*Y,sh); O=vec4(tone(haze(c,P)),al); }";

        const string SkyVs = @"#version 330 core
out vec2 U; void main(){ vec2 q=vec2(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.); U=q; gl_Position=vec4(q,1.,1.); }";
        const string SkyFs = Head + Light + @"
in vec2 U; out vec4 O; uniform mat4 uInv; uniform float uSeaAt;
void main(){ vec4 a=uInv*vec4(U,1.,1.), b=uInv*vec4(U,-1.,1.); vec3 d=normalize(a.xyz/a.w-b.xyz/b.w); vec3 c=sky(d); float m=dot(d,uSun);
  c+=uSunCol*smoothstep(.99985,.99993,m)*14.*(1.-uCloud)*(1.-uNight);
  if(uNight>.2 && d.y>0.){ vec2 q=d.xz/(d.y+.35)*7.; float s=texture(uRough,q*.9).r*texture(uRough,q*1.7+.3).r; c+=vec3(.9,.95,1.)*smoothstep(.66,.8,s)*uNight*(1.-uCloud)*.35; }
  if(d.y>.005){ float t=1./(d.y+.10); vec2 q=d.xz*t; vec2 mv=vec2(uTime*.0012,0.);
    float hi=texture(uRough,(q*vec2(.055,.16)+mv*.5)).g*.62+texture(uRough,q*vec2(.13,.42)+.3).g*.38; float cir=smoothstep(.60,1.0,hi)*.46*(1.-uCloud*.5);
    c=mix(c,c*.35+(uSunCol*.30+uHaze*.72),cir*smoothstep(.0,.25,d.y));
    float n=texture(uRough,q*.042+mv).a*.58+texture(uRough,q*.11+mv*1.4).g*.30+texture(uRough,q*.31+mv*2.).g*.12; float th=mix(.80,.20,pow(uCloud,.75)); float dens=smoothstep(th,th+.20,n); float thick=smoothstep(th+.05,th+.5,n);
    float n2=texture(uRough,(q+uSun.xz*.35)*.042+mv).a*.58+.21; float lightc=clamp(1.-(n2-n+.12)*2.2*(1.-uCloud*.7),.35,1.); vec3 cc=(uHaze*.62+uZenith*.35)*mix(1.,.55,thick*.6+uCloud*.35)+uSunCol*.42*lightc*(1.-thick*.55)*(1.-uCloud*.75);
    cc+=uSunCol*pow(max(m,0.),12.)*.35*(1.-dens)*(1.-uCloud); c=mix(c,cc,dens*.94*smoothstep(.01,.16,d.y)); }
  O=vec4(tone(c),1.); }";

        const string SeaVs = Head + @"
in vec3 aPos; out vec3 P; void main(){ P=aPos; gl_Position=uVP*vec4(aPos,1.); }";
        const string SeaFs = Head + Light + @"
in vec3 P; out vec4 O; void main(){ vec3 e=normalize(uEye-P); float dist=length(P-uEye); vec2 q=P.xz; vec2 g=(texture(uRough,q/23.+uTime*.012).rg-.5)+(texture(uRough,q/7.1-uTime*.02).gr-.5)*.6; vec3 n=normalize(vec3(g.x*.22,1.,g.y*.22)*vec3(exp(-dist*.0006),1.,exp(-dist*.0006))); float f=.03+.97*pow(1.-max(dot(e,n),0.),5.); vec3 r=reflect(-e,n); vec3 c=mix(vec3(.012,.05,.07)*(uSunCol*.5+uZenith),sky(vec3(r.x,abs(r.y),r.z)),f); c+=uSunCol*pow(max(dot(r,uSun),0.),180.)*2.*(1.-uCloud); O=vec4(tone(haze(c,P)),1.); }";

        // Shadows: the same shapes seen from the sun.
        const string DarkVs = @"#version 330 core
uniform mat4 uVP; in vec3 aPos; out vec4 D; void main(){ D=vec4(0.,0.,0.,-1.); gl_Position=uVP*vec4(aPos,1.); }";
        const string DarkTreeVs = @"#version 330 core
uniform mat4 uVP; in vec3 aPos; in vec4 aDat, iA, iB; out vec4 D; uniform float uH; void main(){ float s=iA.w/uH; float c=cos(iB.x), q=sin(iB.x); vec3 p=aPos*s; p=vec3(c*p.x+q*p.z,p.y,-q*p.x+c*p.z); D=aDat; gl_Position=uVP*vec4(iA.xyz+p,1.); }";
        const string DarkFs = @"#version 330 core
in vec4 D; uniform sampler2DArray uLeaf; void main(){ if(D.w>-.5 && texture(uLeaf,vec3(D.xy,D.w)).a<.45) discard; }";

        // A picture shown as it is (the finished frame's last step, and dots and lines over it).
        const string PlainVs = @"#version 330 core
uniform mat4 uVP; in vec3 aPos; in vec4 aDat; out vec4 C; void main(){ C=aDat; gl_Position=uVP*vec4(aPos,1.); }";
        const string PlainFs = @"#version 330 core
in vec4 C; out vec4 O; void main(){ O=C; }";

        public static int Ground() { return Gl.Program(GroundVs, GroundFs, "ground"); }
        public static int Solid() { return Gl.Program(GroundVs, SolidFs, "solid"); }
        public static int Tree() { return Gl.Program(TreeVs, TreeFs, "tree"); }
        public static int Card() { return Gl.Program(CardVs, CardFs, "card"); }
        public static int Tuft() { return Gl.Program(TuftVs, TuftFs, "grass"); }
        public static int Sky() { return Gl.Program(SkyVs, SkyFs, "sky"); }
        public static int Sea() { return Gl.Program(SeaVs, SeaFs, "sea"); }
        public static int Dark() { return Gl.Program(DarkVs, DarkFs, "shadow"); }
        public static int DarkTree() { return Gl.Program(DarkTreeVs, DarkFs, "treeshadow"); }
        public static int Plain() { return Gl.Program(PlainVs, PlainFs, "plain"); }
    }
}
