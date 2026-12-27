// Ember stream. The grains flow from right to left through a grazing beam.
// Two pairs of reversible shears carry the central stream and roll its
// edges. Their determinant is one. No image of a flake is stretched.
float emberAcross(float y,float t){
    return smoothstep(0,2.75,abs(t))*(.062*sin(7.4*y+.78*t)+.026*sin(20.1*y-.96*t+1.4));
}
float emberRise(float x,float t){
    return smoothstep(0,2.75,abs(t))*(.037*sin(5.1*x+1.76*t)+.010*sin(16.3*x+4.1*t+1.2));
}
float emberTwist(float y,float t){
    return smoothstep(0,2.75,abs(t))*(.034*sin(12.6*y-.89*t+.6)+.016*sin(31.8*y+.84*t));
}
float emberFold(float x,float t){
    return smoothstep(0,2.75,abs(t))*(.016*cos(11.8*x+3.13*t+.1)+.006*cos(27.2*x+7.7*t));
}
// The denser streaks roll as they move. Work in the moving parcel's
// coordinates so that the mouth of a spiral travels with its contents.
float2 emberRoll(float2 p,float sign){
    float t=advection.y;
    float2 r=p-float2(.458-advection.x,.131-.19*sin(t*.43));
    r.x-=1.7777778*round(.5625*r.x);
    r.y-=round(r.y);
    float w=saturate(1-13.5*dot(r,r));
    float a=1.28*w*w*w*sin(1.54*t);
    return p+(turn(r,sign*a)-r);
}
float2 emberBack(float2 p){
    float t=advection.y;
    p.y-=emberFold(p.x,t);
    p.x-=emberTwist(p.y,t);
    p.y-=emberRise(p.x,t);
    p.x-=emberAcross(p.y,t);
    return emberRoll(p,-1)+advection.xz;
}
float2 emberForward(float2 a,float2 cell,float4 rnd){
    float t=advection.y;
    // A little drift in depth separates grains without breaking the
    // periodic copy when a particle re-enters on the opposite boundary.
    float slip=0.53*(.016+.026*rnd.w)*sin(t*(.311+.26*rnd.y)+6.28*rnd.x);
    // Vary the drift with depth. Wrap after adding the slip, so a grain
    // travels continuously through the edges of the repeated cell.
    float depth=frac(rnd.y*17.13+rnd.x*9.23);
    float slow=saturate((.266-depth)*9);
    float fast=saturate((depth-.766)*10);
    slip+=t*(0.292*slow-0.15*fast);
    float2 pos=(a-.5)*float2(1.7777778,1);
    pos.x=frac(.5+.5625*(pos.x-advection.x+slip))*1.7777778-.8888889;
    float flutter=0.068*(sin(1.52*t+rnd.y*11.2)-sin(rnd.y*11.2));
    pos.y=frac(.5+pos.y-advection.z+0.53*.024*sin(5.12*rnd.y+.7*t)+flutter)-.5;
    pos+=cell*float2(1.7777778,1);
    pos=emberRoll(pos,1);
    pos.x+=emberAcross(pos.y,t);
    pos.y+=emberRise(pos.x,t);
    pos.x+=emberTwist(pos.y,t);
    pos.y+=emberFold(pos.x,t);
    return pos;
}
float emberBeam(float2 p){
    float2 uv=float2(p.x*.5625,p.y)+.5;
    // At extra-wide ratios keep the outer lobes in the same light.
    float2 q=1-abs(frac(.5*uv)*2-1);
    float beam=dyeField.SampleLevel(repeatLinear,q*.989+.0055,filtering.y).r/3;
    float t=advection.y;
    float growth=smoothstep(.10,3.4,abs(t));
    float west=smoothstep(.118,.266,q.x)*(1-smoothstep(.286,.412,q.x));
    float gate=1-0.417*west;
    float taper=exp2(-22*abs(q.y-.045));
    float heat=exp2(-125*(q.x-.525)*(q.x-.525));
    float hotspot=(heat-.41)*taper;
    float illumination=1+growth*(.078+.116*clamp(p.y,-.5,.5)-.062*sin(.802*t-3.15*p.y));
    float pool=exp2(-13*(q.y-.605)*(q.y-.605)-9.5*(q.x-.475)*(q.x-.475));
    return beam*gate*(illumination+0.798*(1-growth)*hotspot
                    +0.199*pool*growth*(.68-.57*cos(t*1.11)));
}
float3 emberCloud(float2 p){
    float t=advection.y;
    float beam=emberBeam(p);
    float2 u=emberBack(p);
    float2 a=float2(.5625,1)*u+.5;
    float2 q=p*float2(1.9,3.5)+float2(.88*t,-.12*t);
    float2 eddy=N(q).xy;
    float2 ripple=.028*eddy+.013*N(q*2.48+eddy).zw+.005*N(6.4*q+eddy).xz;
    a+=0.015*ripple*lens.z;
    float2 b=a+float2(advection.w,.086*sin(t*.38))+.037*eddy;
    float band=(film.SampleLevel(repeatLinear,a,filtering.x)*255-128)/58;
    float rear=(dyeField.SampleLevel(repeatLinear,b,filtering.y).y*255-128)/58;
    float motion=smoothstep(0,2.1,abs(t));
    float column=(1.149-.015*motion)*band+(0.065+0.27*motion)*rear;
    column+=0.21*(.28*N(q*float2(1.14,2.1)+eddy).x+.105*N(q*11+eddy).y);
#ifdef HIGH_INK
    column+=.127*N(q*26+eddy).y;
#endif
    float light=0.728*(1-0.126*motion)*beam*exp2(column);
    float3 tint=float3(2.47/(1+1.327*light),.527+.752*light,.113+.064*light);
    float3 c=light*tint;
    c.g*=1+0.02*smoothstep(.008,.24,light);
    c*=float3(.9968,.969,.782);
    c.b+=.011*saturate(47*beam);
    return c;
}
