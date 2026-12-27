// Full reduction of rendered RGB. No interpolation, subsampling or per-pixel readback.
Texture2D<float4> picture:register(t20);
RWTexture2D<float4> stats:register(u5);
groupshared float4 local[256];
[numthreads(16,16,1)]
void main(uint3 pos:SV_DispatchThreadID,uint3 group:SV_GroupID,uint j:SV_GroupIndex){
    uint w,h; picture.GetDimensions(w,h);
    float4 r=0;
    if (pos.x<w && pos.y<h) {
        float3 p=picture.Load(int3(pos.xy,0)).rgb;
        bool invalid=any((asuint(p)&0x7fffffff)>0x7f7fffff) || any(p<0);
        p=invalid?0:p;
        float y=dot(p,float3(.2126,.7152,.0722));
        r=float4(y,y*y,max(p.x,max(p.y,p.z)),invalid?1:0);
    }
    local[j]=r;
    GroupMemoryBarrierWithGroupSync();
    [unroll]for(uint n=128;n>0;n>>=1){
        if(j<n){
            float4 a=local[j],b=local[j+n];
            local[j]=float4(a.xy+b.xy,max(a.z,b.z),a.w+b.w);
        }
        GroupMemoryBarrierWithGroupSync();
    }
    if(!j) stats[group.xy]=local[0];
}
