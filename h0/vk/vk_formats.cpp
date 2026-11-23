// vk_formats.cpp [T03] -- tabla D3DFORMAT -> Vulkan (§2.3 del DISENO) y conversiones CPU de respaldo.
//   FormatInfo(): formato Vulkan + swizzle + variante sRGB + geometria del bloque D3D de origen. Comprueba con
//     vkGetPhysicalDeviceFormatProperties que el formato se puede muestrear y subir; si no, cae a RGBA8 con conversion CPU.
//   TexConvertLevel(): DXT1/3/5 -> RGBA8 (respaldo sin cache ETC2/ASTC) y A4R4G4B4 -> RGBA8 (si el dispositivo no lo tiene).
//   TexLevelBytes(): bytes de un nivel en el formato VULKAN (para la contabilidad "tamano nativo").
#include "vk_internal.h"
#include <string.h>
#include <unordered_map>

#ifndef D3DFMT_INTZ_VALUE
#define D3DFMT_INTZ_VALUE ((D3DFORMAT)MAKEFOURCC('I', 'N', 'T', 'Z'))
#endif

namespace v9 {
namespace {
VkFormatFeatureFlags Feat(VkFormat f) { VkFormatProperties p; vkGetPhysicalDeviceFormatProperties(g.phys, f, &p); return p.optimalTilingFeatures; }
bool Samplable(VkFormat f) {
    const VkFormatFeatureFlags need = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
    return (Feat(f) & need) == need;
}
constexpr VkComponentSwizzle ID = VK_COMPONENT_SWIZZLE_IDENTITY, ZE = VK_COMPONENT_SWIZZLE_ZERO, ON = VK_COMPONENT_SWIZZLE_ONE,
                             R = VK_COMPONENT_SWIZZLE_R, G = VK_COMPONENT_SWIZZLE_G, B = VK_COMPONENT_SWIZZLE_B, A = VK_COMPONENT_SWIZZLE_A;

FmtInfo Make(VkFormat vk, VkFormat srgb, uint32_t bpb, VkComponentMapping sw = {ID, ID, ID, ID}) {
    FmtInfo f; f.vk = vk; f.vkSrgb = srgb; f.bytesPerBlock = bpb; f.swizzle = sw; f.supported = Samplable(vk) && (srgb == VK_FORMAT_UNDEFINED || Samplable(srgb)); return f;
}
FmtInfo Build(D3DFORMAT d) {
    FmtInfo f;
    switch ((int)d) {
    case D3DFMT_A8R8G8B8: f = Make(VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_B8G8R8A8_SRGB, 4); break;
    case D3DFMT_X8R8G8B8: f = Make(VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_B8G8R8A8_SRGB, 4, {ID, ID, ID, ON}); break;
    case D3DFMT_R5G6B5:   f = Make(VK_FORMAT_R5G6B5_UNORM_PACK16, VK_FORMAT_UNDEFINED, 2); break;
    case D3DFMT_A1R5G5B5: f = Make(VK_FORMAT_A1R5G5B5_UNORM_PACK16, VK_FORMAT_UNDEFINED, 2); break;
    case D3DFMT_X1R5G5B5: f = Make(VK_FORMAT_A1R5G5B5_UNORM_PACK16, VK_FORMAT_UNDEFINED, 2, {ID, ID, ID, ON}); break;
    case D3DFMT_A4R4G4B4:
        f = Make(VK_FORMAT_A4R4G4B4_UNORM_PACK16, VK_FORMAT_UNDEFINED, 2);
        if (!f.supported) { f = Make(VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_SRGB, 2); f.needsCpuConvert = true; }   // expansion CPU (x17); bytesPerBlock = ORIGEN
        break;
    case D3DFMT_A8:       f = Make(VK_FORMAT_R8_UNORM, VK_FORMAT_UNDEFINED, 1, {ZE, ZE, ZE, R}); break;
    case D3DFMT_L8:       f = Make(VK_FORMAT_R8_UNORM, VK_FORMAT_UNDEFINED, 1, {R, R, R, ON}); break;
    case D3DFMT_A8L8:     f = Make(VK_FORMAT_R8G8_UNORM, VK_FORMAT_UNDEFINED, 2, {R, R, R, G}); break;    // bytes D3D: L (bajo), A (alto)
    case D3DFMT_V8U8:     f = Make(VK_FORMAT_R8G8_SNORM, VK_FORMAT_UNDEFINED, 2, {R, G, ON, ON}); break;  // corrige la aproximacion sin signo del GLES
    case D3DFMT_Q8W8V8U8: f = Make(VK_FORMAT_R8G8B8A8_SNORM, VK_FORMAT_UNDEFINED, 4); break;
    // [T12] el motor crea lightmaps secundarios G16R16 (r_bsp_load_obj.cpp:865) y A16B16G16R16: faltaban en la tabla de T03 (TexCreate fallaba y el motor moria en LockRect)
    case D3DFMT_G16R16:        f = Make(VK_FORMAT_R16G16_UNORM, VK_FORMAT_UNDEFINED, 4, {R, G, ON, ON}); break;
    case D3DFMT_A16B16G16R16:  f = Make(VK_FORMAT_R16G16B16A16_UNORM, VK_FORMAT_UNDEFINED, 8); break;
    case D3DFMT_R16F:          f = Make(VK_FORMAT_R16_SFLOAT, VK_FORMAT_UNDEFINED, 2, {R, ON, ON, ON}); break;
    case D3DFMT_G16R16F:       f = Make(VK_FORMAT_R16G16_SFLOAT, VK_FORMAT_UNDEFINED, 4, {R, G, ON, ON}); break;
    case D3DFMT_A16B16G16R16F: f = Make(VK_FORMAT_R16G16B16A16_SFLOAT, VK_FORMAT_UNDEFINED, 8); break;
    case D3DFMT_R32F:          f = Make(VK_FORMAT_R32_SFLOAT, VK_FORMAT_UNDEFINED, 4, {R, ON, ON, ON}); break;
    case D3DFMT_G32R32F:       f = Make(VK_FORMAT_R32G32_SFLOAT, VK_FORMAT_UNDEFINED, 8, {R, G, ON, ON}); break;
    case D3DFMT_A32B32G32R32F: f = Make(VK_FORMAT_R32G32B32A32_SFLOAT, VK_FORMAT_UNDEFINED, 16); break;
    case D3DFMT_DXT1: case D3DFMT_DXT2: case D3DFMT_DXT3: case D3DFMT_DXT4: case D3DFMT_DXT5:
        f = Make(VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_SRGB, (d == D3DFMT_DXT1) ? 8 : 16);   // respaldo RGBA8 (la cache ETC2/ASTC de T04 aun no engancha: ver informe)
        f.blockW = f.blockH = 4; f.compressed = true; f.needsCpuConvert = true; break;
    case D3DFMT_D24S8: case D3DFMT_D24X8: case D3DFMT_D24FS8: case D3DFMT_D24X4S4:
        f.vk = g.depthFmt; f.depth = true; f.stencil = (d != D3DFMT_D24X8); f.supported = g.depthFmt != VK_FORMAT_UNDEFINED; f.bytesPerBlock = 4; break;
    case D3DFMT_D16: case D3DFMT_D16_LOCKABLE: f.vk = VK_FORMAT_D16_UNORM; f.depth = true; f.supported = true; f.bytesPerBlock = 2; break;
    case D3DFMT_D32F_LOCKABLE: f.vk = VK_FORMAT_D32_SFLOAT; f.depth = true; f.supported = true; f.bytesPerBlock = 4; break;
    default:
        if ((int)d == (int)D3DFMT_INTZ_VALUE) { f.vk = g.depthFmt; f.depth = true; f.stencil = true; f.supported = g.depthFmt != VK_FORMAT_UNDEFINED; f.bytesPerBlock = 4; }
        break;
    }
    return f;
}
}  // namespace

FmtInfo FormatInfo(D3DFORMAT d) {
    static VkDevice s_dev = VK_NULL_HANDLE; static std::unordered_map<int, FmtInfo> s_cache;
    if (s_dev != g.dev) { s_cache.clear(); s_dev = g.dev; }
    auto it = s_cache.find((int)d); if (it != s_cache.end()) return it->second;
    FmtInfo f = Build(d); s_cache[(int)d] = f; return f;
}
VkFormat DepthFormatFor(D3DFORMAT f) { return f == D3DFMT_D16 ? VK_FORMAT_D16_UNORM : g.depthFmt; }

// [T03b] Formatos que puede devolver la cache T04 (TexCacheHit.fmt): ASTC_4x4 (si el dispositivo lo muestrea) y RGBA8 sin perdida.
// Devuelve la variante sRGB para la vista MUTABLE_FORMAT. false = no usable en este dispositivo.
bool TexCacheFormat(VkFormat fmt, VkFormat *srgb) {
    if (fmt == VK_FORMAT_R8G8B8A8_UNORM) { *srgb = VK_FORMAT_R8G8B8A8_SRGB; return true; }
    if (fmt == VK_FORMAT_ASTC_4x4_UNORM_BLOCK) { *srgb = VK_FORMAT_ASTC_4x4_SRGB_BLOCK; return g.caps.astc && Samplable(fmt) && Samplable(*srgb); }
    return false;
}
bool TexFormatHasTransferSrc(VkFormat f) { return (Feat(f) & VK_FORMAT_FEATURE_TRANSFER_SRC_BIT) != 0; }
// bytes de un nivel w*h*d en un formato de la cache (ASTC 4x4: bloques de 16 B; RGBA8: 4 B/texel)
uint64_t TexCacheLevelBytes(VkFormat fmt, uint32_t w, uint32_t h, uint32_t d) {
    if (fmt == VK_FORMAT_ASTC_4x4_UNORM_BLOCK) return (uint64_t)((w + 3) / 4) * ((h + 3) / 4) * 16 * d;
    return (uint64_t)w * h * d * 4;
}

// bytes por texel (o bloque) del formato VULKAN usado + bloque de origen => bytes de un nivel w*h*d en Vulkan
uint32_t TexVkBytesPerTexel(const FmtInfo &f) {
    switch (f.vk) {
    case VK_FORMAT_R8_UNORM: return 1;
    case VK_FORMAT_R8G8_UNORM: case VK_FORMAT_R8G8_SNORM: case VK_FORMAT_R16_SFLOAT: case VK_FORMAT_R5G6B5_UNORM_PACK16:
    case VK_FORMAT_A1R5G5B5_UNORM_PACK16: case VK_FORMAT_A4R4G4B4_UNORM_PACK16: case VK_FORMAT_D16_UNORM: return 2;
    case VK_FORMAT_R16G16_UNORM: return 4;
    case VK_FORMAT_R16G16B16A16_UNORM: return 8;
    case VK_FORMAT_R16G16_SFLOAT: case VK_FORMAT_R32_SFLOAT: case VK_FORMAT_D24_UNORM_S8_UINT: case VK_FORMAT_D32_SFLOAT: return 4;   // (D24S8 = 4 B; D32S8 = 8 B: ver abajo)
    case VK_FORMAT_D32_SFLOAT_S8_UINT: case VK_FORMAT_R16G16B16A16_SFLOAT: case VK_FORMAT_R32G32_SFLOAT: return 8;
    case VK_FORMAT_R32G32B32A32_SFLOAT: return 16;
    default: return 4;   // B8G8R8A8, R8G8B8A8 (UNORM/SRGB/SNORM)
    }
}
uint64_t TexLevelBytes(const FmtInfo &f, uint32_t w, uint32_t h, uint32_t d) { return (uint64_t)w * h * d * TexVkBytesPerTexel(f); }

// ---------------------------------------------------------------------------------------------- conversiones CPU
namespace {
inline uint8_t E5(uint32_t v) { return (uint8_t)((v << 3) | (v >> 2)); }
inline uint8_t E6(uint32_t v) { return (uint8_t)((v << 2) | (v >> 4)); }
void ColorBlock(const uint8_t *b, bool allowThree, uint8_t out[16][4]) {
    uint32_t c0 = b[0] | (b[1] << 8), c1 = b[2] | (b[3] << 8); uint8_t p[4][4];
    p[0][0] = E5(c0 >> 11); p[0][1] = E6((c0 >> 5) & 63); p[0][2] = E5(c0 & 31); p[0][3] = 255;
    p[1][0] = E5(c1 >> 11); p[1][1] = E6((c1 >> 5) & 63); p[1][2] = E5(c1 & 31); p[1][3] = 255;
    if (c0 > c1 || !allowThree) { for (int k = 0; k < 3; k++) { p[2][k] = (uint8_t)((2 * p[0][k] + p[1][k]) / 3); p[3][k] = (uint8_t)((p[0][k] + 2 * p[1][k]) / 3); } p[2][3] = p[3][3] = 255; }
    else { for (int k = 0; k < 3; k++) { p[2][k] = (uint8_t)((p[0][k] + p[1][k]) / 2); p[3][k] = 0; } p[2][3] = 255; p[3][3] = 0; }
    uint32_t idx = b[4] | (b[5] << 8) | (b[6] << 16) | ((uint32_t)b[7] << 24);
    for (int i = 0; i < 16; i++) memcpy(out[i], p[(idx >> (2 * i)) & 3], 4);
}
void AlphaBlock5(const uint8_t *b, uint8_t out[16]) {
    uint8_t a[8]; a[0] = b[0]; a[1] = b[1];
    if (a[0] > a[1]) for (int i = 1; i <= 6; i++) a[1 + i] = (uint8_t)(((7 - i) * a[0] + i * a[1]) / 7);
    else { for (int i = 1; i <= 4; i++) a[1 + i] = (uint8_t)(((5 - i) * a[0] + i * a[1]) / 5); a[6] = 0; a[7] = 255; }
    uint64_t bits = 0; for (int i = 0; i < 6; i++) bits |= (uint64_t)b[2 + i] << (8 * i);
    for (int i = 0; i < 16; i++) out[i] = a[(bits >> (3 * i)) & 7];
}
}  // namespace

// Convierte un nivel (todas las rebanadas 3D) del formato D3D a RGBA8 (bytes R,G,B,A). dst = w*h*d*4 B.
void TexConvertLevel(D3DFORMAT fmt, const uint8_t *src, uint32_t srcRowPitch, uint32_t w, uint32_t h, uint32_t d, uint8_t *dst) {
    FmtInfo fi = FormatInfo(fmt);
    uint32_t bw = (w + fi.blockW - 1) / fi.blockW, bh = (h + fi.blockH - 1) / fi.blockH; size_t slice = (size_t)srcRowPitch * bh;
    for (uint32_t z = 0; z < d; z++) {
        const uint8_t *s = src + slice * z; uint8_t *o = dst + (size_t)w * h * 4 * z;
        if (fi.compressed) {
            for (uint32_t by = 0; by < bh; by++) for (uint32_t bx = 0; bx < bw; bx++) {
                const uint8_t *blk = s + (size_t)by * srcRowPitch + (size_t)bx * fi.bytesPerBlock; uint8_t px[16][4];
                if (fmt == D3DFMT_DXT1) ColorBlock(blk, true, px);
                else {
                    ColorBlock(blk + 8, false, px);
                    if (fmt == D3DFMT_DXT2 || fmt == D3DFMT_DXT3) for (int i = 0; i < 16; i++) { uint8_t n = (blk[i >> 1] >> ((i & 1) * 4)) & 15; px[i][3] = (uint8_t)(n * 17); }
                    else { uint8_t al[16]; AlphaBlock5(blk, al); for (int i = 0; i < 16; i++) px[i][3] = al[i]; }
                }
                for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
                    uint32_t x = bx * 4 + i, y = by * 4 + j; if (x >= w || y >= h) continue; memcpy(o + ((size_t)y * w + x) * 4, px[j * 4 + i], 4);
                }
            }
        } else if (fmt == D3DFMT_A4R4G4B4) {
            for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) {
                uint32_t v = s[(size_t)y * srcRowPitch + x * 2] | (s[(size_t)y * srcRowPitch + x * 2 + 1] << 8); uint8_t *q = o + ((size_t)y * w + x) * 4;
                q[0] = (uint8_t)(((v >> 8) & 15) * 17); q[1] = (uint8_t)(((v >> 4) & 15) * 17); q[2] = (uint8_t)((v & 15) * 17); q[3] = (uint8_t)(((v >> 12) & 15) * 17);
            }
        }
    }
}
}  // namespace v9
