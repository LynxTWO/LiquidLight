#pragma once
// A wide viewport usually sees the center tile plus narrow strips of eight
// neighbors. Keep stable subsequences of the actual free-surface seed list.
// The ordering of coincident glints matters for the HDR blend. There is no
// per-frame readback, sorting, allocation or reduction of the visible count.
struct FlakeEdges {
    struct Range {
        UINT first = 0;
        UINT count = 0;
    };
    static constexpr UINT threshold = 4096;
    Range spans[paintLayers][9]{};
    ComPtr<ID3D11ShaderResourceView> indices;

    static int side(UINT coordinate) {
        return coordinate <= 18400 ? 1 : coordinate >= 65535 - 18400 ? 2 : 0;
    }
    void build(ID3D11Device *device, ID3D11DeviceContext *context, const void *packedSeeds) {
        const auto *seeds = static_cast<const UINT *>(packedSeeds);
        vector<UINT> ordered;
        ordered.reserve(surfaceCount * 2);
        vector<UINT> groups[9];
        for (UINT layer = 0; layer < paintLayers; ++layer) {
            const auto &data = surfaceRanges[layer];
            if (data[1] < threshold)
                continue;
            for (UINT i = data[0]; i < data[0] + data[1]; ++i) {
                const UINT xy = seeds[i * 4];
                const int x = side(xy & 65535), y = side(xy >> 16);
                if (x)
                    groups[x].push_back(i);
                if (y)
                    groups[3 * y].push_back(i);
                if (x && y)
                    groups[x + 3 * y].push_back(i);
            }
            for (int j = 1; j < 9; ++j) {
                auto &list = groups[j];
                spans[layer][j] = {UINT(ordered.size()), UINT(list.size())};
                ordered.insert(ordered.end(), list.begin(), list.end());
                list.clear();
            }
        }
        if (ordered.empty())
            return;
        D3D11_BUFFER_DESC d{};
        d.ByteWidth = UINT(ordered.size() * sizeof(UINT));
        d.Usage = D3D11_USAGE_IMMUTABLE;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA init = {ordered.data(), 0, 0};
        ComPtr<ID3D11Buffer> buffer;
        check(device->CreateBuffer(&d, &init, &buffer));
        D3D11_SHADER_RESOURCE_VIEW_DESC view{};
        view.Format = DXGI_FORMAT_R32_UINT;
        view.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
        view.Buffer.NumElements = UINT(ordered.size());
        check(device->CreateShaderResourceView(buffer.Get(), &view, &indices));
        context->VSSetShaderResources(19, 1, indices.GetAddressOf());
    }

    static int interval(int tile, float center, float radius, float scale) {
        // The camera rectangle already includes the entire travel range.
        // Leave a guard beyond the limiting seed in the quantized table.
        float lo = (center - radius) * scale + .5f - tile;
        float hi = (center + radius) * scale + .5f - tile;
        int which = hi <= .28f ? 1 : lo >= .72f ? 2 : 0;
        if (which && tile % 2 != 0)
            which = 3 - which;
        return which;
    }

    template <class Draw> void submit(const Constants &source, UINT copies, Draw draw) const {
        const int nx = int(source.tiles.z);
        const int layer = int(source.medium.z);
        const auto &area = source.tilesCenter;
        for (int k = 0; k < int(copies); ++k) {
            int tx = int(source.tiles.x) + k % nx, ty = int(source.tiles.y) + k / nx;
            int x = interval(tx, area.x, area.z, .5625f);
            int y = interval(ty, area.y, area.w, 1.f);
            auto c = source;
            c.tiles = {float(tx), float(ty), 1.f, source.tiles.w};
            if (x || y) {
                auto subset = spans[layer][x + 3 * y];
                if (!subset.count)
                    continue;
                c.material.y = float(subset.first);
                c.material.z = float(subset.count);
                c.material.w = -1; // indexed strip of the same free layer
            }
            draw(c, UINT(c.material.z));
        }
    }
};
