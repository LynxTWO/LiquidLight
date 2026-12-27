#pragma once
#include <compressapi.h>
#include <emmintrin.h>
#include <future>
#pragma comment(lib, "cabinet.lib")

// RCDATA contains independent scalar, color and optional lens packets for
// each look. Predictor = byte above, arithmetic modulo 256. Each packet
// uses the Windows XPRESS Huffman format and has a known decoded size.
struct MaterialBank {
    using View = ComPtr<ID3D11ShaderResourceView>;
    struct Set {
        int id = -1;
        View height, color, caps;
    };

    static vector<BYTE> unpack(unsigned resource, UINT pitch, UINT rows) {
        HMODULE mod = GetModuleHandleW(nullptr);
        auto res = FindResourceW(mod, MAKEINTRESOURCEW(resource), RT_RCDATA);
        DWORD n = res ? SizeofResource(mod, res) : 0;
        void *data = n ? LockResource(LoadResource(mod, res)) : nullptr;
        if (!data || pitch % 16 || !rows)
            throw runtime_error("Missing material field");
        vector<BYTE> out(size_t(pitch) * rows);
        DECOMPRESSOR_HANDLE dc = nullptr;
        if (!CreateDecompressor(COMPRESS_ALGORITHM_XPRESS_HUFF, nullptr, &dc))
            throw runtime_error("Cannot open Windows decompressor");
        SIZE_T bytes = 0;
        BOOL ok = Decompress(dc, data, n, out.data(), out.size(), &bytes);
        CloseDecompressor(dc);
        if (!ok || bytes != out.size())
            throw runtime_error("Invalid material field");
        // Row pitch is a multiple of 16 for every supported format.
        for (size_t i = pitch; i < out.size(); i += 16) {
            auto dst = reinterpret_cast<__m128i *>(out.data() + i);
            auto prev = reinterpret_cast<const __m128i *>(out.data() + i - pitch);
            _mm_storeu_si128(dst, _mm_add_epi8(_mm_loadu_si128(dst), _mm_loadu_si128(prev)));
        }
        return out;
    }

    // Generate a short pyramid before uploading. Filter each channel in
    // field units, independent of display encoding or the HDR white point.
    template <UINT channels>
    static View texture(ID3D11Device *dev, unsigned resource, UINT w, UINT h, UINT slices = 0) {
        const UINT count = max(1u, slices);
        const UINT mips = slices ? 1u : 5u;
        const UINT pitch = w * channels;
        D3D11_TEXTURE2D_DESC desc = {w, h, mips, count,
            channels == 1 ? DXGI_FORMAT_R8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM,
            {1, 0}, D3D11_USAGE_IMMUTABLE, D3D11_BIND_SHADER_RESOURCE, 0, 0};
        vector<vector<BYTE>> levels(mips);
        levels[0] = unpack(resource, pitch, h * count);
        vector<D3D11_SUBRESOURCE_DATA> sub(count * mips);
        for (UINT s = 0; s < count; ++s)
            sub[s] = {levels[0].data() + size_t(s) * pitch * h, pitch, 0};
        for (UINT level = 1; level < mips; ++level) {
            UINT step = w * channels;
            w >>= 1;
            h >>= 1;
            auto &dst = levels[level];
            dst.resize(w * h * channels);
            const BYTE *p = levels[level - 1].data();
            for (UINT y = 0; y < h; ++y) {
                auto top = p + y * 2 * step;
                auto bottom = top + step;
                for (UINT x = 0; x < w; ++x) {
                    for (UINT k = 0; k < channels; ++k) {
                        UINT offset = x * 2 * channels + k;
                        int sum = top[offset] + top[offset + channels] +
                                  bottom[offset] + bottom[offset + channels];
                        dst[(y * w + x) * channels + k] = BYTE((sum + 2) / 4);
                    }
                }
            }
            sub[level] = {dst.data(), w * channels, 0};
        }
        ComPtr<ID3D11Texture2D> tex;
        View view;
        check(dev->CreateTexture2D(&desc, sub.data(), &tex));
        check(dev->CreateShaderResourceView(tex.Get(), nullptr, &view));
        return view;
    }

    static Set load(ID3D11Device *dev, int id) {
        static_assert(size(capSlices) == countLooks);
        Set item;
        item.id = id;
        unsigned key = unsigned(id) + 1;
        const bool ink = sliceForLook[id] >= 0;
        item.height = texture<1>(dev, 1000 + key, 3840, 2160);
        item.color = texture<4>(dev, 2000 + key, ink ? 1024 : 1920, ink ? 576 : 1080);
        if (capSlices[id])
            item.caps = texture<4>(dev, 3000 + key, 256, 256, capSlices[id]);
        return item;
    }

    // Two resident looks cover a dissolve and all monitors. A worker may
    // prepare a third using the thread-safe D3D11 device. Only the render
    // thread ever touches the immediate context.
    Set front, back;
    int pendingId = -1, boundId = -1;
    future<Set> pending;

    void prepare(const ComPtr<ID3D11Device> &dev, int id) {
        if (id == front.id || id == back.id || id == pendingId)
            return;
        if (pending.valid() && pending.wait_for(chrono::milliseconds(0)) != future_status::ready)
            return;
        pending = async(launch::async, [dev, id] { return load(dev.Get(), id); });
        pendingId = id;
    }

    const Set &acquire(ID3D11Device *dev, int id) {
        if (front.id == id)
            return front;
        if (back.id == id) {
            swap(front, back);
        } else {
            Set next;
            if (pendingId == id) {
                pendingId = -1;
                next = pending.get();
            } else {
                next = load(dev, id);
            }
            back = move(front);
            front = move(next);
        }
        return front;
    }

    void bind(ID3D11Device *dev, ID3D11DeviceContext *ctx, int id) {
        if (boundId == id)
            return;
        const Set &s = acquire(dev, id);
        bool ink = sliceForLook[id] >= 0;
        ID3D11ShaderResourceView *pair[] = {s.height.Get(), s.color.Get()};
        ctx->PSSetShaderResources(ink ? 2 : 5, 2, pair);
        ID3D11ShaderResourceView *empty[] = {nullptr, nullptr};
        ctx->PSSetShaderResources(ink ? 5 : 2, 2, empty);
        ctx->CSSetShaderResources(3, 1, ink ? pair + 1 : empty);
        ctx->VSSetShaderResources(6, 1, ink ? empty : pair + 1);
        ctx->PSSetShaderResources(11, 1, s.caps.GetAddressOf());
        boundId = id;
    }
};
