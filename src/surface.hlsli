// Lagrangian pearl flakes. Only the center is transported. The footprint is
// built in pixels after projection, independent of paint coordinates and slopes.
StructuredBuffer<uint4> flakeSeeds : register(t9);
Buffer<float4> oilRecords : register(t10);
Buffer<uint> edgeIndices : register(t19);

struct Flake {
    float4 position:SV_Position;
    float2 local:TEXCOORD0;
    nointerpolation float4 radiance:COLOR0;
};

uint uniformBits(uint x){
    x^=x>>16; x*=0x7feb352du;
    x^=x>>15; x*=0x846ca68bu;
    return x^(x>>16);
}
float4 fractions(uint x){
    return float4(x&255,(x>>8)&255,(x>>16)&255,x>>24)/255.;
}

// Coherent slip across the liquid-air interface. Follow low frequency transport,
// then circulate in two incompressible shears. No texture-space shape transform.
float2 carrySurface(float2 a,float2 source,float4 rnd,float t,uint measured){
    float2 v=streamAt(source).xy*min(.16,material.x);
    if(measured!=0){
        v=(float2(measured&65535,measured>>16)-32768)/245000.;
        v+=cameraSlip.xy+source*cameraSlip.w+perp(source)*cameraSlip.z;
    }
    float2 p=a;
    [branch]if(medium.y==3){
        // Transport the center with its parcel. Keep a little measured slip
        // and independent bobbing, without stretching the projected lobe.
        float dt=advection.x;
        float2 currentVel=streamAt(source).xy*material.x;
        float2 slip=(v*.508312-currentVel);
        float phase=dot(a,float2(5.1,4.3))+view.w;
        p+=dt*currentVel+bloomEddy(a);
        if(measured!=0)p+=.34*slip*dt*rsqrt(1+3200*dt*dt*dot(slip,slip));
        p+=.00017*float2(sin(.7*t+phase+rnd.y),cos(.86*t+phase+rnd.x));
    }else if(medium.y==35){
        p=lagoonMap(a,advection.x,false);
        // Match the measured initial tangent, then let the bulk flow
        // turn the group along the channel instead of reversing the slip.
        float2 dv=(v*advection.w-lagoonTangent(source))*advection.z;
        if(measured!=0) p+=dv*rsqrt(1+625*dot(dv,dv));
        float phase=dot(a,float2(7.6,9.4))+view.w;
        float t0=advection.y;
        float2 w=float2(.61*t0,-.46*t0);
        float2 seed=phase+float2(2.3,1.7)+rnd.xy*.41;
        p+=.0019*(sin(w+seed)-sin(seed))*smoothstep(.2,3.1,abs(t0));
    }else{
    float phase=view.w+dot(a,float2(2.4,3.3));
    float s=.60+.28*rnd.w;
    float2 slip=v*(sin(t*.46)/.46)+perp(v)*(.58*(1-cos(t*.39))/.39);
    slip*=rsqrt(1+42*dot(slip,slip));
    float gain=lens.w==9?.42:.74;
    p+=(measured!=0?1:gain)*slip;
    float rate=.42+1.06*min(.1,material.x);
    float turnTime=t*rate;
    float amp=min(.017,.005+material.x*.097)*gain*(.13+.87*smoothstep(0,2,abs(t)));
    float2 b=p;
    p.x+=amp*(sin(12*b.y+turnTime+view.w)-sin(12*a.y+view.w));
    p.y+=amp*(cos(9*p.x-1.21*turnTime+view.w)-cos(9*a.x+view.w));
    float2 flutter=float2(sin(.7*t+phase*2.3+rnd.y),cos(.86*t+phase*1.7+rnd.x));
    p+=gain*.0032*s*flutter;
    }
    return p;
}

// Follows a cap and then the expanding film. The particle never inherits
// the shrinking radius of the draining bead or the shear of the dye shader.
float2 capPosition(float2 start,float4 sphere,float age,float seed,float4 rnd,bool released,int kind){
    float2 center=sphere.xy;
    float r=length(start);
    float phase=seed+rnd.w*.32;
    float2 local=turn(start,(.23-.17*r)*sin(.61*view.z+phase)+.085*view.z*(1-.46*r));
    local+=.036*(1-r)*sin(float2(.76,.87)*view.z+phase+start.yx*3);
    if(kind==1 && sphere.z<.045)local*=1+.088*accumulation(age);
    if(kind==1 && sphere.z>.05){
        // The larger gold cap moves almost as a unit before the film opens.
        float rotation=.014*(sin(phase+.36*view.z)-sin(phase)-view.z);
        local=turn(start,rotation);
        local+=.003*(1-r)*sin(float2(.76,.87)*view.z+phase+start.yx*3);
    }
    bool shedding=hasCore(kind) && age>=0 && age<10.7;
    if(!released && !shedding)return center+local*sphere.z;
    float a=max(0,age);
    [branch]if(kind!=0){
        float2 v=spillVelocity(center,sphere.z,seed);
        float2 offset=wetOrigin(v,a,kind);
        float swell=wetRadius(a,kind);
        float swirl=wetSpin(a,seed)+(.16-.19*r)*sin(a*1.64);
        float2 outflow=turn(local,swirl)*swell+offset+.021*a*(rnd.xy-.5);
        // Keep a flake at the same position through the handoff, even if
        // a floating core remains. Only the order of the layers changes.
        local=shedding?lerp(local,outflow,smoothstep(.0,.29,r-coreSize(kind,age))):outflow;
        return center+local*sphere.z;
    }
    float wave=1-exp(-3.9*a);
    float2 v=spillVelocity(center,sphere.z,seed);
    float swell=1+(.56+.15*rnd.x)*wave+.21*(sqrt(a+.035)-.18708);
    local*=swell;
    float2 swirlCenter=float2(-.78,.62);
    local=spiral(local,swirlCenter,wave*(.53+.26*a),1.08);
    local=spiral(local,float2(.48,-.4),-wave*(.52+.21*a),1.14);
    local*=1+wave*float2(.22,-.11);
    local=turn(local,.14*a*sin(seed));
    local+=.35*a*v+.045*wave*(rnd.xy-.5)*a;
    return center+local*sphere.z;
}
Flake FlakeVS(uint id:SV_VertexID,uint instance:SV_InstanceID){
    Flake output=(Flake)0;
    output.position=float4(-3,-3,0,1);
    uint count=(uint)material.z;
    uint tile=instance/count;
    uint index=(uint)material.y+(instance-tile*count);
    [branch]if(material.w<-.5)index=edgeIndices[index];
    uint4 packed=flakeSeeds[index];
    uint owner=(packed.z>>16)&32767u;
    bool below=(packed.z&0x80000000u)!=0;
    float2 a=float2(packed.x&65535,packed.x>>16)/65535.;
    float4 color=fractions(packed.y);
    float4 rnd=fractions(uniformBits(packed.x^0xac116a57u));
    float4 cam=current;
    float2 p;
    float opacity=1;
    float spin=0;
    if(owner==32767u){
        if(material.w>1.5 || medium.y!=39)return output;
        p=advection.xy+shoalMap(2*a-1,false)*advection.zw;
        cam=0;
        spin=.24*sin(.45*view.z+rnd.y);
    }else if(owner>0){
        uint parent=(owner-1-(uint)medium.x)*4;
        float4 sphere=oilRecords[parent];
        float4 life=oilRecords[parent+2];
        if(life.z>lens.z)return output;
        float age=dropAge(life);
        bool released=material.w<1.5;
        // Top of the cap until its film gives way, then below all intact caps.
        int kind=(uint)life.w>>16;
        bool core=hasCore(kind);
        float releaseTime=kind!=0?.044:.145;
        float transfer=smoothstep(releaseTime,kind!=0?.096:.232,age);
        float regrowth=reformed(kind,age);
        if(core){
            // Shed flakes from the perimeter inwards, following the wetting line.
            float r=length(a*2-1);
            transfer=smoothstep(-.06,.035,r-coreSize(kind,age))*smoothstep(.0,.04,age);
            releaseTime=0;
        }
        if(below){
            // Flakes become visible at individual depths as the binder thins.
            if(!released || age<=.002 || age>9.3)return output;
            opacity=smoothstep(.019+.179*rnd.y,.085+.84*rnd.y,age)*(1-smoothstep(kind==4 || kind==6 || kind==7?5.7:3.1,9.3,age));
            if(kind==4 || kind==6 || kind==7)opacity*=kind==7?.925:.851;
            else{
                // A shallow directional glint travels over the free surface.
                // Only radiance changes. Projected axes remain constant.
                float fall=1.072-.211*smoothstep(.15,.79,age)+.167*smoothstep(.88,1.46,age);
                float glint=dot(2*a-1,float2(.46,-.192));
                opacity*=fall*(1+glint)*(1+.105*smoothstep(.056,.24,age));
            }
        }else if(released){
            if(age<releaseTime || age>10.6)return output;
            opacity=transfer*(1-smoothstep(3.1,10.6,age));
        }else{
            opacity=1-transfer+smoothstep(.062,.98,regrowth);
            if(opacity<.001)return output;
        }
        if(kind==8 && released && medium.y==35)opacity*=.28;
        if(medium.y==33)opacity*=.691;
        p=capPosition(2*a-1,sphere,age,51*sphere.w,rnd,released || (!core && age>=0 && age<.24),kind);
        if(age>(kind==0?7:12.4) && !released){
            float r=length(a*2-1);
            opacity*=smoothstep(r,r+.085,regrowth);
        }
        spin=.32*sin(view.z*.66+sphere.w*6.28);
    }else{
        // Tiles beyond the camera aperture are never submitted.
        uint nx=(uint)tiles.z;
        float2 k=tiles.xy+float2(tile%nx,tile/nx);
        [branch]if(lens.w==12){
            p=emberForward(a,k,rnd);
            if(any(abs(p-tilesCenter.xy)>tilesCenter.zw))return output;
            float beam=emberBeam(p);
            float sparkle=smoothstep(.845,1.,rnd.w);
            float bright=0.0785+.959*smoothstep(.039,0.399,beam);
            opacity=(bright+1.002*sparkle)*smoothstep(.001,.073,beam);
            opacity*=1-0.093*smoothstep(.10,.24,beam)*smoothstep(0.,2.,abs(advection.y));
            // The oblique light catches more flakes in a ribbon of dye.
            // Only their radiance varies, never their screen-space shape.
            float2 sampleAt=emberBack(p)*float2(.5625,1)+.5;
            float ridge=(dyeField.SampleLevel(repeatLinear,sampleAt,1).z*255-128)/58;
            float weight=smoothstep(.06,2.54,abs(advection.y));
            opacity*=lerp(1,exp2(0.31*clamp(ridge-.31,-1.4,1.13)),weight);
            color.b+=.053;
        }else{
        float2 at=lerp(a,1-a,2*frac(k*.5));
        float2 source=(a-.5)*float2(1.777778,1);
        p=(at-.5+k)*float2(1.777778,1);
        if(any(abs(p-tilesCenter.xy)>tilesCenter.zw))return output;
        if(any(k!=0)){
            p+=.026*(rnd.xy-.5);
            rnd=frac(rnd+float4(k,k)*.471);
        }
        p=carrySurface(p,source,rnd,view.z,packed.w);
        }
        if(medium.y==32)cam.xy*=float2(.057,.354);
        [branch]if(lens.w==9){
            if(medium.y==35){
                if(waveInfo.x>0)p=turn(p-cam.xy,-cam.z)*exp(-cam.w);
                else cam=0;
            }
            p=waveForward(p);
        }
        if(lens.w==8 || lens.w==2 || lens.w==1)opacity*=1-smoothstep(.832,1.065,abs(p.x));
        if(medium.y==3)opacity*=1-smoothstep(.87,.928,abs(p.x));
    }
    float frame=framing();
    float2 xy=turn(turn(p,cam.z)*exp(cam.w)+cam.xy+waveInfo.zw,lens.y)*frame;
    float screen=min(view.x,view.y);
    float2 center=xy*screen;
    if(any(abs(center)>view.xy*.5+36))return output;
    // Diameter is calibrated at 2160 lines. Single-pixel highlights are
    // prefiltered with an energy-normalized pixel footprint before rasterizing.
    float diameter=(packed.z&255)/24.;
    if(medium.y==3)diameter*=.772;
    if(lens.w==12)diameter*=.983;
    float ratio=1+((packed.z>>8)&255)/160.;
    float2 halfSize=.5*diameter*frame*screen/2160.*float2(sqrt(ratio),rsqrt(ratio));
    float2 blurred=sqrt(halfSize*halfSize+.205);
    float energy=halfSize.x*halfSize.y/(blurred.x*blurred.y);
    float2 corner=float2(id&1,id>>1)*2-1;
    float2 loc=corner*2.53;
    float angle=6.283185*rnd.x+spin+lens.y+cam.z+.39*sin(view.z*.51+15*rnd.w+rnd.y);
    if(lens.w==12)angle=lens.y-.27+1.04*(rnd.x-.5)+.213*sin(3.2*advection.y+rnd.y);
    float2 vertex=center+turn(loc*blurred,angle);
    output.position=float4(2*vertex/view.xy*float2(1,-1),0,1);
    output.local=loc;
    float tilt=sin(view.z*(.68+.52*rnd.z)+16*rnd.y+.48*sin(view.z*.24+9*p.y));
    float shine=.60+.36*rnd.z+.46*tilt*tilt;
    float gain=(255./180.)*color.w*shine*opacity;
    if(medium.y==3)gain*=.891;
    if(lens.w==12){
        float sparkle=1+.363*(color.w-.35);
        gain*=1.267*sparkle*(1+.131*smoothstep(.3,3.6,abs(advection.y)));
    }
    float3 hue=lerp(dot(color.rgb,float3(.2126,.7152,.0722)),color.rgb,outputMode.z);
    float3 power=max(0,hue)*gain;
    float cover=.045*gain;
    if(outputMode.x>0){
        power=rollHighlights(outputMode.x*pow(max(0,hue),1.58)*gain*(.72+.92*gain));
        // For ONE, INV_SRC_ALPHA each highlight consumes at least its
        // own fraction of the available peak. Even coincident glints fit.
        cover=max(cover,peakChannel(power)*highlights.y);
    }
    output.radiance=float4(power,cover)*(energy*outputMode.y);
    return output;
}

float4 FlakePS(Flake f):SV_Target{
    float r2=dot(f.local,f.local);
    float core=exp2(-r2);
    float coverage=core*saturate(4.95-.80*r2);
    if(tiles.w>0)coverage=.93*coverage+.07*exp2(-r2*.49)*saturate(3.15-.52*r2);
    return f.radiance*coverage;
}
