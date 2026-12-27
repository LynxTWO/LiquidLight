// Compile the guided sheet kernels separately. Constant folding removes
// the folded sheet functions from all other materials, including previews.
#ifdef GUIDED
static const bool guided=true;
#else
static const bool guided=false;
#endif
// Coordinates are fractions of the short side. All animation uses elapsed seconds.
cbuffer Frame : register(b0) {
 float4 view; // width, height, seconds, seed
 float4 lens; // magnification, angle, detail, family
 float4 outputMode; // scRGB white, transition weight, saturation, bead pass
 float4 highlights; // scRGB peak, reciprocal, knee and shoulder width
 float4 medium; // density layer, preset number, paint layer, elapsed time
 float4 current;
 float4 material; // paint: velocity, first flake, count, layer. Volume: exposure, gamma, detail, flow
 float4 tiles; // first tile, columns, quality
 float4 tilesCenter; // projected view, position and half-size
 float4 cameraSlip; // velocity correction relative to the camera on this material
 float4 advection; // broad transport, seconds, residual transport, shader rate
 float4 waveInfo; // wave count, pool layer, optical offset xy
 float4 waves[8]; // origin, inverse squared support radius, displacement fraction
 float4 wake; // projected center, radius and age of the inlet feeding a paint streak
 float4 filtering; // projected scalar and color texture mip levels
};
Texture3D clouds : register(t1);
Texture2D noiseMap : register(t0);
SamplerState repeatLinear : register(s0);
float2 turn(float2 p,float a) {
 float s,c; sincos(a,s,c); return float2(c*p.x-s*p.y,s*p.x+c*p.y);
}
float2 M(float2 p){return float2(.8*p.x-.6*p.y,.6*p.x+.8*p.y);}
float4 rand4(float2 p){return noiseMap.SampleLevel(repeatLinear,(p+.5)/512,0);}
float4 N(float2 p) {
 float2 u=frac(p);
 return rand4(floor(p)+u*u*(3-2*u))*2-1;
}
float fb(float2 p) {
 float a=0,w=.62;
 [unroll] for (int i=0;i<6;i++){a+=N(p).z*w;p=M(p)*2.05+8.45;w*=.56;}
 return a;
}
float grain(float2 uv){return rand4(floor(uv)).x-.5;}
#include "volume.hlsli"
float4 VS(uint id:SV_VertexID):SV_Position{
 return float4(id==2?3:-1,id==1?3:-1,0,1);
}
// Compress only the bright end of the scRGB range. Scale all channels
// by one factor to keep a saturated pigment the same hue.
float peakChannel(float3 c){return max(c.x,max(c.y,c.z));}
float3 rollHighlights(float3 c){
    float p=peakChannel(c);
    float over=max(0,p-highlights.z);
    float compression=over*over/(over+highlights.w);
    return c*(1-compression/max(.0001,p));
}
float3 encode(float3 c){
 c=max(0,c);
 if(outputMode.x>0) c=rollHighlights(pow(c,2.2)*outputMode.x);
 return c;
}
#include "paint.hlsli"
#include "surface.hlsli"
