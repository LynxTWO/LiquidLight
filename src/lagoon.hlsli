// Paired forward and inverse maps from study/surface/lagoon.py.
// Each shear preserves area. Paint traces backward, while a flake's
// center follows the forward map. Radii and normals never pass through it.
float slowX(float y){return -.0009868+.0050969*clamp(y,-.57,.57);}
float slowY(float x){
    float q=(x-.166845)/.28;
    return -.0058406-.002*clamp(x,-.72,.72)+.0045864*exp(-q*q);
}
float leftCurrent(float2 p){return -.026*smoothstep(.25,.958495,p.y-.6870864*p.x);}
float curvature(float y){return tanh(clamp((y-.0510086)/.2497561,-6,6));}
float bend(float y){return -.021181*clamp(y,-.9,.9)-.07*curvature(y);}
float upCurrent(float x){return -.0412746*smoothstep(.3449115,.7288297,x);}
float2 lagoonMap(float2 p,float u,bool reverse){
    float signTime=reverse?-u:u;
    if(!reverse){
        p.x+=u*slowX(p.y);
        p.y+=u*slowY(p.x);
        p+=u*leftCurrent(p)*float2(1,.6870864);
    }
    // Height changes with horizontal position in the straightened channel.
    float x=p.x-bend(p.y);
    p.y+=signTime*upCurrent(x);
    p.x=x+bend(p.y);
    if(reverse){
        p-=u*leftCurrent(p)*float2(1,.6870864);
        p.y-=u*slowY(p.x);
        p.x-=u*slowX(p.y);
    }
    return p;
}
float2 lagoonTangent(float2 p){
    float q=curvature(p.y);
    float slope=-.021181-(.07/.2497561)*(1-q*q);
    return float2(slowX(p.y),slowY(p.x))+leftCurrent(p)*float2(1,.6870864)
           +upCurrent(p.x-bend(p.y))*float2(slope,1);
}
