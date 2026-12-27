// Per-frame timestamp pairs on an FP16 render target. Measure a continuous
// clock through bursts and complete transitions without presenting a window.
#include "../src/engine.h"
#include <cstring>
int main(int argc,char** argv) {
    const bool focus=argc==4 && !strcmp(argv[3],"focus");
    if(argc!=3 && !focus)return 1;
    try {
        GPU g;
        int hz=atoi(argv[2]);
        if (hz!=60 && hz!=200) return 1;
        Config cfg;
        cfg.cap=hz==60 ? 2 : 0;
        D3D11_TEXTURE2D_DESC d={3440,1440,1,1,DXGI_FORMAT_R16G16B16A16_FLOAT,{1,0},
                                D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET,0,0};
        ComPtr<ID3D11Texture2D> buffer;
        ComPtr<ID3D11RenderTargetView> target;
        check(g.dev->CreateTexture2D(&d,nullptr,&buffer));
        check(g.dev->CreateRenderTargetView(buffer.Get(),nullptr,&target));
        FILE* file=nullptr;
        if(fopen_s(&file,argv[1],"w"))return 2;
        fprintf(file,"rate,id,next,step,elapsed,gpu_ms,submit_ms\n");
        constexpr int batch=60;
        ComPtr<ID3D11Query> valid,stamps[batch+1];
        D3D11_QUERY_DESC q={D3D11_QUERY_TIMESTAMP_DISJOINT,0};
        check(g.dev->CreateQuery(&q,&valid));
        q.Query=D3D11_QUERY_TIMESTAMP;
        for(auto& s:stamps)check(g.dev->CreateQuery(&q,&s));
        struct Shot { int id, next, tenths; };
        constexpr Shot scenes[]={
            {35,0,146},{37,0,61},{41,0,91},{39,0,104},{32,0,110},
            {33,0,100},{34,0,40},{38,0,73},{43,0,40},{40,0,35},
            {50,0,93},{44,0,69},{45,0,81},{46,0,48},{55,0,55},{59,0,67},{83,0,69},
            {41,39,18},{41,44,18},{44,45,18},{54,55,18},{55,56,18},
            {83,55,18},{40,35,18},{35,41,18},{45,46,18},{55,70,18},
            {41,37,18},{37,41,18},{49,50,18},{50,51,18},{50,37,18},{37,55,18}
        };
        // Reproduce the individual frame timings of the three refined materials.
        constexpr Shot detail[]={
            {3,0,115},{46,0,171},{50,0,135},
            {3,46,18},{46,50,18},{50,3,18},{46,47,18},{45,46,18},
            {2,3,18},{3,4,18},{49,50,18},{50,51,18}
        };
        auto read=[&](ID3D11Query* stamp,void* dst,UINT bytes){
            HRESULT hr;
            while((hr=g.ctx->GetData(stamp,dst,bytes,0))==S_FALSE) Sleep(1);
            check(hr);
        };
        auto rt=target.Get();
        const Shot *list=focus?detail:scenes;
        for(size_t scene=0;scene<(focus?size(detail):size(scenes));++scene){
            Shot s=list[scene];
            int a=s.id-1,b=s.next-1,frames=s.tenths*hz/10;
            auto draw=[&](int j){
                double t=double(j)/hz;
                if(b<0){
                    g.render(rt,3440,1440,a,1.8+t,cfg,true);
                }else{
                    g.render(rt,3440,1440,a,looks[a].duration+t,cfg,true);
                    float u=clamp(float(t/1.8),0.f,1.f);
                    g.render(rt,3440,1440,b,max(0.,t),cfg,true,u*u*(3-2*u));
                }
            };
            for(int j=-8;j<0;++j)draw(j);
            for(int k=0;k<frames;k+=batch){
                double cpu[batch];
                int n=min(batch,frames-k);
                g.ctx->Begin(valid.Get());
                g.ctx->End(stamps[0].Get());
                for(int j=0;j<n;++j){
                    double t=now();
                    draw(k+j);
                    cpu[j]=(now()-t)*1000.;
                    g.ctx->End(stamps[j+1].Get());
                }
                g.ctx->End(valid.Get());
                g.ctx->Flush();
                D3D11_QUERY_DATA_TIMESTAMP_DISJOINT clock{};
                read(valid.Get(),&clock,sizeof(clock));
                if(clock.Disjoint)return 3;
                UINT64 x,y;
                read(stamps[0].Get(),&x,sizeof(x));
                for(int j=0;j<n;++j){
                    read(stamps[j+1].Get(),&y,sizeof(y));
                    fprintf(file,"%d,%d,%d,%d,%.6f,%.6f,%.6f\n",hz,s.id,s.next,k+j,
                            double(k+j)/hz,double(y-x)*1000/clock.Frequency,cpu[j]);
                    x=y;
                }
            }
            fflush(file);
        }
        fclose(file);
    }catch(const exception& e){ fprintf(stderr,"%s\n",e.what());return 4; }
    return 0;
}
