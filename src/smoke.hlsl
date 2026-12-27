// Single-volume transport. Each dispatch traces from the current 3-D grid to
// the preceding state. No animated pair of source textures, phase or bank.
#include "liquid.hlsl"
cbuffer FluidStep : register(b1) {
    float4 advance;   // integration interval, field time, initialization flag, lighting quality
    float4 windStep;  // reciprocal velocity dimensions, age at normal speed
    float4 spacing;   // reciprocal dimensions, optical speed scale
};
RWTexture3D<float4> nextState : register(u0);
// Concentration travels with extinction in the same backtrace. RGB is
// premultiplied by optical density, so clear cells never inject false color.
Texture3D<float4> concentration : register(t16);
RWTexture3D<float4> nextColor : register(u1);

float3 boundGrid(float3 uvw) {
    return clamp(uvw,.5*spacing.xyz,1-.5*spacing.xyz);
}
#include "velocity.hlsli"

float gossamerFold(float3 p,float t,float4 eddy,float4 cloud,out float clearing){
    float4 arc=rollSection(p.xy,t);
    clearing=.21*arc.w;
    float z=(p.z+.039*cloud.z-.018*eddy.x)/.077;
    float depth=exp2(-1.07*z*z);
    float noise=lens.z*(2.85*cloud.y+1.18*eddy.z);
    float spread=arc.y;
    float fold=arc.x+noise+spread*(8.3*z*z-3.4);
    float thickness=2.6*(.75+.55*spread);
    float main=exp2(-abs(fold)/thickness);
    float inner=exp2(-abs(fold+10.1*spread+2.1*eddy.y)/(thickness*.77));
    float soft=exp2(-abs(fold-2.7)/(thickness*3.31));
    float contrast=1+.29*cloud.x+.17*eddy.x;
    return 4.24*arc.z*contrast*depth*(main+.37*inner+.22*soft);
}

[numthreads(8,4,4)]
void TransportCS(uint3 index:SV_DispatchThreadID){
    float3 uvw=(index+.5)*spacing.xyz;
    float3 p=(uvw-.5)*tank;
    float dt=advance.x;
    float2 lag=advance.z?0:plume.Load(int4(index,0)).xy;
    float4 trace,change;
    float2 hook=0;
    float dilution=0;
    float plumeDrive=0;
    if(guided){
        // Gossamer uses three velocity coefficients in a frame moving
        // with the curl. The final two channels measure the local
        // rate of entrainment. They do not encode curl or divergence.
        float offset=clamp(windStep.w-3.8,-3.8,3.8);
        float r=offset/3.8;
        float3 cell=coord(p.xy-offset*float2(-.057,.021));
        float4 velocity=2*transport.SampleLevel(repeatLinear,cell,0)-1;
        cell.z+=current.z;
        float4 curve=2*transport.SampleLevel(repeatLinear,cell,0)-1;
        hook=.216*velocity.xy+.148*r*velocity.zw+.103*(2*r*r-1)*curve.xy;
        dilution=.64*(curve.z+r*curve.w);
        plumeDrive=1-smoothstep(6.7,12.4,windStep.w);
        change=0;
        trace=float4(velocity.xy,0,0);
    }else{
        float3 at=coord(materialTrace(p.xy,.48*lag));
        trace=2*transport.SampleLevel(repeatLinear,at,0)-1;
        // Sustained motion and the change in extinction following the material.
        // Low confidence tracks and editorial cuts leave the initial drive alone.
        at=coord(materialTrace(p.xy,.91*lag));
        at.z+=current.z;
        change=transport.SampleLevel(repeatLinear,at,0);
    }
    float maturity=smoothstep(.94,3.68,windStep.w);
    float observed=change.w*maturity;
    float2 drift=2*change.xy-1;
    trace.xy=lerp(trace.xy,drift,observed*.86);
    float3 speed=windValue(uvw);
    speed=windValue(uvw-.5*speed*dt/tank);
    // Unresolved eddies carry fine material at the velocity grid boundary.
    float3 sub=clouds.SampleLevel(repeatLinear,p*1.58+view.w*.012+advance.y*float3(.09,-.054,.026),0).xyz*2-1;
    speed+=.011*lens.z*cross(sub,float3(.2,.36,.88));
    // Use the observed optical velocity as an initial condition for the
    // visible flow. Remove its bounded encoding before combining with the
    // solved velocity. The pressure solve continues through the whole shot.
    // Spread the handoff in space. In turbulent regions, a fast inlet
    // starts rolling over earlier than a thin, slow veil of smoke.
    float age=windStep.w*(1+.25*trace.w+.12*sub.z);
    float guide=1-smoothstep(1.8,9.2,age);
    guide+=.48*observed*(1-guide)*(1-smoothstep(5.4,12.6,age));
    float gain=lens.w==11?1.28:lens.w>=14?1.36:1.58;
    float2 projected=material.w*gain*trace.xy*spacing.w*rsqrt(max(.22,1-dot(trace.xy,trace.xy)));
    float guidedDepth=saturate(1.05-5.9*p.z*p.z);
    float trust=(.11+.742*guide)*guidedDepth;
    float ride=smoothstep(.28,2.7,age);
    float rising=smoothstep(1.15,4.25,age);
    float gainFlow=.964+.31*ride*guide;
    float roll=lens.w==11?.22:lens.w>=14?.19:.24;
    float acceleration=1+rising*(roll+.56*guide+.088*max(0,current.x-1));
    speed.xy*=acceleration;
    gainFlow*=1+.14*rising;
    speed.xy=lerp(speed.xy,projected*gainFlow,trust)*sqrt(1+4.20*guide*(1-guide));
    speed.z-=trust*.034*trace.w*clamp(p.z*9,-1,1);
    // Guide the large-scale displacement of a parcel while retaining
    // the solved motion in depth and the roll at a turbulent interface.
    float2 course=spacing.w*drift*rsqrt(max(.22,1-dot(drift,drift)));
    float horizon=windStep.w*rsqrt(1+.0067*windStep.w*windStep.w);
    float2 miss=lag+course*(horizon*current.x);
    float2 steer=miss*rsqrt(1+39*dot(miss,miss))*(.84/max(.43,current.x));
    float drive=observed*guidedDepth*(1-smoothstep(5.2,11.7,windStep.w));
    speed.xy=lerp(speed.xy,course+steer,.69*drive);
    if(guided){
        float2 softness=1-smoothstep(float2(.773,.415),float2(.887,.5),abs(p.xy));
        float trustHook=.998*plumeDrive*max(.09,1-1.32*p.z*p.z);
        speed.xy=lerp(speed.xy,hook*(1.06/current.x)*softness,trustHook);
        speed.z*=1-.7*plumeDrive;
    }
    float3 ds=speed*dt;
    float4 previousDye=0;
    float4 history=0;
    if(!advance.z) {
        float3 prior=boundGrid(uvw-ds/tank);
        history=plume.SampleLevel(repeatLinear,prior,0);
        previousDye=concentration.SampleLevel(repeatLinear,prior,0);
        // Diffuse only the reference coordinates of a distorted parcel.
        // A tetrahedral stencil leaves rigid motion and linear shear intact.
        // The actual pigment, density and momentum never use this relaxation.
        float3 spread=float3(.063,.063,.041)/tank;
        float3 a=plume.SampleLevel(repeatLinear,boundGrid(prior+spread),0).xyz;
        float3 b=plume.SampleLevel(repeatLinear,boundGrid(prior+spread*float3(1,-1,-1)),0).xyz;
        float3 c=plume.SampleLevel(repeatLinear,boundGrid(prior+spread*float3(-1,1,-1)),0).xyz;
        float3 d=plume.SampleLevel(repeatLinear,boundGrid(prior+spread*float3(-1,-1,1)),0).xyz;
        float3 mid=(a+b+c+d)*.25;
        float j=dot(a-b,a-b)+dot(c-d,c-d)+.5*dot(a+b-c-d,a+b-c-d);
        float stress=smoothstep(.0012,.021,j);
        float viscosity=(1.94+13.3*stress)*min(2.05,1/pow(max(.25,current.x),.72));
        viscosity*=lerp(1,.038,plumeDrive);
        history.xyz=lerp(history.xyz,mid,1-exp2(-dt*viscosity));
    }
    // Limit relaxation speed so exiting a fast inlet carries momentum
    // onward without a visible recoil of the whole reference field.
    float3 next=history.xyz-ds;
    float rate=max(.74,current.x);
    float drag=(.043+.325*(1-guide))/rate;
    float limit=.135+.013*min(10,current.y);
    float strain=smoothstep(.60*limit,1.65*limit,length(next));
    float3 relax=next*(drag+(.09+.46*(1-guide))*strain/rate);
    float cap=(.008+.252*spacing.w);
    relax*=rsqrt(1+dot(relax,relax)/(cap*cap));
    float3 shift=next-dt*relax*lerp(1,.045,plumeDrive);

    float3 materialPos=p+shift;
    float2 source=materialTrace(p.xy,shift.xy);
    float4 cloud=clouds.SampleLevel(repeatLinear,materialPos*.89+view.w*.023+advance.y*float3(.014,-.022,.013),0)*2-1;
    float4 core=pigment.SampleLevel(repeatLinear,coord(source).xy,2);
    float thickness=-log(max(.052,1-.947*core.a));
    // Alter the density supplied to the grid. Existing smoke is transported
    // and lit continuously as the moving tips cease to receive fresh dye.
    float continued=smoothstep(3.4,7.9,windStep.w);
    float changeRate=(change.z*2-1)*2.75;
    float sensitivity=lens.w<=11?1.10:lens.w==13?.77:.86;
    float uptake=observed*sensitivity*(.88+.28*continued);
    thickness*=exp2(uptake*(changeRate<0?1:.64)*changeRate);
    // A smoothly varying cross section, with the measured curl tilting the
    // median depth. The extinction stays comparable for thick and thin lobes.
    float center=(.058*cloud.w+.025*trace.w)*lerp(1,.39,plumeDrive);
    float reach=.088+.072*core.a+.012*trace.z;
    float z=(materialPos.z-center)/reach;
    float4 eddy=clouds.SampleLevel(repeatLinear,materialPos*1.14+view.w*.05,0)*2-1;
    float fold=z*z-.79-.40*cloud.w-.16*eddy.w;
    float weight=saturate(-fold*3.1)*max(.15,1+.20*cloud.w+.15*eddy.w);
    weight+=.18*exp2(-11*abs(fold+.105));
    weight*=1-smoothstep(.19,.239,abs(p.z));
    float density=thickness*weight*(.634/reach);
    // Normalize the soft cross section by the Gaussian column integral.
    if(guided)density=thickness*exp2(-1.44*z*z)*(.564/reach);
    float inlet=saturate(.35+.50*core.a+.16*trace.w);
    // Continuously replenish at the denser inlets. There is only one density
    // at each point. Previously carried material remains in the other cells.
    float feed=saturate(inlet+.71*cloud.w+.45*eddy.w+.19*trace.z);
    // Sparse fronts carry far less solid pigment than the interior.
    // Increase entrainment there so fast jets leave a thin wake.
    float dilute=(lens.w>=14?6.4:1.8)*(1-smoothstep(.018,.21,core.a));
    float response=1-exp2(-dt*(.57+1.39*feed+dilute)*(1-.19*observed));
    float evolve=smoothstep(.3,4.5,windStep.w);
    float3 foldPoint=p+.59*shift;
    float4 tumble=clouds.SampleLevel(repeatLinear,foldPoint*.86+.42*view.w+advance.y*float3(-.03,.026,.024),0)*2-1;
    float4 billow=clouds.SampleLevel(repeatLinear,foldPoint*1.78+.049*tumble.xyz-.016*advance.y,0)*2-1;
    float ridge=1-abs(tumble.w+.36*billow.z);
    float lobe=saturate(1-3.2*abs(billow.w+.24*tumble.x));
    float modulation=.45*tumble.w+.76*(ridge-.72)+.39*(lobe-.34)+.14*billow.z;
    density*=max(.17,1+(evolve*.74+.18)*modulation*lerp(1,.26,plumeDrive));
    // Advect a signed mixing fraction in the spare channel. A folded
    // interface between neighboring streams entrains extra suspended dye.
    // Use the full backtrace, without the fine texture coordinate filter.
    float mixture=.83*tumble.w+.30*billow.w+.24*cloud.w+.09*trace.z+.32*p.z;
    float fraction=advance.z?mixture:lerp(previousDye.w,mixture,1-exp2(-dt*(.23+.52*feed)));
    float curl=saturate(1-abs(fraction)*2.2);
    float boundary=exp2(-abs(fraction-.10)*17);
    float contour=.74*(curl*curl-.48)+.55*(boundary-.23)+.48*fraction;
    density*=max(.19,1+.58*evolve*contour*lerp(1,.26,plumeDrive));
    if(guided){
        density*=exp2(plumeDrive*dilution*windStep.w/(1+.32*windStep.w));
        float clearing;
        float rolled=gossamerFold(p,windStep.w,tumble,billow,clearing);
        density*=1-clearing;
        float share=rolled/max(.0001,density+rolled);
        density+=rolled;
        core.rgb=lerp(core.rgb,float3(.584,.708,.793),share);
        response=lerp(response,1-exp2(-dt*14.),saturate(share*1.75));
    }
    float3 mass=core.rgb*(density*1.235);
    float3 tint=advance.z?mass:lerp(previousDye.xyz,mass,response);
    nextColor[index]=float4(tint,fraction);
    float transported=advance.z?density:history.w+(density-history.w)*response;
    nextState[index]=float4(shift,transported);
}

// Integrate extinction toward the key light once per voxel rather than once
// per screen pixel. The view rays use these values at their own sample points.
[numthreads(8,4,4)]
void LightingCS(uint3 index:SV_DispatchThreadID){
    float3 uvw=(index+.5)*spacing.xyz;
    float4 state=plume.Load(int4(index,0));
    float3 light=normalize(float3(-.42,-.71,-.60))/tank;
    float4 sample=concentration.Load(int4(index,0));
    float3 albedo=sample.rgb/max(.012,state.w);
    float opticalDepth=0;
    float nearLight=plume.SampleLevel(repeatLinear,boundGrid(uvw+light*.017),0).w;
    opticalDepth+=nearLight*.033;
    opticalDepth+=plume.SampleLevel(repeatLinear,boundGrid(uvw+light*.056),0).w*.047;
    opticalDepth+=plume.SampleLevel(repeatLinear,boundGrid(uvw+light*.114),0).w*.068;
    if(advance.w>0){
        opticalDepth+=plume.SampleLevel(repeatLinear,boundGrid(uvw+light*.18),0).w*.071;
        opticalDepth+=plume.SampleLevel(repeatLinear,boundGrid(uvw+light*.258),0).w*.089;
    }
    float lambert=clamp((state.w-nearLight)/(.82+.21*state.w),-1,1);
    float shade=.748+.377*exp2(-opticalDepth*1.32)+.155*lambert;
    // The key light falls across the folded mixing interface. Limit the
    // accent to avoid dark outlines against transparent vapor.
    float amount=smoothstep(1.1,5.4,windStep.w)*saturate(state.w*.38);
    float highlight=exp2(-abs(sample.w-.108)*32);
    float softness=saturate(1-abs(sample.w+.056)*5);
    shade*=1+.65*amount*(.29*highlight-.25*softness+.03);
    nextState[index]=float4(albedo*shade,state.w);
}


// The solver carries low-frequency density and pigment through a 3D tank.
// Integrate a regular orthographic bundle at twice or four times the voxel
// resolution, then reconstruct the fine material detail at native output size.
RWTexture2D<float4> rayColor : register(u2);
RWTexture2D<float4> rayMotion : register(u3);
[numthreads(8,8,1)]
void RayCS(uint3 index:SV_DispatchThreadID) {
    int count=advance.w>0?56:28;
    float2 uv=(index.xy+.5)*spacing.xy*(advance.w>0?.25:.5);
    uv=clamp(uv,.5*spacing.xy,1-.5*spacing.xy);
    float transmit=1;
    float3 radiance=0;
    float depth=0;
    float3 materialOffset=0;
    float total=0;
    [loop] for(int j=0;j<count;j++){
        float z=(j+.5)/count;
        float3 pos=float3(uv,z);
        float4 cell=illuminated.SampleLevel(repeatLinear,pos,0);
        float attenuation=exp2(-1.442695*tank.z*cell.w/count);
        float energy=transmit*(1-attenuation);
        depth+=z*energy;
        radiance+=cell.rgb*energy;
        transmit*=attenuation;
        // Visible material carries a proportionate amount of fine structure.
        // A narrow reference distribution regularizes nearly transparent rays.
        float r=(z-.48)*4.8;
        float w=energy+.97*max(0,1-r*r)/count;
        materialOffset+=w*plume.SampleLevel(repeatLinear,pos,0).xyz;
        total+=w;
    }
    float alpha=1-transmit;
    rayColor[index.xy]=float4(radiance,alpha);
    rayMotion[index.xy]=float4(materialOffset/total,(depth+.018)/(alpha+.036));
}
