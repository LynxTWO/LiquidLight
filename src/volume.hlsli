// Extinction, normalized pigment proportions and measured advection.
// These are spatial fields. There is no time axis or image sequence.
Texture2D<float> extinction : register(t2);
Texture2D<float4> pigment : register(t3);
Texture2DArray<float4> transport : register(t4);

float3 coord(float2 p) {
    // Continue near the walls without wrapping across the opposite edge.
    float2 x = abs(p*float2(.5625,1));
    float2 d = max(0,x-.481);
    x = min(.498,x-d+d/(1+57*d));
    return float3(.5+sign(p)*x,medium.x);
}

float4 sampleFlow(float2 p){
    return 2*transport.SampleLevel(repeatLinear,coord(p),0)-1;
}
float2 spiral(float2 p,float2 center,float spin,float radius) {
    float2 q=(p-center)/radius;
    return center+radius*turn(q,spin*exp2(-dot(q,q)*1.65));
}

// RGB stores the material displacement in world coordinates, A the advected
// extinction coefficient. The second grid stores the incident light times dye.
Texture3D<float4> plume : register(t12);
Texture3D<float4> illuminated : register(t13);
Texture2D<float4> rayLight : register(t17);
Texture2D<float4> rayState : register(t18);
static const float3 tank=float3(1.77777778,1,.48);

// Limit outward characteristics continuously as they approach the
// capture boundary. An oblique current still moves along the other axis.
float2 materialTrace(float2 p,float2 shift) {
    float2 room=max(.00005,.5*tank.xy-sign(shift)*p);
    float2 ratio=shift/room;
    return p+shift*rsqrt(1+ratio*ratio);
}

#include "gossamer.hlsli"
float3 inkVolume(float2 p,float t,int k,float detail,float speck){
    // Extend the atmospheric margin near the walls without smearing the
    // last column of voxels over the rest of an ultrawide or vertical screen.
    // Match the reference camera at 16:9. Grow the aerial views to fill an
    // ultrawide while keeping isolated jets inside their dark surroundings.
    float aspect=view.x/view.y;
    float framingMix=smoothstep(1.7777778,2.388889,aspect);
    float base=k==11?1:(k>=14?1.13:1.29);
    float coverage=k==11?1.244:k>=14?1.13:k==10?1.27:1.32;
    p*=base/lerp(1,coverage,framingMix);
    // Keep the descending turn in the ultrawide crop. Move the lens, leaving
    // the tank, pressure field and all material coordinates in world space.
    if(guided && medium.y==46){
        float pan=smoothstep(1.7,7.5,current.w)*(1-smoothstep(8.3,17.5,current.w));
        p.y+=.183*framingMix*pan;
    }
    float2 outside=max(0,abs(p)-float2(.71,.38));
    float2 fade=smoothstep(float2(.81+.047*framingMix,.476),float2(.971,.608),abs(p));
    float2 bend=N(p*4.9+view.w+t*.139).xy;
    p+=.16*min(.26,outside+outside.yx)*bend;
    float wall=max(0,abs(p.x)-(.822+.034*framingMix));
    float mass=(k>=14 || medium.y==89)?1-smoothstep(0,.19,wall):1;
    mass*=(1-fade.y)*(1-fade.x);
    float2 uv=clamp(coord(p).xy,float2(.0032,.0053),float2(.9968,.9947));
    float4 ray=rayLight.SampleLevel(repeatLinear,uv,0);
    float4 volume=rayState.SampleLevel(repeatLinear,uv,0);
    float3 scattering=ray.rgb;
    bool veil=guided && medium.y==46;
    float age=current.w;
    float opacity=ray.a, transmittance=1-opacity;
    float z=lerp(.5,volume.w,.28);
    float3 shift=volume.xyz;
    float2 loc=materialTrace((uv-.5)*tank.xy,shift.xy);
    float3 rest=float3(loc,(z-.5)*tank.z+shift.z);
    float3 whirl=rest*.74+view.w*.037+float3(-.035,.026,.017)*t;
    float4 a0=clouds.SampleLevel(repeatLinear,whirl,0)*2-1;
    float4 a1=clouds.SampleLevel(repeatLinear,whirl*2.35+.029*a0.xyz+t*.011,0)*2-1;
    float4 a2=clouds.SampleLevel(repeatLinear,whirl*5.1+.045*a1.xyz+view.w*.023,0)*2-1;
    float2 strands=float2(a0.y,-a0.x)*.0045+float2(a1.y,-a1.x)*.0016+.00075*a2.xy;
    float2 q=loc+detail*strands*(veil?.31:1);
    float d=extinction.SampleLevel(repeatLinear,coord(q).xy,filtering.x);
    float4 dye=pigment.SampleLevel(repeatLinear,coord(q).xy,filtering.y);
    [branch]if(veil && filtering.x<1){
        float footprint=extinction.SampleLevel(repeatLinear,coord(q).xy,1);
        d=lerp(d,footprint,.34);
    }
    float fine=1-exp2(-4.2416*d*d);
    float3 hue=dye.rgb*1.235;
    // Local optical contrast is measured relative to the material footprint.
    // Only the narrow density residual is reconstructed above the voxel bandwidth.
    float broad=max(.003,.947*dye.a);
    float delta=fine-broad;
    float detailGain=k==11?1.04:k==10?.997:k>=14?1.17:1.024;
    detailGain*=material.z;
    // Preserve mid-scale definition after the view ray has integrated
    // extinction across multiple cells, including at preview sizes.
    detailGain*=filtering.z;
    detailGain*=1+.025*min(2.,filtering.x);
    float shade=clamp((opacity+.057)/(broad+.057),.32,1.28);
    float3 lit=scattering/max(.035,opacity);
    float3 pigmentDetail=lerp(lit,hue,.52*smoothstep(.035,.32,broad));
    float survival=lerp(1,saturate(1.49*(opacity+.006)/(broad+.023)),.72);
    survival*=1+.036*saturate(broad*5);
    float3 residual=pigmentDetail*delta*detailGain*sqrt(shade)*survival;
    // Two adjacent folds can have equal optical depth but different
    // dye ratios. Restore only the color contrast above the projected
    // voxel bandwidth at the very same advected material coordinate.
    float3 coarseDye=pigment.SampleLevel(repeatLinear,coord(q).xy,max(2.42,filtering.y)).rgb*1.235;
    float3 dyeEdge=hue-coarseDye;
    float tintWeight=smoothstep(.023,.27,broad)*min(fine,1.24*opacity+.016);
    float chromaGain=filtering.w*(k==13?.98:(k>=14?.82:.72));
    residual+=chromaGain*tintWeight*dyeEdge*sqrt(shade)*survival;
    float3 result=scattering+max(residual,-scattering*.95);
    // Suppress a diffuse envelope outside a steep, isolated jet while
    // preserving the thin plume and the color mixing within it.
    if(k>=14) {
        float edge=1-smoothstep(.005,.20,.09*broad+fine);
        result*=1-.93*edge;
    }
    float body=dot(scattering,float3(.21,.72,.07));
    result+=.055*scattering*smoothstep(.12,.42,body);
    // Where transported dye is very thin, suppress the uniform halo left
    // by resampling near a free boundary. Small curls keep their contrast.
    float low=1-smoothstep(.01,.34,fine+.62*opacity);
    result*=1-low*(veil?.18:.46);
    float thin=exp2(-35*abs(a0.w+.42*a1.w+.10*a2.w));
    float band=exp2(-54*abs(a1.w+.18*a2.w));
    float strandWeight=veil?.01:k==11?.113:k==10?.042:.024;
    float sheen=detail*strandWeight*(thin+.46*band-.15);
    result*=1+sheen+(veil?.00646:.019)*a1.w+(veil?.00306:.009)*a2.w;
    result+=(veil?.0039:.026)*hue*thin*opacity*transmittance;
    // Return light scattered in the surrounding liquid to the very
    // darkest dye. Preserve the relative color of the transported cloud.
    float luminous=dot(result,float3(.2126,.7152,.0722));
    float multiple=(k==14?.089:k==15?.05:.026)*smoothstep(.015,.22,opacity);
    result=lerp(result,luminous,multiple);
    float2 dx=float2(.00185,.00225);
    float a=extinction.SampleLevel(repeatLinear,coord(q+dx).xy,filtering.x);
    float b=extinction.SampleLevel(repeatLinear,coord(q-dx).xy,filtering.x);
    result+=hue*((veil?.016:.074)*(a-b)+.094*(2*d-a-b))*saturate(6*fine);
#ifdef HIGH_INK
    float2 dy=float2(-.0022,.0016);
    a=extinction.SampleLevel(repeatLinear,coord(q+dy).xy,filtering.x);
    b=extinction.SampleLevel(repeatLinear,coord(q-dy).xy,filtering.x);
    result+=hue*.11*(2*d-a-b)*saturate(5*fine);
#endif
    // Fit intensity without changing the hue of the suspended dye.
    float peak=max(.02,max(result.x,max(result.y,result.z)));
    result*=material.x*pow(peak,material.y-1);
    [branch]if(veil && age>0 && age<10){
        // Resolve the column's narrow tangency above the voxel bandwidth.
        float4 arc=rollSection(p,age);
        float front=arc.x+detail*(1.83*a0.y+.63*a1.y+.27*a2.z);
        float pinch=arc.y;
        float w=max(.38,135/min(view.x,view.y));
        float lobe=front-1.92*pinch;
        float core=exp2(-abs(lobe)/max(w,.71*pinch));
        float inner=exp2(-abs(lobe+(5.4+.7*a0.w)*pinch)/max(w,.57*pinch));
        float trailing=exp2(-abs(lobe-(8.1+1.6*a0.x)*pinch)/max(w,1.*pinch));
        float valley=exp2(-abs(lobe)/max(w,4.5*pinch));
        float lines=core+.62*inner+.3*trailing-.22*valley;
        float amount=arc.z*(1+6.2*(1-pinch));
        float column=saturate((opacity-.047)*5);
        result+=float3(.72,.872,1)*column*(1-result)*amount*lines*.38;
    }
    result+=speck*(veil?.004:.0045)*opacity;
    return max(0,result)*mass;
}
