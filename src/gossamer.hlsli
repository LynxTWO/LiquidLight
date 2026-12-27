// A thin sheet of vapor rolls forward and then under the vortex.
// The view ray grazes the sheet at the bright outer edge.
// Signed distances are in 360ths of the picture height.
float4 rollSection(float2 p,float t){
    if(t<=.005 || t>=10.0)return float4(120,0,0,0);
    float s=min(t,8.6);
    // Fit the outer tangent, axis, crest and leading tip in source seconds.
    float right=424.3+s*(-8.67+s*(-3.37+.212*s));
    float level=191.9+s*(13.57+s*(.81-.242*s));
    float top=149.9+s*(8.96+s*(-.10-.068*s));
    float tip=198.4+s*(9.62+s*(4.21-.346*s));
    float2 d=(p*360+float2(320,180))-float2(right,level);
    float y=d.y;
    float rx=62+15*smoothstep(2,7,s), ry=level-top;
    float u=length(float2(1+d.x/rx,y/ry));
    float arch=(u-1)*rx;
    float rt=3+12*smoothstep(0,1.5,t)*(1-smoothstep(3.2,7.1,t));
    float v=max(0,y-tip+level+rt);
    float sag=max(0,y-v);
    float x=d.x+.0048*sag*sag;
    float lip=length(float2(max(0,x+rt),v))-rt;
    float curve=lerp(arch,lip,smoothstep(-5,3,y));
    float back=smoothstep(-1.82,-.49,d.x/rx);
    back*=1-smoothstep(-21.,0.,y)*(1-smoothstep(-rt-8,-rt+.25,x));
    float neck=1-smoothstep(-rt-10,-rt+7,x);
    float envelope=back*(1-smoothstep(.1,.8,neck)*(1-smoothstep(.1,1,v/rt)));
    float shrink=1-.63*smoothstep(-30,35,y);
    shrink*=1-.49*smoothstep(1.,rt,v);
    float growth=smoothstep(.04,1.94,t)*(1-smoothstep(7.38,9.86,t));
    float taper=(.24+.91*(1-smoothstep(-31,22,y))+.09*smoothstep(.52,.97,v/rt));
    float cavity=exp2(-.00048*(d.x+63)*(d.x+63)-.00096*(y-6)*(y-6));
    return float4(curve,shrink,growth*envelope*taper,cavity*growth);
}
