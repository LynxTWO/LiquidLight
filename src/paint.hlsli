// Spatial material fields. One layer per look, no sequence or frame index.
Texture2D<float> film : register(t5);
Texture2DArray<float4> capPigment : register(t11);
Texture2D<float4> dyeField : register(t6);
Texture2DArray<float4> currentsMap : register(t7);

float framing(){
    return lens.x * (1+.26*clamp(view.x/view.y-1.77778,0,2.8));
}
float3 filmCoord(float2 q){
    float2 x=q*float2(.5625,1);
    if(lens.w==6){
        float m=medium.y==18?-.35:-.96;
        float extra=x.x-clamp(x.x,-.455,.455);
        x.y-=m*extra*1.77778;
        x.x-=.93*extra;
    }
    // Offset the continuation so the two sides of a fold do not form a straight seam.
    float2 d=max(0,abs(x)-(lens.w==9?.50:(guided && medium.y==3)?.497:.43));
    if(lens.w==6)d.x=0;
    x+=min(.27,d.yx)*float2(.54*sin(12*x.x+view.w),.81*cos(8*x.y+view.w));
    x+=.014*saturate(15*max(d.x,d.y))*sin(22*x.yx+view.w);
    return float3(clamp(1-abs(frac(.5*x+.25)*2-1),.005,.995),medium.z);
}
float heightAt(float2 p){return film.SampleLevel(repeatLinear,filmCoord(p).xy,filtering.x);}
float4 streamAt(float2 p){
    float3 uv=filmCoord(p);
    // Oil and ember motion retain the calibrated 192 x 108 fit in the
    // first quadrant. The other materials use the full 384 x 216 guide.
    if(lens.w==9 || lens.w==12)uv.xy*=.5;
    return currentsMap.SampleLevel(repeatLinear,uv,0)*2-1;
}
float3 pigmentAt(float2 q,float h,out float mean){
    float4 a=dyeField.SampleLevel(repeatLinear,filmCoord(q).xy,filtering.y);
    mean=a.w;
    return h*a.rgb/max(.21,.66*max(a.r,max(a.g,a.b))+.113333*dot(a.rgb,1));
}
// Residual circulation of the bloom after the first outward rush.
float2 bloomEddy(float2 p) {
    float t=advection.w;
    return advection.z*float2(.0031*sin(8*p.y+.36*t),.0022*cos(7*p.x-.51*t));
}
float2 along(float2 axis){
    float2 n=axis*rsqrt(1.e-6+dot(axis,axis));
    return float2(sqrt(saturate(.5+.5*n.x)),(n.y<0?-1:1)*sqrt(saturate(.5-.5*n.x)));
}
float2 perp(float2 a){return float2(-a.y,a.x);}
#include "lagoon.hlsli"
// The small patch under the left gold cap is a tongue of blue paint.
// It thins as the neighboring pigment moves, then fans out to the left.
float3 lagoonWake(float2 p,float3 color) {
    float2 q=(p-wake.xy)/max(.001,wake.z);
    [branch]if(q.y>-.22 && q.y<4.6 && abs(q.x)<4.8 && wake.z>0){
        float u=advection.y;
        float open=smoothstep(.3,4.7,u);
        float2 n=N(q*2.4+.11*u).xz;
        float down=max(0,q.y);
        float axis=q.x-.214+(.24*open+.043*sin(.72*u))*q.y+.024*n.x;
        float tip=2.01+.82*open+.17*sin(u*.9)+.103*n.y;
        float thick=.228+.192*open+.188*sin(saturate(down/tip)*3.14159);
        float toe=smoothstep(.06,.68,down)*(1-smoothstep(tip-.93,tip+.146,down));
        float finger=(1-smoothstep(.55*thick,1.15*thick,abs(axis)))*toe;
        float edge=q.x+1.17*down+.13*n.y-.59;
        float other=(1-smoothstep(.322,.654,abs(edge)))*(1-smoothstep(2.22,3.44,down));
        other*=smoothstep(.28,1.14,down);
        float3 ink=float3(.027,.508,.769)+float3(.012,.086,.122)*(n.y+.4*n.x);
        float coverage=max(finger,other)*(.89-.28*smoothstep(0.,2.,wake.w));
        color=lerp(color,ink,coverage);
    }
    return color;
}
// A compactly supported pressure wave carries pigment away from a rupture.
// Map the moving surface back to the material beneath. For the free flakes
// invert this same monotone function with a few Newton steps per vertex.
float2 waveBack(float2 p){
    [loop]for(int k=(int)waveInfo.x-1;k>=0;k--){
        float4 w=waves[k];
        float2 x=p-w.xy;
        float t=saturate(1-w.z*dot(x,x));
        p-=x*(w.w*t*t);
    }
    return p;
}
float2 waveForward(float2 p){
    [loop]for(int k=0;k<(int)waveInfo.x;k++){
        float4 w=waves[k];
        float2 x=p-w.xy;
        float d2=w.z*dot(x,x);
        [branch]if(d2<1 && d2>1.e-14){
            float d=sqrt(d2),r=min(1.,d+.29*w.w);
            [unroll]for(int s=0;s<4;s++){
                float v=r*r,t=w.w*(1-v);
                r-=(r*(1-t*(1-v))-d)/(1-t*(1-5*v));
            }
            p+=x*(r/d-1);
        }
    }
    return p;
}
// A tongue of orange paint moves through the lower border of Gold shoal.
// The two shears are area preserving. Their inverse is used for sampling
// material and the forward map carries individual resolved pearl flakes.
float2 shoalMap(float2 p,bool backward){
    float t=view.z;
    float x=.059*sin(.42*t);
    float y=.083*sin(.31*t);
    if(backward){
        p.y-=y*sin(4.1*p.x+.65*t+.61);
        p.x-=x*sin(3.2*p.y+.42*t);
    }else{
        p.x+=x*sin(3.2*p.y+.42*t);
        p.y+=y*sin(4.1*p.x+.65*t+.61);
    }
    return p;
}
float3 shoalPaint(float2 p,float3 base){
    float2 uv=(p-advection.xy)/advection.zw;
    [branch]if(all(abs(uv)<=1.09)){
    float2 q=shoalMap(uv,true);
    q+=.012*N(q*5+.15*view.z).xy+.004*N(q*19-view.z*.09).yz;
    float4 flow=capPigment.SampleLevel(repeatLinear,float3(clamp(.5+.5*q,.005,.995),waveInfo.y),0);
    float ridge=exp2(-23*abs(flow.a-.48));
    float3 dye=flow.rgb;
    float v=N(q*4.1).y;
    float2 stripe=float2(q.x+.084*sin(q.y*4+v),q.y);
    float thread=fb(stripe*float2(8.2,3.3)-.12*view.z);
    dye+=float3(.083,.063,.021)*(thread+.41*v)+.071*ridge;
    dye+=float3(.19,.02,.012)*(1-smoothstep(-.37,.44,q.y))*(1-dye);
    float alpha=smoothstep(.063,.753,flow.a);
    base=lerp(base,dye,alpha);
    }
    return base;
}
// Two velocity fields describe the slow lateral flow and the current
// beneath the opening white bead. Trace the second, then the first.
// Both act on the substrate. The caps have independent mass and drift.
float2 milkCurrent(float2 p){
    const float4 units=float4(.15,.15,.228,.228)/127;
    float2 step=advection.xy;
    [branch]if(step.y>0){
        [unroll]for(int j=0;j<4;++j){
            float3 q=float3(.5*clamp(.5+float2(.5625,1)*p,.005,.995),medium.z);
            p-=(currentsMap.SampleLevel(repeatLinear,q,0).zw*255-128)*(step.y*units.z);
        }
    }
    [unroll]for(int i=0;i<5;++i){
        float3 q=float3(.5*clamp(.5+float2(.5625,1)*p,.005,.995),medium.z);
        p-=(currentsMap.SampleLevel(repeatLinear,q,0).xy*255-128)*(step.x*units.x);
    }
    return p;
}
float2 spine(float2 p){
    // Straight, bowed, and upright rachises. The fine centerline is in the relief.
    int i=(int)medium.y;
    float slope=i==26?.39:i==27?.28:i==75?.45:i==77?.35:i==78?.47:i==80?.26:i==25?-.12:0;
    if(i==76)return float2(.22,1)*.9766;
    if(i==73)return float2(1,0);
    return normalize(float2(1,slope+.082*sin(5*p.x+view.w)));
}
float2 feather(float2 p,float t,float2 tangent,float detail,out float silk){
    float2 axis=spine(p);
    float u=dot(axis,p),v=dot(perp(axis),p)-.013*sin(u*6+view.w);
    float side=v<0?-1:1;
    float spread=smoothstep(.004,.245,abs(v));
    float2 barb=perp(axis)*side+axis*(.18+.14*sin(13*u+.42*t));
    barb=normalize(lerp(barb,tangent*(dot(tangent,barb)<0?-1:1),.58*spread));
    float2 a=float2(u-.21*abs(v),abs(v));
    float4 forks=N(a*float2(22,5)+float2(view.w,-t*.36));
    float fan=(.55*forks.x+.45*N(a*float2(56,9)-float2(0,t*.58)).y);
    float split=a.x+.021*fan+.008*sin(12*a.y-1.3*t+u*19);
    float2 strand=float2(split*196,a.y*14-t*.83);
    float fibril=N(strand).x+.56*N(2.67*strand).w;
#ifdef HIGH_INK
    fibril+=.34*N(strand*float2(5.2,3.1)).z;
    fibril+=.2*N(strand*float2(8.4,3.8)).y;
#endif
    // At native resolution much of the structure is present in the
    // dye itself. Leave pale, flat parts of the vane undisturbed.
    silk=(fibril+.28*fan)*spread;
    // The soft tips separate into fingers while the shaft stays pinned.
    return p-spread*detail*(barb*(.0076*fan+.0012*fibril)+perp(barb)*.0019*forks.y)
            -barb*spread*.009*sin(.9*t+3*u+view.w);
}
#include "embers.hlsli"
float3 paint(float2 uv,int k,float speck){
    uv-=turn(waveInfo.zw,lens.y)*framing();
    float t=view.z,u=t,detail=lens.z;
    float4 cam=current;
    if(medium.y==32)cam.xy*=float2(.057,.354);
    float2 p=turn(uv/framing()-turn(cam.xy,lens.y),-lens.y-cam.z)*exp(-cam.w);
    [branch]if(k==9){
        p=waveBack(p);
        [branch]if(medium.y==37)p=milkCurrent(p);
        if(medium.y==35)p=lagoonMap(turn(p,cam.z)*exp(cam.w)+cam.xy,advection.x,true);
    }
    float4 stream=streamAt(p);
    float2 flow=stream.xy*material.x;
    float2 tangent=along(stream.zw);
    float order=saturate(length(stream.zw));
    float strength=min(.105,material.x);
    float2 q=p;
    float2 travel=float2(.27,-.19)*t+view.w;
    float4 eddy=N(4.3*p+travel);
    // Midpoint backtrace. Bound the excursion to protect very fine veins from folding.
    float span=2.64/(1+strength*3);
    float dt=span*sin(u/span);
    if(guided && medium.y==3)dt=advection.x;
    float2 mid=p-.38*dt*flow;
    float2 movement=dt*lerp(flow,streamAt(mid).xy*material.x,.56);
    if(guided && medium.y==3)q-=lerp(dt*flow,movement,.47)+bloomEddy(p);
    else if(medium.y!=37)q-=movement*(k==9?(medium.y==35?.038:.24):.86)/(1+4*length(movement));
    float silk=0;
    [branch]if(k==8) {
        q=feather(q,t,tangent,detail,silk);
    }else if(k==9){
        q+=(medium.y==37?.27:1)*(.004*eddy.zw+.0016*N(q*21+travel).xy);
    }else if(k==6){
        float2 skew=float2(.013*sin(3*p.y+.52*t),.009*cos(4*p.x+.75*t));
        q+=skew+.0028*detail*eddy.xy;
    }else if(guided && medium.y==3){
        // The remaining pair of coefficients describes the dye response.
        // Skip the radial ripple and fibre bevel for this material.
        order=0;
        tangent=0;
    }else if(k==2 || k==1){
        float2 origin=float2(0,medium.y==11?-.52:medium.y==5?-.25:0);
        float2 r=p-origin;
        float radius=length(r);
        float2 ray=r/max(.04,radius);
        float2 cell=N(ray*(k==1?4:12)+travel).xy;
        float ripple=N(ray*57+cell*2+radius-t*.51).x;
        q+=ray*(.009*sin(6*radius-.64*t)+.008*cell.y+.002*ripple)*detail;
        q+=perp(ray)*.009*cell.x*smoothstep(.04,.34,radius);
        silk=ripple*.56;
    }else{
        float speed=.34+3*strength;
        float amp=(k==7?.11:k==5?.14:.19)*detail;
        // Neighbouring vortices rotate in opposite directions to roll and pleat the flow.
        [unroll]for(int j=0;j<5;j++){
            float4 seed=rand4(float2(j*7+11,view.w));
            float2 center=(seed.xy-.5)*float2(1.74,.99)+.059*sin(seed.zw*31+t*speed);
            float spin=amp*sin(t*speed*(.8+seed.w)+seed.z*27);
            q=spiral(q,center,spin,.13+.24*seed.z);
        }
        q+=min(.018,.002+strength*.108)*eddy.xy;
        q+=detail*(.0025*N(15*q-travel).zw+.00091*N(39*q+travel).yz);
        if(k==7)q.x+=.0042*detail*sin(q.y*84+eddy.z*3+t);
        if(k==3)q+=normalize(p+.000001)*.007*sin(length(p)*27-t+eddy.x);
    }
    float2 ds=float2(.0022,0);
    float h=heightAt(q);
    float mean;
    float3 c=pigmentAt(q,h,mean);
    [branch]if(guided && medium.y==3){
        // Two independent changes of color along a material trajectory.
        float2 change=streamAt(q).zw;
        float3 wash=change.x*float3(-.804,-.565,.188)+change.y*float3(.083,.205,.975);
        c+=advection.y*wash;
        float low=film.SampleLevel(repeatLinear,filmCoord(q).xy,max(1.,filtering.x));
        c*=.998+.21*(h-low)/max(.08,h);
    }
    float2 grad=float2(heightAt(q+ds)-heightAt(q-ds),heightAt(q+ds.yx)-heightAt(q-ds.yx));
    float ridge=h-mean;
    float facing=dot(grad,float2(-.51,-.86));
    float scratch=N(281*q+.35*eddy.xy).z;
#ifdef HIGH_INK
    // Short directional diffusion along the local fibre, and a second bevel at the meniscus.
    float2 offset=.0058*tangent;
    float a=heightAt(q+offset),b=heightAt(q-offset);
    float trough=max(0,(a+b)*.5-h);
    float2 fine=float2(heightAt(q+.42*ds)-heightAt(q-.42*ds),heightAt(q+.42*ds.yx)-heightAt(q-.42*ds.yx));
    facing+=.48*dot(fine,float2(-.51,-.86));
    c*=1-detail*trough*.38;
    c+=.042*order*(a+b-2*h)*c;
    scratch+=.46*N(607*q+eddy.yz).x;
#endif
    [branch]if(medium.y==37){
        // A thin rose-colored sheet advances across the thicker vermilion
        // pool. Its darker curved edge folds under the fresh white paint.
        float2 at=turn(uv/framing(),-lens.y);
        float x=at.x-.016-.028*advection.z;
        float red=smoothstep(.34,.805,c.r-c.g);
        float sheet=smoothstep(-.095,.063,at.y)*(1-smoothstep(.226,.377,abs(x)));
        float front=.091+.053*advection.z+.19*advection.w-.133*(1-exp2(-37*x*x));
        float d=at.y-front+.009*eddy.x;
        float thin=smoothstep(.03,2.55,advection.z);
        float chroma=red*sheet*thin*exp2(-6.8*x*x);
        float edge=exp2(-52*abs(d));
        float3 rose=lerp(float3(.995,.308,.377),float3(1,.252,.341),smoothstep(-.013,.013,d));
        rose-=float3(.018,.102,.268)*edge;
        rose+=(.14*(h-mean)+.023*eddy.y+.51*(c.r-.971))*float3(.34,.76,1);
        c=lerp(c,rose,saturate(chroma));
        float reflected=smoothstep(-.52,-.31,at.x)*(1-smoothstep(-.221,-.07,at.x));
        reflected*=smoothstep(-.41,-.267,at.y)*(1-smoothstep(-.19,-.04,at.y));
        c=lerp(c,float3(.942,.062,.095),.66*reflected*red);
    }
    float gleam=saturate(.9*facing+.20*ridge);
    float lit=detail*(k==9?.61:(guided && medium.y==3)?.101:k==2?.165:.31);
    float grainScale=.23+.77*smoothstep(.012,.082,abs(ridge)+.45*length(grad));
    [branch]if(k==5 || k==6 || k==7 || k==3){
        // Thin bright laminae follow the pigment contour, including at rolled edges.
        float phase=67*mean+19*h+2.3*eddy.w+sin(5*q.x+u*.25);
        float lineAA=1-smoothstep(.65,2.9,fwidth(phase));
        float glint=pow(saturate(.5+.5*cos(phase)),9)*order*lineAA;
        c*=1+lit*(.18*ridge+.16*facing+.046*glint+.017*scratch*grainScale);
        c+=lit*(.08*gleam+.03*glint*h+.08*max(0,ridge));
    }else{
        c*=1+lit*(.15*ridge+.12*facing+(.072*silk+.017*scratch)*grainScale);
        c+=lit*(.083*gleam+.08*max(0,ridge));
        if(k==1)c+=.32*gleam*gleam;
    }
    if(k==8 || k==2 || k==1)
        c*=1-smoothstep(.832,1.065,abs(p.x));
    if(guided && medium.y==3)c*=1-smoothstep(.87,.928,abs(p.x));
    [branch]if(medium.y==35)c=lagoonWake(turn(uv/framing(),-lens.y),c);
    [branch]if(medium.y==39)c=shoalPaint(turn(uv/framing(),-lens.y),c);
    return c+speck*.004*saturate(h*8);
}
float3 finishColor(float3 c){
    return encode(lerp(dot(c,float3(.2126,.7152,.0722)),c,outputMode.z));
}
float4 PS(float4 pos:SV_Position):SV_Target{
    float2 uv=(pos.xy-.5*view.xy)/min(view.x,view.y);
    float speck=grain(pos.xy);
    int k=(int)lens.w;
    float3 c;
    [branch]if(medium.x>=0)c=inkVolume(turn(uv,-lens.y)/lens.x,view.z,k,lens.z,speck);
    else if(k==12)c=emberCloud(turn(uv/framing(),-lens.y));
    else c=paint(uv,k,speck);
    return float4(finishColor(c),outputMode.y);
}
#include "drops.hlsli"
