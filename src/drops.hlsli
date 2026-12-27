struct Bead {
    float4 pos:SV_Position;
    float2 q:TEXCOORD0;
    nointerpolation float4 sphere:TEXCOORD1;
    nointerpolation float4 dye:TEXCOORD2;
    nointerpolation float4 state:TEXCOORD3;
    nointerpolation float4 second:TEXCOORD4;
    nointerpolation float4 atlas:TEXCOORD5;
};
float dropAge(float4 life){
    float t=medium.w-life.x;
    float age=t<0?t:frac(t/life.y)*life.y;
    // The first metallic deposit remains visible when the next opens.
    if(((uint)life.w>>16)==4)age-=.29*max(0,age-1.7);
    return age;
}
// Some coatings split at the base while a spherical core floats on
// the released liquid. Match the pressure radius used by contact.h.
bool hasCore(int kind){return kind==9 || kind==10 || kind==13;}
float coreSize(int kind,float age){
    if(kind==10)return 1-.233*smoothstep(0,.29,age)-.767*smoothstep(.51,3.9,age);
    if(kind==13){
        float t=max(0,age);
        return 1-.219*(1-exp(-39*t))-.503*saturate(t/.584)-.278*smoothstep(.584,1.63,t);
    }
    return 1-.13*smoothstep(0,.21,age)-.87*smoothstep(6.4,10.6,age);
}
float reformed(int kind,float a){
    return kind==0?smoothstep(6.4,11.1,a):smoothstep(12.45,18.1,a);
}
float2 spillVelocity(float2 center,float radius,float seed){
    float2 v=streamAt(center).xy*material.x/max(.025,radius);
    return v/(1+length(v))+.08*float2(sin(seed),cos(seed));
}
// Look up the moving paint seen through the cap or on the spreading film.
float2 underCap(float2 p){
    if(medium.y==32)p+=turn(current.xy*float2(.943,.646),-current.z)*exp(-current.w);
    p=waveBack(p);
    [branch]if(medium.y==37)p=milkCurrent(p);
    [branch]if(medium.y==35){
        p=turn(p,current.z)*exp(current.w)+current.xy;
        p=lagoonMap(p,advection.x,true);
    }
    return p;
}
#include "releases.hlsli"
Bead DropVS(float4 drop:POSITION,float4 dye:COLOR,float4 life:TEXCOORD,float4 second:COLOR1,uint id:SV_VertexID){
    float2 corner=float2(id&1,id>>1)*2-1;
    float4 cam=current;
    float age=dropAge(life);
    bool release=outputMode.w<.5;
    float angle=drop.w*51;
    float2 center=drop.xy;
    // A bead drains into the layer below it, then a new bead accretes slowly.
    uint kind=(uint)life.w>>16;
    bool quick=kind!=0;
    float remain=hasCore(kind)?coreSize(kind,age):1-smoothstep(.012,quick?.114:.269,age);
    float size=age<0?1:remain+reformed(kind,age);
    if(kind==1 && drop.z<.045)size*=1+.088*accumulation(age);
    float extent=(outputMode.w<1.5?2.07:1.14)*size;
    float2 filmCenter=0;
    if(release){
        // Supply geometry for the whole feathered boundary, even when
        // the thin white wave runs ahead of the core.
        extent=5.5;
        if(quick){
            float a=max(0,age);
            filmCenter=wetOrigin(spillVelocity(center,drop.z,angle),a,kind);
            extent=1.49*wetRadius(a,kind);
        }
    }
    float2 breadth=extent;
    if(release && kind==3){
        float wake=1-exp(-2.26*max(0,age));
        filmCenter-=float2(.241,.717)*extent*wake;
        breadth+=float2(.311,.717)*extent*wake;
    }
    bool lasting=(kind==9 || kind==10 || kind==14 || kind==2 || kind==12 || kind==13);
    if(life.z>lens.z || (release && (age<0 || age>(lasting?11.61:8.6))) || extent<.001)breadth=0;
    float2 loc=corner*breadth+filmCenter;
    float2 xy=turn(center+loc*drop.z,cam.z)*exp(cam.w)+cam.xy;
    xy=turn(xy+waveInfo.zw,lens.y)*framing();
    Bead b;
    b.pos=float4(xy*2*min(view.x,view.y)/view.xy*float2(1,-1),0,1);
    b.q=loc;
    b.sphere=float4(center,drop.z,kind);
    b.dye=dye;
    b.second=second;
    // Large drops occupy a full slice, smaller ones use one of four quadrants.
    uint layer=(uint)life.w&65535u;
    uint index=layer>0?layer-1:0;
    uint slot=index%5;
    float2 origin=slot==4?0:.5*float2(slot%2,slot/2);
    b.atlas=float4(origin,slot==4?1:.5,index/5);
    b.state=float4(age,size,angle,layer);
    return b;
}
float4 spill(Bead b){
    float age=b.state.x;
    float seed=b.state.z;
    float2 v=spillVelocity(b.sphere.xy,b.sphere.z,seed);
    float2 p=b.q-age*v*.35;
    float wet=1-exp(-age*4.8);
    float2 q=turn(p,-.15*age*sin(seed));
    q*=float2(1-.22*wet,1+.12*wet);
    // A rapid outward capillary wave, followed by slower, sheared pigment transport.
    q=spiral(q,float2(.52,-.37),wet*(.7+.26*age),1.13);
    q=spiral(q,float2(-.86,.64),-wet*(.62+.33*age),1.05);
    float2 phase=seed+float2(-.11,.16)*age;
    q+=.28*wet*N(q*1.7+phase).xz;
    q+=.098*wet*N(q*4.1-phase).wy;
    q+=.034*wet*N(q*11.4+phase).zx;
    float radius=length(q);
    float front=1+.57*wet+.23*sqrt(age);
    float edge=radius-front;
    float2 coord=underCap(b.sphere.xy+p*b.sphere.z);
    float h=heightAt(coord);
    float mean;
    float3 substrate=pigmentAt(coord,h,mean);
    float streak=fb(q*float2(4.6,1.7)+phase);
    float veil=saturate(.71+.65*streak+.5*(h-mean));
    float amount=1-smoothstep(-.16-.18*age,.035+.036*age,edge);
    float opacity=smoothstep(0,.11,age)*(1-smoothstep(.4,8.6,age));
    float veins=.5+.5*sin(q.y*16+11*streak+age*.8);
    float secondary=smoothstep(.32,.73,.38+.48*streak+.17*veins+.19*q.x);
    float3 pool=lerp(b.dye.rgb,b.second.rgb,b.second.a*secondary*wet);
    float3 dye=lerp(pool,substrate,wet*saturate(.07+.39*(1-veil)+.18*veins));
    float glint=exp2(-abs(edge)*32)*exp(-age*2);
    dye*=1+.17*streak+glint*.46;
    float density=amount*lerp(1,.22+.65*veil+.12*veins,wet);
    density*=1-smoothstep(4.35,5.46,length(b.q));
    return float4(finishColor(dye),density*opacity*outputMode.y);
}
#include "keylight.hlsli"
// A broad studio light, seen in reflection on a spherical wet cap.
// The same light casts a soft displaced shadow on the surrounding paint.
float3 incident(){
    return normalize(float3(-.84*dropLight().xy,.74));
}
float4 DropPS(Bead b):SV_Target{
    int kind=(int)b.sphere.w;
    [branch]if(outputMode.w<.5){
        float4 released=0;
        [branch]if(kind!=0)released=spreadFilm(b,kind);
        else released=spill(b);
        return released;
    }
    float age=b.state.x;
    float seed=b.state.z;
    float2 q=b.q/max(.001,b.state.y);
    float pop=smoothstep(-.09,.12,age)*(1-smoothstep(.19,.28,age));
    q+=(hasCore(kind)?.013:.087)*pop*N(q*2+seed).xy;
    float r=length(q);
    float width=max(fwidth(r),.003);
    bool quick=kind!=0;
    float rebirth=reformed(kind,age);
    float opacity=1-smoothstep(quick?.001:.04,quick?.041:.24,age)+smoothstep(.0,.17,rebirth);
    float3 L=incident();
    float rise=(1-smoothstep(-.03,quick?.073:.18,age))+rebirth;
    if(hasCore(kind)){
        opacity=smoothstep(.0,.086,b.state.y);
        rise=lerp(1,.39,smoothstep(.0,.19,age)*(1-rebirth));
    }
    float depth=(.86+.14*sin(seed))*(.25+.75*rise);
    [branch]if(outputMode.w<1.5){
        float4 profile=dropLight();
        float2 dir=-profile.xy;
        float2 d=q+.81*profile.z*depth*dir;
        float parallel=dot(d,dir);
        float radial=sqrt(max(0,dot(d,d)-parallel*parallel)+.83*parallel*parallel);
        float falloff=1-smoothstep(.56,1.405,radial);
        float contact=exp2(-11.3*max(0,r-.96))*(1-smoothstep(1.23,1.56,r));
        float shadow=saturate(depth*profile.w*(.61*falloff+.37*contact));
        [branch]if(b.state.w>0){
            // Alpha contains only an angularly smoothed attenuation.
            // Preserve the changing contact and cast terms as the bead drains.
            float pixels=256*b.atlas.z;
            float2 localUV=saturate(.5+q/4.14);
            float2 texel=float2(.5,3.5)+localUV*float2(pixels-1,pixels-4);
            float3 at=float3(b.atlas.xy+texel/256,b.atlas.w);
            float blockage=capPigment.SampleLevel(repeatLinear,at,0).a;
            float factor=medium.y==22?.67:.78;
            shadow=lerp(shadow,blockage*(.21+.79*rise),factor);
        }
        shadow*=1-smoothstep(1.80,2.04,r);
        if(outputMode.x>0)shadow=1-pow(saturate(1-shadow),2.14);
        if(quick && !hasCore(kind) && age<.2)shadow*=1-smoothstep(-.008,.026,age);
        // Through this translucent vermilion the receiver sees red light
        // even at contact. A neutral shadow would blacken the packed group.
        if(medium.y==37){
            float3 light=lerp(float3(.441,.026,.061),float3(.388,.002,.016),saturate(b.dye.r-b.dye.g));
            return float4(finishColor(light),shadow*opacity*outputMode.y);
        }
        return float4(0,0,0,shadow*opacity*outputMode.y);
    }
    float mask=1-smoothstep(1-.58*width,1+.58*width,r);
    float h=sqrt(saturate(1-dot(q,q)));
    float3 normal=normalize(float3(q*max(.3,depth),h+.065));
    float ndl=dot(normal,L);
    float rim=pow(saturate(1-normal.z),3.2);
    float2 now=float2(.14,-.096)*view.z+seed;
    float2 refractPos=underCap(b.sphere.xy+b.sphere.z*b.q*(1-.56*h));
    float substrate=heightAt(refractPos);
    float mean;
    float3 underneath=pigmentAt(refractPos,substrate,mean);
    float2 sheet=turn(q,seed+.17*sin(view.z*.31));
    sheet+=.29*N(sheet*1.64+now).xy;
    sheet+=.073*N(sheet*5.7-now).yz;
    float metal=N(sheet*float2(3,8)+now).w+.47*N(sheet*float2(7,26)-now).y;
    float fold=sheet.x*.65+.37*metal+.13*sin(sheet.y*12+view.z*.23);
    float3 base=lerp(b.dye.rgb,b.second.rgb,b.second.a*smoothstep(.07,.59,fold));
    float rough=b.dye.w;
    [branch]if(b.state.w>0){
        // Circulation inside the clear film is independent from highlights on top.
        float2 dyeCoord=turn(q,.13*sin(view.z*.49+seed)+view.z*.031*(1-.56*r));
        dyeCoord+=.039*(1-.63*r)*N(2*dyeCoord+now*.68).xz;
        dyeCoord+=.012*N(8*dyeCoord-now).zw;
        float pixel=1./(256*b.atlas.z);
        float2 within=clamp(.5+.48*dyeCoord,float2(.51,3.51)*pixel,1-.51*pixel);
        float3 pos=float3(b.atlas.xy+within*b.atlas.z,b.atlas.w);
        float3 mapped=capPigment.SampleLevel(repeatLinear,pos,0).rgb;
        // Let measured color striations cross the moving crown without
        // painting the reflection or contact shadow into the dye.
        float marbled=medium.y==41?.047:medium.y==35?.092:.067;
        base=lerp(mapped,base,marbled);
    }
    // The color brightens in the crown, with deeper pigment on the far side.
    float wrap=saturate((ndl+.44)/1.44);
    float diffuse=.58+.46*wrap+.084*h;
    // Milky translucent paint transmits more of the incident soft light.
    if(medium.y==37 || medium.y==34 || medium.y==31)diffuse=lerp(1,diffuse,.72);
    float3 c=base*diffuse;
    if(medium.y==33)c*=float3(1,.917,.92);

    float through=pow(saturate(-dot(q,normalize(L.xy))),2.2)*h;
    c+=.17*base*through;
    c*=1+rough*.094*metal;
    c=lerp(c,underneath,(.024+.085*rim)*(.15+.85*rough));
    // Thin layers of gold powder fold back under the varnish. The pool
    // rotates at different speeds at the crown and around the contact line.
    // Sharp, independent reflections above these folds belong to the flake pass.
    [branch] if((medium.y==31 || medium.y==32 || medium.y==33) && b.sphere.z>.073 && b.dye.g>.54){
        float spin=.094*sin(view.z*.42+seed)+.038*view.z*(1-.78*r);
        float2 pool=turn(q,spin+(medium.y==33?-.932:(medium.y==31?2.893:.095)));
        float2 stream=pool;
        stream.y+=.51*(1-h)-.22+.09*pool.x;
        if(medium.y==33)stream.x=-stream.x+.34*pool.y;
        if(medium.y==31)stream.y-=.306*pool.x;
        stream=spiral(stream,float2(-.375,-.407),-.81+.37*sin(.19*view.z+seed),.38);
        stream=spiral(stream,float2(.259,-.204),.99+.49*cos(.21*view.z+seed),.52);
        stream+=.11*N(stream*2.21+seed+.044*view.z).wy;
        stream+=.029*N(stream*7.7-seed).zx;
        float2 layer=stream*float2(2.6,18.2);
        float fold1=N(layer+seed).w;
        float fold2=N(layer*2.42-seed).z;
        float fold3=N(layer*float2(4.1,5.82)+seed).x;
        float trace=.542*fold1+.291*fold2+.167*fold3;
        float line1=abs(stream.y-.537-.022*fold1-.005*fold3);
        float line2=abs(stream.y-.638-.015*fold1);
        float low=exp2(-59*line1)+.7*exp2(-106*line2);
        float crest=exp2(-30*abs(stream.y-.478-.015*fold2))+.59*exp2(-98*abs(stream.y-.589));
        float strength=medium.y==32?.68:(medium.y==31?.329:.293);
        float density=smoothstep(.071,.192,b.sphere.z)*(1-smoothstep(.93,.99,r));
        float3 veins=float3(.201,.309,.286)*(trace+.36*crest-.47*low);
        float trough=smoothstep(.738,.894,r+.047*trace)*saturate(.72+.49*pool.y);
        float3 deeper=float3(.094,.152,.19)*trough;
        c+=density*strength*(veins-deeper*.64);
        if(medium.y==31)c-=density*float3(.12,.164,.1)*trough;
        if(medium.y==33)c-=density*float3(.15,.183,.13)*trough;
        c+=density*float3(.037,.002,-.068)*(1-r*.69);
    }
    float3 reflected=reflect(float3(0,0,-1),normal);
    float3 halfVector=normalize(L+float3(0,0,1));
    float dotH=saturate(dot(normal,halfVector));
    float broad=pow(dotH,13);
    float core=pow(dotH,112);
    float stripe=exp2(-52*pow(abs(reflected.x-L.x),2)-14*pow(abs(reflected.y-L.y),2));
    stripe*=smoothstep(.23,.81,reflected.z);
    float white=(.084*broad+.104*core+.107*stripe)*(1-.46*rough);
    // Directional Fresnel return and a narrow line of transmitted light near the base.
    float ring=smoothstep(.69,.92,r)*(1-smoothstep(.92,1.0,r));
    float bounce=saturate(-.95*dot(q,normalize(L.xy)));
    if(medium.y==31 || medium.y==32 || medium.y==33)white*=.47;
    if(medium.y==37 || medium.y==39 || medium.y==41)white*=.33;
    c+=white*float3(1,.986,.946);
    // Glossy lacquer records the rectangular softbox as a curved ribbon.
    // Its boundary follows the normal while the dye rotates underneath.
    bool redCap=medium.y==37 && b.dye.r>.86 && b.dye.g<.39;
    float facing=(1-smoothstep(-.85,-.78,b.sphere.x))*(1-smoothstep(-.239,-.153,b.sphere.y));
    bool orangeCap=medium.y==41 && (kind==13 || facing>0);
    if(redCap || orangeCap){
        float2 axis=turn(q,-.09+.052*sin(.41*view.z+seed));
        float border=.974*axis.y+(redCap?.673:.515)+.41*axis.x*axis.x-.106*axis.x;
        float window=(1-smoothstep(-.048,.032,border))*(1-smoothstep(.925,1.,r));
        float windowEdge=exp2(-52*abs(border))*saturate(1.18-abs(q.x));
        float3 glass=orangeCap?float3(.999,.935,.989):float3(1,.689,.521);
        float3 undisturbed=c;
        if(redCap){
            c=lerp(c,b.dye.rgb,.57);
            c.gb*=float2(.84,.79);
            c+=float3(.011,.006,.004);
            c*=1-.102*smoothstep(.48,.99,q.y);
        }
        if(orangeCap)c=lerp(c,b.dye.rgb,.625);
        c=lerp(c,glass,saturate((redCap?.888:.91)*window+.312*windowEdge));
        c+=.179*exp2(-26.*abs(r-.937))*saturate(.912-.49*q.y);
        if(orangeCap && kind!=13)c=lerp(undisturbed,c,facing);
        if(redCap)c+=float3(.19,.093,.12)*exp2(-28*abs(r-.962))*smoothstep(-.21,.81,q.y);
    }
    // The large saffron bead shows two mullions in a reflected left-hand panel.
    // Project the panel in cap coordinates so the boundary bends at grazing angles.
    if(medium.y==39 && b.sphere.z>.106 && b.sphere.w==0 && b.sphere.x<-.25){
        float panelStrength=1-smoothstep(-.46,-.25,b.sphere.x);
        float2 panel=turn(q,.051*sin(.28*view.z+seed));
        float left=panel.x+.512-.34*panel.y*panel.y;
        float inside=(1-smoothstep(-.033,.031,left))*(1-smoothstep(.844,.896,r));
        inside*=(1-smoothstep(.413,.524,abs(panel.y+.024)));
        float lintel=panel.y-.084*panel.x*panel.x-.015;
        float rail=panel.y-.34*panel.x*panel.x-.093;
        float shade=1-.847*(1-smoothstep(.014,.067,min(abs(lintel),abs(rail))));
        c=lerp(c,float3(1,.962,.826),.87*inside*shade*panelStrength);
        c+=.066*panelStrength*float3(1,.81,.22)*(1-smoothstep(.68,1.0,r));
    }
    if(medium.y==37 && kind==11){
        float shine=exp2(-39*abs(q.y+.36+.31*q.x*q.x))*(1-smoothstep(.36,.74,abs(q.x)));
        c+=.17*shine;
    }
    c+=.18*rim*lerp(float3(.59,.77,1),1,saturate(ndl+.4));
    c+=ring*(.14*base*bounce+.046*saturate(ndl+.12));
    c*=1-.22*smoothstep(.963,1.014,r);
    // Refraction through a wet meniscus. The first three rows of each
    // cap record are a circular angular profile of the boundary response.
    // Keep it attached to the spherical surface as interior dye circulates.
    [branch] if(b.state.w>0 && r>.813) {
        float theta=frac(atan2(q.y,q.x)*.159154943);
        float u=b.atlas.x+.5/256+theta*(b.atlas.z-1./256);
        float3 uv=float3(u,b.atlas.y+.5/256,b.atlas.w);
        float3 inner=capPigment.SampleLevel(repeatLinear,uv,0).rgb;
        uv.y=b.atlas.y+1.5/256;
        float3 limit=capPigment.SampleLevel(repeatLinear,uv,0).rgb;
        uv.y=b.atlas.y+2.5/256;
        float4 meniscus=capPigment.SampleLevel(repeatLinear,uv,0);
        float3 wet=lerp(inner,limit,smoothstep(.908,.99,r));
        float fresnel=smoothstep(.834,.994,r);
        wet*=.941+.135*saturate(ndl+.12);
        c=lerp(c,wet,.76*fresnel);
        float coverage=.089+.86*meniscus.w;
        float arc=smoothstep(.977,1.021,r)*(1-smoothstep(1.029,1.066,r));
        float3 glint=meniscus.rgb*(.99+.12*saturate(ndl+.34))+.04*rim;
        c=lerp(c,glint,saturate(arc*(.64+.36*meniscus.w)));
        mask=max(mask,arc*coverage);
    }

    if(kind==1){
        if(b.sphere.z<.045)c*=1-accumulation(age)*float3(.025,.09,.32);
        // The wet rim opens first on the advancing side.
        float opening=smoothstep(.0,.026,age)*(1-smoothstep(.10,.15,age));
        opacity*=1-opening*smoothstep(-.66,.85,q.x);
    }
    if(hasCore(kind)){
        float sink=smoothstep(.003,.085,age)*(1-rebirth);
        if(kind==10)c*=1-.45*sink;
        if(kind==13){
            // The broken coating leaves a thin, dark liquid contact on the
            // far edge of the exposed orange center, strongest opposite the wake.
            float bare=smoothstep(.0,.025,age)*(1-rebirth);
            float lip=smoothstep(.928,1.009,r)*(1-smoothstep(1.028,1.067,r));
            float side=smoothstep(-.65,.68,-q.y+.26*q.x);
            float3 center=b.dye.rgb*(.967+.034*h)+float3(.021,.015,.008);
            center=lerp(center,float3(.193,.036,.062),lip*side*.934);
            c=lerp(c,center,bare);
            mask=max(mask,lip*side*bare);
        }
        else c=lerp(c,b.dye.rgb,sink*.63);
    }
    if(kind==3){
        float pip=yellowInclusion(b.q)*(1-smoothstep(0,.014,age)+smoothstep(.78,1.,rebirth));
        c=lerp(c,float3(1,.907,.205),pip);
    }
    // Reflected gold briefly catches the edge of the blue cap above it.
    if(medium.y==35 && abs(b.dye.b-.827)<.11){
        float near=1-smoothstep(.025,.075,length(b.sphere.xy-float2(-.4241,.1406)));
        float ageGold=fmod(medium.w+43.74-12.392,43.74);
        float light=(1-exp(-6.2*ageGold))*exp(-.19*ageGold)*near;
        float arc=ring*smoothstep(.61,.93,q.y)*light;
        c=lerp(c,float3(1,.757,.284),saturate(1.23*arc));
    }
    return float4(finishColor(c),mask*opacity*outputMode.y);
}
