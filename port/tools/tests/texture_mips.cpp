// Exercise the SDK header and the renderer's texture layout without a GPU or game data.
#include "../../sdk/d3d/xgraphics.cpp"

extern "C" void PORT_MS_ABI port_vk_memory_placed(const void *, uint32_t) {}
extern "C" int printf(const char *, ...);

// These are page-aligned guest addresses. The test never dereferences them.
static const UINT base = 0x100000;
static const UINT separate = 0x200000;
static const D3DFORMAT bc3 = (D3DFORMAT)(D3DFMT_LIN_DXT4 | D3DFORMAT_TILED_MASK);

static bool check(UINT width, UINT height, UINT levels, UINT flags = 0,
                  UINT offset = 0, UINT mip = XGHEADER_CONTIGUOUS_MIP_OFFSET)
{
    D3DTexture texture;
    UINT base_size;
    XGSetTextureHeaderEx(width, height, levels, 4, bc3, 0, flags, offset, mip, 0, &texture, &base_size, 0);
    const bool contiguous = mip == XGHEADER_CONTIGUOUS_MIP_OFFSET;
    if (contiguous)
        XGOffsetResourceAddress(&texture, pointer_from_address(base));
    else
        XGOffsetBaseTextureAddress(&texture, pointer_from_address(base), pointer_from_address(separate));

    s_port_d3d_texture_source source;
    if (!port_d3d_texture_get_source(&texture, &source) || source.base != pointer_from_address(base + offset))
        return false;
    if (levels == 1)
        return !texture.Format.MipAddress && !source.mip;
    const bool packed = (flags & XGHEADEREX_NONPACKED) == 0;
    if (source.desc.levels <= 1 || source.desc.packed_mips != packed)
        return false;
    if (!contiguous)
        return source.mip == pointer_from_address(separate + mip);

    s_xenos_texture_layout layout;
    if (!xenos_texture_get_layout(&source.desc, &layout))
        return false;
    // A border halves the packed-tail threshold. Ordinary bitmap headers must
    // agree with the independent layout used to convert the stored texels.
    UINT delta = layout.contiguous_mip_offset;
    if (flags & XGHEADEREX_BORDER)
        delta = width <= 8 || height <= 8 ? 0 : base_size;
    const bool tail_at_base = packed && XGGetMipTailBaseLevel(width, height, flags & XGHEADEREX_BORDER) == 0;
    return (delta == 0) == tail_at_base && source.mip == pointer_from_address(base + offset + delta);
}

#define CHECK(...) do { \
    if (!check(__VA_ARGS__)) { \
        printf("Wrong mip placement for " #__VA_ARGS__ "\n"); \
        return 1; \
    } \
} while (0)

int main()
{
    // Last Resort's 256x16 hazard strip has nine levels in a single allocation.
    CHECK(256, 16, 9);
    CHECK(16, 256, 0, 0, 0x3000);
    CHECK(16, 16, 5);
    CHECK(256, 17, 9);
    CHECK(256, 256, 9);
    CHECK(256, 16, 9, XGHEADEREX_NONPACKED);
    CHECK(256, 8, 9, XGHEADEREX_BORDER);
    CHECK(256, 9, 9, XGHEADEREX_BORDER);
    CHECK(256, 16, 1);
    CHECK(256, 16, 9, 0, 0, 0);
    CHECK(256, 16, 9, 0, 0, 0x4000);
    return 0;
}
