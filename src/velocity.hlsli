// Eulerian velocity solve on a second, near-isotropic grid. Divergence and
// pressure use a matching backward/forward difference pair, in cell units.
Texture3D<float4> wind : register(t14);
Texture3D<float4> pressure : register(t15);
float3 windBound(float3 u){
    return clamp(u,.5*windStep.xyz,1-.5*windStep.xyz);
}
float3 windValue(float3 u){
    return wind.SampleLevel(repeatLinear,windBound(u),0).xyz;
}
// Curl of the vector potential (axis x r) exp(-|r|^2). This gives a
// rotating return flow around each rising center. Keep ring supports inside
// their moving cells, so there is no seam as a cell passes a voxel.
float3 torus(float3 p,float t,float3 axis,float scale,float seed) {
    float3 phase=seed+float3(.61,.43,.32)*t;
    float3 coord=p*scale+seed+float3(.22,.32,.14)*sin(phase);
    float3 cell=floor(coord);
    float4 rnd=clouds.SampleLevel(repeatLinear,cell*.3486+seed,0)*2-1;
    float3 r=(frac(coord)-.5-.102*rnd.xyz)*5.37;
    float s=dot(r,r);
    float3 direction=axis+.92*rnd.xyz+float3(.16,-.12,.19)*cos(phase.zxy+rnd.w*6.28);
    direction*=rsqrt(.02+dot(direction,direction));
    float amplitude=.74+.26*sin(phase.x+23*rnd.z);
    float weight=exp2(-1.442695*s)*(1-smoothstep(3.05,4.45,s));
    return amplitude*weight*((1-s)*direction+r*dot(r,direction));
}
float3 forceField(float3 p,float t,float4 flow,float density){
    float3 key=float3(view.w*.022,view.w*.033,view.w*.014);
    float3 b=float3(.069,-.056,.043)*t;
    float4 cloud=clouds.SampleLevel(repeatLinear,p*.295+key+b,0)*2-1;
    float4 eddy=clouds.SampleLevel(repeatLinear,p*.7+key.zxy-.74*b,0)*2-1;
    float3 curl=cross(cloud.xyz,float3(.19,-.44,.87));
    curl+=.24*cross(eddy.xyz,float3(.72,.55,-.41));
    // Continuous divergence-free drive. The vertical and depth components
    // change independently, allowing one lobe to turn through the next.
    float3 phase=p*float3(8.6,9.3,12.3)+key*19;
    float3 theta=t*float3(.85,1.08,-.79);
    float3 roll=sin(phase.yzx+theta)+cos(phase.zxy-theta.zxy*.78);
    float3 v=float3(.122*flow.xy,.05*flow.z);
    float amount=lens.w==11?.84:1;
    v+=lens.z*amount*(.093*curl+.045*roll);
    float lift=lens.w==10?.12:lens.w==11?.099:.041;
    v.y-=lift*(density-.16);
    // Roll the billow as a whole while smaller rings gather along its rim.
    float wide=lens.w<=11?.048:lens.w==13?.057:.018;
    float2 center=p.xy+.27*sin(float2(.49,.42)*t+key.xy*19);
    v.xy+=wide*float2(-center.y,center.x)*exp2(-5.8*dot(center,center))*4;

    // Alternating shear in depth lifts a leading edge over the neighboring
    // column. The small return current turns the upper part of a billow.
    float amount3D=lens.w==11?.052:lens.w<14?.041:.034;
    float wave=8.6*p.y+9.4*p.x+key.x*23;
    v.z+=amount3D*sin(wave-.67*t);
    v.xy+=amount3D*float2(-.57,.82)*sin(11.7*p.z+.51*t+key.y*25);

    // The slower rear current turns dense fronts over their leading edge.
    float3 axis=float3(flow.xy,.02)+float3(.08,lens.w<=11?-.34:.17,.075);
    float3 rings=torus(p,t,axis,2.38,key.x);
    rings+=.86*torus(p.zxy,t,axis.zxy,3.43,key.z+4.3).yzx;
    rings+=.61*torus(p.yzx,t,axis.yzx,5.18,key.y+6.1).zxy;
    v+=.32*lens.z*rings;
    v.xy+=flow.xy*(.033*sin(12*p.z+cloud.w));
    return v;
}
float3 wallFilter(float3 uvw){
    return 1-smoothstep(float3(.405,.385,.32),.5,abs(uvw-.5));
}
[numthreads(8,4,4)]
void MomentumCS(uint3 index:SV_DispatchThreadID){
    float3 u=(index+.5)*windStep.xyz;
    float3 p=(u-.5)*tank;
    float dt=advance.x,t=advance.y;
    float4 guide=sampleFlow(p.xy);
    if(guided)guide.zw=0;
    float4 velocity=0;
    float rho=0;
    if(!advance.z){
        velocity=wind.Load(int4(index,0));
        float3 mid=windValue(u-.5*velocity.xyz*dt/tank);
        velocity.xyz=windValue(u-mid*dt/tank);
        rho=plume.SampleLevel(repeatLinear,u,0).w;
    }
    float3 target=forceField(p,t,guide,rho/(rho+3.6));
    float3 v=lerp(velocity.xyz,target,advance.z?.36:1-exp2(-dt*3.15));
    float3 taper=wallFilter(u);
    // Exponential drag keeps the boundary width independent of refresh rate.
    v*=advance.z?taper:exp2(-dt*18*(1-taper));
    nextState[index]=float4(v,velocity.w*.87);
}

int3 windLast(){return int3(round(1./windStep.xyz))-1;}
float3 sampleW(int3 x){
    return wind.Load(int4(clamp(x,0,windLast()),0)).xyz;
}
// Recover angular velocity from a centered stencil. The discrete curl uses
// cell units, avoiding a second scale factor when applying confinement.
float3 angularVelocity(int3 x) {
    float3 dx=sampleW(x+int3(1,0,0))-sampleW(x-int3(1,0,0));
    float3 dy=sampleW(x+int3(0,1,0))-sampleW(x-int3(0,1,0));
    float3 dz=sampleW(x+int3(0,0,1))-sampleW(x-int3(0,0,1));
    return .5*float3(dy.z-dz.y,dz.x-dx.z,dx.y-dy.x);
}
[numthreads(8,4,4)]
void DivergenceCS(uint3 index:SV_DispatchThreadID){
    int3 x=int3(index);
    float4 v=wind.Load(int4(x,0));
    float3 left=float3(sampleW(x-int3(1,0,0)).x,sampleW(x-int3(0,1,0)).y,sampleW(x-int3(0,0,1)).z);
    float div=dot(v.xyz-left,1);
    nextState[index]=float4(v.w,div,length(angularVelocity(x)),0);
}

float readPressure(int3 x){
    return pressure.Load(int4(clamp(x,0,windLast()),0)).x;
}
[numthreads(8,4,4)]
void JacobiCS(uint3 index:SV_DispatchThreadID){
    int3 x=int3(index);
    float3 state=pressure.Load(int4(x,0)).xyz;
    float neighbors=readPressure(x-int3(1,0,0))+readPressure(x+int3(1,0,0))
                   +readPressure(x-int3(0,1,0))+readPressure(x+int3(0,1,0))
                   +readPressure(x-int3(0,0,1))+readPressure(x+int3(0,0,1));
    nextState[index]=float4(lerp(state.x,(neighbors-state.y)/6,.88),state.y,state.z,0);
}
float localSpin(int3 x){
    return pressure.Load(int4(clamp(x,0,windLast()),0)).z;
}
[numthreads(8,4,4)]
void ProjectCS(uint3 index:SV_DispatchThreadID){
    int3 x=int3(index);
    float p=readPressure(x);
    float3 g=float3(readPressure(x+int3(1,0,0)),readPressure(x+int3(0,1,0)),readPressure(x+int3(0,0,1)))-p;
    float3 grad=float3(localSpin(x+int3(1,0,0))-localSpin(x-int3(1,0,0)),
                       localSpin(x+int3(0,1,0))-localSpin(x-int3(0,1,0)),
                       localSpin(x+int3(0,0,1))-localSpin(x-int3(0,0,1)));
    float3 omega=angularVelocity(x);
    float3 confinement=cross(grad*rsqrt(.000007+dot(grad,grad)),omega);
    confinement*=min(.052*rsqrt(dot(confinement,confinement)+.000001),1);
    float3 v=sampleW(x)-g+4.6*advance.x*min(1.45,lens.z)*confinement;
    v*=min(.31*rsqrt(dot(v,v)+.0001),1);
    nextState[index]=float4(v,p);
}
