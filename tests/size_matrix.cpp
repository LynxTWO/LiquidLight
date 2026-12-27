// Render all presets across long, tall and standard layouts. Reduce the
// full RGB output on the GPU so checking 8K images needs little host RAM.
#include "../src/engine.h"
#include "size_count.h"
int main(){
    try {
        GPU g;
        Config cfg;
        ComPtr<ID3D11ComputeShader> test;
        check(g.dev->CreateComputeShader(checkSize,sizeof(checkSize),nullptr,&test));
        FILE* file=nullptr;
        if (fopen_s(&file,"obj/resolution.csv","w"))return 2;
        fprintf(file,"width,height,hdr,deep,id,pixels,avg_y,sd_y,peak,invalid\n");
        unsigned failures=0;
        constexpr UINT sizes[][2]={{7680,4320},{4320,7680},{8192,4320},{4320,8192},
                                   {5120,1440},{7680,960},{960,7680},{1919,1079},{3440,1440}};
        for(auto& sz:sizes)for(int hdr=0;hdr<2;hdr++){
            auto w=sz[0],h=sz[1],cw=(w+15)/16,ch=(h+15)/16;
            D3D11_TEXTURE2D_DESC desc={w,h,1,1,hdr?DXGI_FORMAT_R16G16B16A16_FLOAT:DXGI_FORMAT_B8G8R8A8_UNORM,
                     {1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE,0,0};
            ComPtr<ID3D11Texture2D> surface,reduced,host;
            ComPtr<ID3D11RenderTargetView> rt;
            ComPtr<ID3D11ShaderResourceView> read;
            ComPtr<ID3D11UnorderedAccessView> out;
            check(g.dev->CreateTexture2D(&desc,nullptr,&surface));
            check(g.dev->CreateRenderTargetView(surface.Get(),nullptr,&rt));
            check(g.dev->CreateShaderResourceView(surface.Get(),nullptr,&read));
            desc.Format=DXGI_FORMAT_R32G32B32A32_FLOAT;
            desc.Width=cw;desc.Height=ch;
            desc.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
            check(g.dev->CreateTexture2D(&desc,nullptr,&reduced));
            check(g.dev->CreateUnorderedAccessView(reduced.Get(),nullptr,&out));
            desc.BindFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
            check(g.dev->CreateTexture2D(&desc,nullptr,&host));
            auto ctx=g.ctx.Get();
            double pixels=double(w)*h;
            for(int deep=0;deep<2;deep++) for(int i=0;i<countLooks;i++){
                cfg.cap=deep?2:0;
                g.render(rt.Get(),w,h,i,1.8,cfg,hdr!=0);
                ctx->OMSetRenderTargets(0,nullptr,nullptr);
                ctx->CSSetShader(test.Get(),nullptr,0);
                ctx->CSSetShaderResources(20,1,read.GetAddressOf());
                ctx->CSSetUnorderedAccessViews(5,1,out.GetAddressOf(),nullptr);
                ctx->Dispatch(cw,ch,1);
                ID3D11UnorderedAccessView* blank=nullptr;
                ID3D11ShaderResourceView* empty=nullptr;
                ctx->CSSetUnorderedAccessViews(5,1,&blank,nullptr);
                ctx->CSSetShaderResources(20,1,&empty);
                ctx->CopyResource(host.Get(),reduced.Get());
                D3D11_MAPPED_SUBRESOURCE m{};
                check(ctx->Map(host.Get(),0,D3D11_MAP_READ,0,&m));
                double sum=0,sq=0;
                unsigned invalid=0;
                float peak=0;
                for(UINT y=0;y<ch;y++){
                    auto p=reinterpret_cast<const V*>(reinterpret_cast<const BYTE*>(m.pData)+size_t(y)*m.RowPitch);
                    for(UINT x=0;x<cw;x++){
                        sum+=p[x].x; sq+=p[x].y;
                        peak=max(peak,p[x].z);invalid+=unsigned(p[x].w);
                    }
                }
                ctx->Unmap(host.Get(),0);
                const double mean=sum/pixels,dev=sqrt(max(0.,sq/pixels-mean*mean));
                fprintf(file,"%u,%u,%d,%d,%d,%u,%.7f,%.7f,%.7f,%u\n",w,h,hdr,deep,i+1,w*h,mean,dev,peak,invalid);
                if (invalid || peak>(hdr?12.5f:1.f) || dev<.001 || !isfinite(mean) || !isfinite(dev)){
                    ++failures;
                    printf("%dx%d h%d d%d preset %d %.6f %.6f %u\n",w,h,hdr,deep,i+1,dev,peak,invalid);
                }
            }
            fflush(file);
            printf("%ux%u HDR %d done, total failures %u\n",w,h,hdr,failures);fflush(stdout);
        }
        fclose(file);return failures?1:0;
    }catch(const exception& e){fprintf(stderr,"%s\n",e.what());return 3;}
}
