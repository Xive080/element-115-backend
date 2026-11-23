// t_buffers.cpp [T02] -- prueba sintetica del patron del motor sobre vk_ring.cpp + vk_buffer.cpp (Mac, MoltenVK, offscreen).
// 300 frames x 1948 locks sobre un IB dinamico de 2 MB: NOOVERWRITE a cursor creciente + DISCARD al dar la vuelta (1 KB por lock).
// Cada lock escribe los 3 indices de un triangulo (+ relleno); cada draw usa los indices recien escritos. Ademas, 3 "DrawIndexedUP" de
// 64 KB por frame desde RING_UPLOAD y un IB estatico. Cada frame se copia a su propio buffer de lectura y se compara EXACTO con la
// imagen esperada calculada en CPU (el VS reconstruye posicion y color a partir del valor del indice y del frame).
// Uso: t_buffers [default|small] [prefijo_png]   (small = V9_UPLOAD_KB=128 y V9_DYN_MAX_MB=4: fuerza stalls)
// Para evitar un pass abierto durante un submit parcial (PassFlush es de T07), el test cierra su rendering antes de cada DISCARD y
// de cada RingAlloc_ y lo reabre despues.
#include "../vk_internal.h"
#include <zlib.h>
#include <string.h>
#include <math.h>
using namespace v9;

// GLSL (glslangValidator -V --target-env vulkan1.3): VS: tile=idx>>2, corner=idx&3; triangulo recto (0,0),(4,0),(0,3.75) en celdas de 4x4 px
// de una imagen 256x128 (64x32 celdas); color = f(tile, frame) por push constant; FS: o = col.
static const uint32_t kVS[] = {
// 1116.6.0
	0x07230203,0x00010600,0x0008000b,0x00000085,0x00000000,0x00020011,0x00000001,0x0006000b,
	0x00000001,0x4c534c47,0x6474732e,0x3035342e,0x00000000,0x0003000e,0x00000000,0x00000001,
	0x0009000f,0x00000000,0x00000004,0x6e69616d,0x00000000,0x0000000b,0x00000044,0x0000005d,
	0x0000007a,0x00030003,0x00000002,0x000001c2,0x00040005,0x00000004,0x6e69616d,0x00000000,
	0x00030005,0x00000008,0x00000076,0x00060005,0x0000000b,0x565f6c67,0x65747265,0x646e4978,
	0x00007865,0x00040005,0x0000000e,0x656c6974,0x00000000,0x00040005,0x00000012,0x6e726f63,
	0x00007265,0x00030005,0x00000018,0x00007874,0x00030005,0x0000001d,0x00007974,0x00030005,
	0x00000024,0x0066666f,0x00030005,0x00000038,0x00000070,0x00060005,0x00000042,0x505f6c67,
	0x65567265,0x78657472,0x00000000,0x00060006,0x00000042,0x00000000,0x505f6c67,0x7469736f,
	0x006e6f69,0x00070006,0x00000042,0x00000001,0x505f6c67,0x746e696f,0x657a6953,0x00000000,
	0x00070006,0x00000042,0x00000002,0x435f6c67,0x4470696c,0x61747369,0x0065636e,0x00070006,
	0x00000042,0x00000003,0x435f6c67,0x446c6c75,0x61747369,0x0065636e,0x00030005,0x00000044,
	0x00000000,0x00030005,0x00000057,0x00000072,0x00030005,0x0000005b,0x00000050,0x00050006,
	0x0000005b,0x00000000,0x6d617266,0x00000065,0x00030005,0x0000005d,0x00006370,0x00030005,
	0x00000066,0x00000067,0x00030005,0x00000070,0x00000062,0x00030005,0x0000007a,0x006c6f63,
	0x00040047,0x0000000b,0x0000000b,0x0000002a,0x00030047,0x00000042,0x00000002,0x00050048,
	0x00000042,0x00000000,0x0000000b,0x00000000,0x00050048,0x00000042,0x00000001,0x0000000b,
	0x00000001,0x00050048,0x00000042,0x00000002,0x0000000b,0x00000003,0x00050048,0x00000042,
	0x00000003,0x0000000b,0x00000004,0x00030047,0x0000005b,0x00000002,0x00050048,0x0000005b,
	0x00000000,0x00000023,0x00000000,0x00030047,0x0000007a,0x0000000e,0x00040047,0x0000007a,
	0x0000001e,0x00000000,0x00020013,0x00000002,0x00030021,0x00000003,0x00000002,0x00040015,
	0x00000006,0x00000020,0x00000000,0x00040020,0x00000007,0x00000007,0x00000006,0x00040015,
	0x00000009,0x00000020,0x00000001,0x00040020,0x0000000a,0x00000001,0x00000009,0x0004003b,
	0x0000000a,0x0000000b,0x00000001,0x0004002b,0x00000009,0x00000010,0x00000002,0x0004002b,
	0x00000006,0x00000014,0x00000003,0x00030016,0x00000016,0x00000020,0x00040020,0x00000017,
	0x00000007,0x00000016,0x0004002b,0x00000006,0x0000001a,0x0000003f,0x0004002b,0x00000009,
	0x0000001f,0x00000006,0x00040017,0x00000022,0x00000016,0x00000002,0x00040020,0x00000023,
	0x00000007,0x00000022,0x0004002b,0x00000006,0x00000026,0x00000000,0x00020014,0x00000027,
	0x0004002b,0x00000016,0x0000002c,0x00000000,0x0005002c,0x00000022,0x0000002d,0x0000002c,
	0x0000002c,0x0004002b,0x00000006,0x00000030,0x00000001,0x0004002b,0x00000016,0x00000032,
	0x40800000,0x0005002c,0x00000022,0x00000033,0x00000032,0x0000002c,0x0004002b,0x00000016,
	0x00000034,0x40700000,0x0005002c,0x00000022,0x00000035,0x0000002c,0x00000034,0x00040017,
	0x00000040,0x00000016,0x00000004,0x0004001c,0x00000041,0x00000016,0x00000030,0x0006001e,
	0x00000042,0x00000040,0x00000016,0x00000041,0x00000041,0x00040020,0x00000043,0x00000003,
	0x00000042,0x0004003b,0x00000043,0x00000044,0x00000003,0x0004002b,0x00000009,0x00000045,
	0x00000000,0x0004002b,0x00000016,0x00000048,0x43800000,0x0004002b,0x00000016,0x0000004a,
	0x40000000,0x0004002b,0x00000016,0x0000004c,0x3f800000,0x0004002b,0x00000016,0x00000050,
	0x43000000,0x00040020,0x00000055,0x00000003,0x00000040,0x0004002b,0x00000006,0x00000059,
	0x00000025,0x0003001e,0x0000005b,0x00000006,0x00040020,0x0000005c,0x00000009,0x0000005b,
	0x0004003b,0x0000005c,0x0000005d,0x00000009,0x00040020,0x0000005e,0x00000009,0x00000006,
	0x0004002b,0x00000006,0x00000061,0x0000000b,0x0004002b,0x00000006,0x00000064,0x000000ff,
	0x0004002b,0x00000006,0x00000068,0x0000005b,0x0004002b,0x00000006,0x0000006c,0x00000005,
	0x0004002b,0x00000006,0x00000072,0x0000000d,0x0004002b,0x00000006,0x00000076,0x0000001d,
	0x0004003b,0x00000055,0x0000007a,0x00000003,0x0004002b,0x00000016,0x00000081,0x437f0000,
	0x00050036,0x00000002,0x00000004,0x00000000,0x00000003,0x000200f8,0x00000005,0x0004003b,
	0x00000007,0x00000008,0x00000007,0x0004003b,0x00000007,0x0000000e,0x00000007,0x0004003b,
	0x00000007,0x00000012,0x00000007,0x0004003b,0x00000017,0x00000018,0x00000007,0x0004003b,
	0x00000017,0x0000001d,0x00000007,0x0004003b,0x00000023,0x00000024,0x00000007,0x0004003b,
	0x00000023,0x00000029,0x00000007,0x0004003b,0x00000023,0x00000038,0x00000007,0x0004003b,
	0x00000007,0x00000057,0x00000007,0x0004003b,0x00000007,0x00000066,0x00000007,0x0004003b,
	0x00000007,0x00000070,0x00000007,0x0004003d,0x00000009,0x0000000c,0x0000000b,0x0004007c,
	0x00000006,0x0000000d,0x0000000c,0x0003003e,0x00000008,0x0000000d,0x0004003d,0x00000006,
	0x0000000f,0x00000008,0x000500c2,0x00000006,0x00000011,0x0000000f,0x00000010,0x0003003e,
	0x0000000e,0x00000011,0x0004003d,0x00000006,0x00000013,0x00000008,0x000500c7,0x00000006,
	0x00000015,0x00000013,0x00000014,0x0003003e,0x00000012,0x00000015,0x0004003d,0x00000006,
	0x00000019,0x0000000e,0x000500c7,0x00000006,0x0000001b,0x00000019,0x0000001a,0x00040070,
	0x00000016,0x0000001c,0x0000001b,0x0003003e,0x00000018,0x0000001c,0x0004003d,0x00000006,
	0x0000001e,0x0000000e,0x000500c2,0x00000006,0x00000020,0x0000001e,0x0000001f,0x00040070,
	0x00000016,0x00000021,0x00000020,0x0003003e,0x0000001d,0x00000021,0x0004003d,0x00000006,
	0x00000025,0x00000012,0x000500aa,0x00000027,0x00000028,0x00000025,0x00000026,0x000300f7,
	0x0000002b,0x00000000,0x000400fa,0x00000028,0x0000002a,0x0000002e,0x000200f8,0x0000002a,
	0x0003003e,0x00000029,0x0000002d,0x000200f9,0x0000002b,0x000200f8,0x0000002e,0x0004003d,
	0x00000006,0x0000002f,0x00000012,0x000500aa,0x00000027,0x00000031,0x0000002f,0x00000030,
	0x000600a9,0x00000022,0x00000036,0x00000031,0x00000033,0x00000035,0x0003003e,0x00000029,
	0x00000036,0x000200f9,0x0000002b,0x000200f8,0x0000002b,0x0004003d,0x00000022,0x00000037,
	0x00000029,0x0003003e,0x00000024,0x00000037,0x0004003d,0x00000016,0x00000039,0x00000018,
	0x00050085,0x00000016,0x0000003a,0x00000039,0x00000032,0x0004003d,0x00000016,0x0000003b,
	0x0000001d,0x00050085,0x00000016,0x0000003c,0x0000003b,0x00000032,0x00050050,0x00000022,
	0x0000003d,0x0000003a,0x0000003c,0x0004003d,0x00000022,0x0000003e,0x00000024,0x00050081,
	0x00000022,0x0000003f,0x0000003d,0x0000003e,0x0003003e,0x00000038,0x0000003f,0x00050041,
	0x00000017,0x00000046,0x00000038,0x00000026,0x0004003d,0x00000016,0x00000047,0x00000046,
	0x00050088,0x00000016,0x00000049,0x00000047,0x00000048,0x00050085,0x00000016,0x0000004b,
	0x00000049,0x0000004a,0x00050083,0x00000016,0x0000004d,0x0000004b,0x0000004c,0x00050041,
	0x00000017,0x0000004e,0x00000038,0x00000030,0x0004003d,0x00000016,0x0000004f,0x0000004e,
	0x00050088,0x00000016,0x00000051,0x0000004f,0x00000050,0x00050085,0x00000016,0x00000052,
	0x00000051,0x0000004a,0x00050083,0x00000016,0x00000053,0x00000052,0x0000004c,0x00070050,
	0x00000040,0x00000054,0x0000004d,0x00000053,0x0000002c,0x0000004c,0x00050041,0x00000055,
	0x00000056,0x00000044,0x00000045,0x0003003e,0x00000056,0x00000054,0x0004003d,0x00000006,
	0x00000058,0x0000000e,0x00050084,0x00000006,0x0000005a,0x00000058,0x00000059,0x00050041,
	0x0000005e,0x0000005f,0x0000005d,0x00000045,0x0004003d,0x00000006,0x00000060,0x0000005f,
	0x00050084,0x00000006,0x00000062,0x00000060,0x00000061,0x00050080,0x00000006,0x00000063,
	0x0000005a,0x00000062,0x000500c7,0x00000006,0x00000065,0x00000063,0x00000064,0x0003003e,
	0x00000057,0x00000065,0x0004003d,0x00000006,0x00000067,0x0000000e,0x00050084,0x00000006,
	0x00000069,0x00000067,0x00000068,0x00050041,0x0000005e,0x0000006a,0x0000005d,0x00000045,
	0x0004003d,0x00000006,0x0000006b,0x0000006a,0x00050084,0x00000006,0x0000006d,0x0000006b,
	0x0000006c,0x00050080,0x00000006,0x0000006e,0x00000069,0x0000006d,0x000500c7,0x00000006,
	0x0000006f,0x0000006e,0x00000064,0x0003003e,0x00000066,0x0000006f,0x0004003d,0x00000006,
	0x00000071,0x0000000e,0x00050084,0x00000006,0x00000073,0x00000071,0x00000072,0x00050041,
	0x0000005e,0x00000074,0x0000005d,0x00000045,0x0004003d,0x00000006,0x00000075,0x00000074,
	0x00050084,0x00000006,0x00000077,0x00000075,0x00000076,0x00050080,0x00000006,0x00000078,
	0x00000073,0x00000077,0x000500c7,0x00000006,0x00000079,0x00000078,0x00000064,0x0003003e,
	0x00000070,0x00000079,0x0004003d,0x00000006,0x0000007b,0x00000057,0x00040070,0x00000016,
	0x0000007c,0x0000007b,0x0004003d,0x00000006,0x0000007d,0x00000066,0x00040070,0x00000016,
	0x0000007e,0x0000007d,0x0004003d,0x00000006,0x0000007f,0x00000070,0x00040070,0x00000016,
	0x00000080,0x0000007f,0x00070050,0x00000040,0x00000082,0x0000007c,0x0000007e,0x00000080,
	0x00000081,0x00070050,0x00000040,0x00000083,0x00000081,0x00000081,0x00000081,0x00000081,
	0x00050088,0x00000040,0x00000084,0x00000082,0x00000083,0x0003003e,0x0000007a,0x00000084,
	0x000100fd,0x00010038
};
static const uint32_t kFS[] = {
// 1116.6.0
	0x07230203,0x00010600,0x0008000b,0x0000000d,0x00000000,0x00020011,0x00000001,0x0006000b,
	0x00000001,0x4c534c47,0x6474732e,0x3035342e,0x00000000,0x0003000e,0x00000000,0x00000001,
	0x0007000f,0x00000004,0x00000004,0x6e69616d,0x00000000,0x00000009,0x0000000b,0x00030010,
	0x00000004,0x00000007,0x00030003,0x00000002,0x000001c2,0x00040005,0x00000004,0x6e69616d,
	0x00000000,0x00030005,0x00000009,0x0000006f,0x00030005,0x0000000b,0x006c6f63,0x00040047,
	0x00000009,0x0000001e,0x00000000,0x00030047,0x0000000b,0x0000000e,0x00040047,0x0000000b,
	0x0000001e,0x00000000,0x00020013,0x00000002,0x00030021,0x00000003,0x00000002,0x00030016,
	0x00000006,0x00000020,0x00040017,0x00000007,0x00000006,0x00000004,0x00040020,0x00000008,
	0x00000003,0x00000007,0x0004003b,0x00000008,0x00000009,0x00000003,0x00040020,0x0000000a,
	0x00000001,0x00000007,0x0004003b,0x0000000a,0x0000000b,0x00000001,0x00050036,0x00000002,
	0x00000004,0x00000000,0x00000003,0x000200f8,0x00000005,0x0004003d,0x00000007,0x0000000c,
	0x0000000b,0x0003003e,0x00000009,0x0000000c,0x000100fd,0x00010038
};

static uint32_t crc(const uint8_t *p, size_t n, uint32_t c = 0) { return (uint32_t)crc32(c, p, (uInt)n); }
static void put32(std::vector<uint8_t> &o, uint32_t v) { for (int i = 3; i >= 0; i--) o.push_back((v >> (8 * i)) & 255); }
static void chunk(std::vector<uint8_t> &o, const char *t, const std::vector<uint8_t> &d) {
    put32(o, (uint32_t)d.size()); std::vector<uint8_t> td(t, t + 4); td.insert(td.end(), d.begin(), d.end());
    o.insert(o.end(), td.begin(), td.end()); put32(o, crc(td.data(), td.size()));
}
static bool WritePNG(const char *path, const uint8_t *rgba, int w, int h) {
    std::vector<uint8_t> raw; raw.reserve((size_t)(w * 4 + 1) * h);
    for (int y = 0; y < h; y++) { raw.push_back(0); raw.insert(raw.end(), rgba + (size_t)y * w * 4, rgba + (size_t)(y + 1) * w * 4); }
    uLongf cl = compressBound((uLong)raw.size()); std::vector<uint8_t> comp(cl);
    if (compress2(comp.data(), &cl, raw.data(), (uLong)raw.size(), 6) != Z_OK) return false; comp.resize(cl);
    std::vector<uint8_t> o = {0x89, 'P', 'N', 'G', 13, 10, 26, 10}, ih; put32(ih, w); put32(ih, h); ih.insert(ih.end(), {8, 6, 0, 0, 0});
    chunk(o, "IHDR", ih); chunk(o, "IDAT", comp); chunk(o, "IEND", {});
    FILE *f = fopen(path, "wb"); if (!f) return false; fwrite(o.data(), 1, o.size(), f); fclose(f); return true;
}

enum { W = 256, H = 128, FR = 300, LOCKS = 1948, CH = 1024, IBLEN = 2 << 20, NUP = 3, UPBYTES = 65536, STATIC_TILE = 2047 };
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, "FALLO: "); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); fails++; } } while (0)

static void Color(uint32_t tile, uint32_t f, uint8_t *o) { o[0] = (tile * 37u + f * 11u) & 255; o[1] = (tile * 91u + f * 5u) & 255; o[2] = (tile * 13u + f * 29u) & 255; o[3] = 255; }
static bool Inside(int x, int y) { return (y + 0.5) < 3.75 * (1.0 - (x + 0.5) / 4.0); }
static int UpTile(int f, int j) { return 1948 + (f * NUP + j) % 99; }
static void Expected(int f, std::vector<uint8_t> &img) {
    img.assign((size_t)W * H * 4, 0);
    for (size_t i = 0; i < (size_t)W * H; i++) { img[i * 4] = (uint8_t)((f * 3 + 10) & 255); img[i * 4 + 1] = (uint8_t)((f * 7) & 255); img[i * 4 + 2] = (uint8_t)((f * 13 + 100) & 255); img[i * 4 + 3] = 255; }
    std::vector<int> tiles; for (int k = 0; k < LOCKS; k++) tiles.push_back(k); for (int j = 0; j < NUP; j++) tiles.push_back(UpTile(f, j)); tiles.push_back(STATIC_TILE);
    for (int t : tiles) {
        uint8_t c[4]; Color(t, f, c); int tx = t & 63, ty = t >> 6;
        for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) if (Inside(x, y)) memcpy(&img[((size_t)(ty * 4 + y) * W + tx * 4 + x) * 4], c, 4);
    }
}

static void ImgBarrier(VkCommandBuffer c, VkImage img, VkImageLayout from, VkImageLayout to) {
    VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2}; b.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; b.srcAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
    b.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; b.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT; b.oldLayout = from; b.newLayout = to;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; b.image = img; b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; d.imageMemoryBarrierCount = 1; d.pImageMemoryBarriers = &b; vkCmdPipelineBarrier2(c, &d);
}
static void MemBarrier(VkCommandBuffer c) {
    VkMemoryBarrier2 m{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2}; m.srcStageMask = m.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; m.srcAccessMask = m.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
    VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; d.memoryBarrierCount = 1; d.pMemoryBarriers = &m; vkCmdPipelineBarrier2(c, &d);
}

static VkPipelineLayout s_pl; static VkPipeline s_pipe; static VkImage s_img; static VkImageView s_view;
static void BuildPipeline() {
    VkPushConstantRange pr{VK_SHADER_STAGE_VERTEX_BIT, 0, 4}; VkPipelineLayoutCreateInfo li{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO}; li.pushConstantRangeCount = 1; li.pPushConstantRanges = &pr;
    V9_CHECK(vkCreatePipelineLayout(g.dev, &li, nullptr, &s_pl));
    VkShaderModule m[2]; const uint32_t *code[2] = {kVS, kFS}; size_t sz[2] = {sizeof(kVS), sizeof(kFS)};
    for (int i = 0; i < 2; i++) { VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO}; ci.codeSize = sz[i]; ci.pCode = code[i]; V9_CHECK(vkCreateShaderModule(g.dev, &ci, nullptr, &m[i])); }
    VkPipelineShaderStageCreateInfo st[2]{}; st[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, m[0], "main"}; st[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, m[1], "main"};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO}; ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkViewport vp{0, 0, (float)W, (float)H, 0, 1}; VkRect2D sc{{0, 0}, {W, H}};
    VkPipelineViewportStateCreateInfo vs{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO}; vs.viewportCount = 1; vs.pViewports = &vp; vs.scissorCount = 1; vs.pScissors = &sc;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO}; rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE; rs.lineWidth = 1.f;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO}; ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState cba{}; cba.colorWriteMask = 0xF; VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO}; cb.attachmentCount = 1; cb.pAttachments = &cba;
    VkFormat cf = VK_FORMAT_R8G8B8A8_UNORM; VkPipelineRenderingCreateInfo ri{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO}; ri.colorAttachmentCount = 1; ri.pColorAttachmentFormats = &cf;
    VkGraphicsPipelineCreateInfo gi{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &ri}; gi.stageCount = 2; gi.pStages = st; gi.pVertexInputState = &vi; gi.pInputAssemblyState = &ia; gi.pViewportState = &vs;
    gi.pRasterizationState = &rs; gi.pMultisampleState = &ms; gi.pColorBlendState = &cb; gi.layout = s_pl;
    V9_CHECK(vkCreateGraphicsPipelines(g.dev, VK_NULL_HANDLE, 1, &gi, nullptr, &s_pipe));
    vkDestroyShaderModule(g.dev, m[0], nullptr); vkDestroyShaderModule(g.dev, m[1], nullptr);
}

int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "default"; const char *pre = argc > 2 ? argv[2] : "t_buffers"; bool small = !strcmp(mode, "small");
    if (small) { setenv("V9_UPLOAD_KB", "128", 1); setenv("V9_DYN_MAX_MB", "4", 1); }
    g9::InitDesc d; d.w = W; d.h = H; d.wsi = g9::WSI_NONE;
    if (!g9::InitEx(d)) { fprintf(stderr, "FALLO: InitEx\n"); return 2; }
    printf("[t_buffers] modo=%s Info: %s F=%d validacion=%s\n", mode, g9::Info(), FrameCount(), g.validation ? "ACTIVA" : "desactivada");
    BuildPipeline();
    VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; ici.imageType = VK_IMAGE_TYPE_2D; ici.format = VK_FORMAT_R8G8B8A8_UNORM; ici.extent = {W, H, 1}; ici.mipLevels = 1; ici.arrayLayers = 1; ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL; ici.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT; ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VmaAllocationCreateInfo aci{}; aci.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE; VmaAllocation ia; V9_CHECK(vmaCreateImage(g.vma, &ici, &aci, &s_img, &ia, nullptr));
    VkImageViewCreateInfo vc{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vc.image = s_img; vc.viewType = VK_IMAGE_VIEW_TYPE_2D; vc.format = ici.format; vc.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}; V9_CHECK(vkCreateImageView(g.dev, &vc, nullptr, &s_view));
    VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bci.size = (VkDeviceSize)FR * W * H * 4; bci.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VmaAllocationCreateInfo bai{}; bai.usage = VMA_MEMORY_USAGE_AUTO; bai.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
    VkBuffer rb; VmaAllocation ra; VmaAllocationInfo rinfo; V9_CHECK(vmaCreateBuffer(g.vma, &bci, &bai, &rb, &ra, &rinfo));

    // ---------------- pruebas unitarias de semantica
    g9::Stats &S = v9b::S();
    {   // estatico: READONLY, relock con copia, contadores
        std::vector<uint8_t> pat(4096); for (size_t i = 0; i < pat.size(); i++) pat[i] = (uint8_t)(i * 7 + 3);
        g9::Buf *sb = g9::BufCreate(false, 4096, 0, pat.data(), D3DFMT_UNKNOWN); CHECK(sb && !sb->dynamic, "BufCreate estatico");
        uint32_t ro0 = S.readonly_locks; void *p = g9::BufLock(sb, 0, 0, D3DLOCK_READONLY); CHECK(p && !memcmp(p, pat.data(), 4096), "estatico: contenido inicial"); g9::BufUnlock(sb);
        CHECK(S.readonly_locks == ro0 + 1, "readonly_locks");
        p = g9::BufLock(sb, 100, 8, 0); CHECK(p != nullptr, "lock estatico"); memset(p, 0xEE, 8); g9::BufUnlock(sb);
        // [T02b] estatico NO usado: el relock escribe en sitio (sin renombrar, sin contar)
        uint32_t rl0 = S.static_relock_inflight; VkBuffer sb0 = sb->buffer; p = g9::BufLock(sb, 0, 0, 0);
        CHECK(S.static_relock_inflight == rl0 && sb->buffer == sb0, "T02b: estatico no usado NO se renombra"); g9::BufUnlock(sb);
        // en vuelo (marcado, submit aun no enviado): se renombra y cuenta
        v9::BufMarkUsed(sb); p = g9::BufLock(sb, 0, 0, 0); CHECK(S.static_relock_inflight == rl0 + 1 && sb->buffer != sb0, "T02b: estatico en vuelo SI se renombra (static_relock_inflight)");
        CHECK(p && ((uint8_t *)p)[100] == 0xEE && ((uint8_t *)p)[99] == pat[99] && ((uint8_t *)p)[4095] == pat[4095], "relock estatico conserva el contenido"); g9::BufUnlock(sb);
        // tras el renombrado el respaldo nuevo NO esta marcado: otro relock sin marcar escribe en sitio aunque el submit anterior siga sin terminar
        {   uint32_t c1 = S.static_relock_inflight; VkBuffer cur1 = sb->buffer; p = g9::BufLock(sb, 0, 0, 0);
            CHECK(S.static_relock_inflight == c1 && sb->buffer == cur1, "T02b: tras renombrar, el respaldo nuevo no esta marcado (no se renombra otra vez)"); g9::BufUnlock(sb); }
        {   // MARCADO + submit terminado con el timeline real: ya no esta en vuelo -> en sitio (distingue de "no marcado")
            VkBuffer cur = sb->buffer; uint32_t c0 = S.static_relock_inflight;
            v9::BufMarkUsed(sb); PassFlush(); uint64_t v = FrameSubmitPartial(); WaitTimeline(v);
            p = g9::BufLock(sb, 0, 0, 0); CHECK(S.static_relock_inflight == c0 && sb->buffer == cur, "T02b: estatico MARCADO con submit terminado NO se renombra"); g9::BufUnlock(sb);
            // marcado y submit aun sin enviar: en vuelo (timeline real, sin ganchos)
            v9::BufMarkUsed(sb); p = g9::BufLock(sb, 0, 0, 0); CHECK(S.static_relock_inflight == c0 + 1 && sb->buffer != cur, "T02b: estatico marcado con submit pendiente SI se renombra"); g9::BufUnlock(sb);
        }
        {   // hueco de seguridad: buffer creado CON datos iniciales, marcado, y su PRIMER Lock sin flags (sin Unlock previo) -> renombra
            g9::Buf *cb = g9::BufCreate(false, 256, 0, pat.data(), D3DFMT_UNKNOWN); VkBuffer cb0 = cb->buffer; uint32_t c0 = S.static_relock_inflight;
            v9::BufMarkUsed(cb); p = g9::BufLock(cb, 0, 0, 0);
            CHECK(S.static_relock_inflight == c0 + 1 && cb->buffer != cb0 && p && !memcmp(p, pat.data(), 256), "T02b: estatico con datos, marcado, primer Lock sin flags SI renombra (y copia)"); g9::BufUnlock(cb); g9::Release(cb);
        }
        CHECK(g9::BufLock(sb, 5000, 4, 0) == nullptr, "lock fuera de rango debe fallar");
        g9::Release(sb);
        // dinamico: sin flags tras Unlock => renombrado con copia (sync_locks)
        g9::Buf *db = g9::BufCreate(false, 65536, D3DUSAGE_DYNAMIC, nullptr, D3DFMT_UNKNOWN); CHECK(db && db->dynamic, "BufCreate dinamico");
        VkBuffer b0 = db->buffer; p = g9::BufLock(db, 0, 0, 0); CHECK(db->buffer == b0, "primer lock sin flags no renombra"); memset(p, 0x5A, 65536); g9::BufUnlock(db);
        uint32_t sy0 = S.sync_locks; p = g9::BufLock(db, 0, 16, 0); CHECK(S.sync_locks == sy0 && db->buffer == b0, "T02b: dinamico no usado, lock sin flags NO renombra"); g9::BufUnlock(db);
        v9::BufMarkUsed(db); p = g9::BufLock(db, 0, 16, 0); CHECK(S.sync_locks == sy0 + 1 && db->buffer != b0, "T02b: dinamico en vuelo, lock sin flags SI renombra"); CHECK(((uint8_t *)p)[65535] == 0x5A && ((uint8_t *)p)[0] == 0x5A, "renombrado copia el contenido"); g9::BufUnlock(db);
        {   VkBuffer b1 = db->buffer; uint32_t sy1 = S.sync_locks; p = g9::BufLock(db, 0, 16, 0);
            CHECK(S.sync_locks == sy1 && db->buffer == b1, "T02b: tras renombrar, el bloque nuevo no esta marcado (no se renombra otra vez)"); g9::BufUnlock(db);
            // marcado + submit terminado (timeline real) -> en sitio
            v9::BufMarkUsed(db); PassFlush(); WaitTimeline(FrameSubmitPartial()); p = g9::BufLock(db, 0, 16, 0);
            CHECK(S.sync_locks == sy1 && db->buffer == b1, "T02b: dinamico MARCADO con submit terminado NO se renombra"); g9::BufUnlock(db); }
        {   // primer Lock sin flags de un dinamico creado con datos, marcado: renombra
            std::vector<uint8_t> z(512, 0x33); g9::Buf *dd = g9::BufCreate(false, 512, D3DUSAGE_DYNAMIC, z.data(), D3DFMT_UNKNOWN); VkBuffer d0 = dd->buffer; uint32_t sy2 = S.sync_locks;
            v9::BufMarkUsed(dd); p = g9::BufLock(dd, 0, 0, 0); CHECK(S.sync_locks == sy2 + 1 && dd->buffer != d0 && ((uint8_t *)p)[511] == 0x33, "T02b: dinamico con datos, marcado, primer Lock sin flags SI renombra"); g9::BufUnlock(dd); g9::Release(dd);
        }
        g9::Release(db);
        {   // [T02b / M2] el bloque retirado por DISCARD contiene draws ya grabados cuyo submit AUN NO se ha enviado: no puede volver al pool hasta
            // que termine el submit que lo contiene (LastSubmitValue()+1). Con todo terminado (Done == Last) y SIN enviar nada, N DISCARD seguidos
            // deben dar N+1 VkBuffer distintos. Un retiro con done <= LastSubmitValue() (o 0) repite handle.
            g9::Buf *mb = g9::BufCreate(false, 65536, D3DUSAGE_DYNAMIC, nullptr, D3DFMT_UNKNOWN); std::vector<VkBuffer> seen{mb->buffer};
            PassFlush(); WaitTimeline(FrameSubmitPartial());
            bool dup = false; for (int i = 0; i < 6; i++) { v9::BufMarkUsed(mb); g9::BufLock(mb, 0, 16, D3DLOCK_DISCARD); g9::BufUnlock(mb); for (VkBuffer o : seen) if (o == mb->buffer) dup = true; seen.push_back(mb->buffer); }
            CHECK(!dup, "T02b/M2: un bloque retirado se reutilizo antes de que termine el submit que lo contiene");
            // control positivo: tras enviar y esperar ese submit, el pool SI reutiliza bloques
            PassFlush(); WaitTimeline(FrameSubmitPartial());
            bool reused = false; for (int i = 0; i < 3; i++) { g9::BufLock(mb, 0, 16, D3DLOCK_DISCARD); g9::BufUnlock(mb); for (size_t k = 0; k + 1 < seen.size(); k++) if (seen[k] == mb->buffer) reused = true; }
            CHECK(reused, "T02b: con el submit terminado el pool debia reutilizar un bloque"); g9::Release(mb);
            printf("[t_buffers] T02b: no usado no se renombra / en vuelo si / marcado+terminado no / M2 sin submit: bloques distintos=%s\n", dup ? "NO" : "si");
        }
        // anillos: alineacion, tope
        RingAlloc a1, a2; CHECK(RingAlloc_(RING_UBO, 4608, 256, &a1) && RingAlloc_(RING_UBO, 4096, 256, &a2), "RING_UBO alloc");
        CHECK(a1.offset % 256 == 0 && a2.offset % 256 == 0 && a2.offset >= a1.offset + 4608 && a1.ptr && a2.ptr == a1.ptr + (a2.offset - a1.offset), "RING_UBO alineacion/solape");
        RingAlloc big; CHECK(!RingAlloc_(RING_UPLOAD, 0x7FFFFFFFu, 16, &big), "RingAlloc_ > sector debe devolver false");
        RingAlloc dy; CHECK(RingAlloc_(RING_DYN, 1000, 16, &dy) && dy.offset % 16 == 0, "RING_DYN perezoso");
        printf("[t_buffers] pruebas unitarias de semantica hechas (fallos acumulados=%d)\n", fails);
    }

    // ---------------- patron del motor
    std::vector<uint8_t> si(64, 0); { uint16_t *q = (uint16_t *)si.data(); q[0] = STATIC_TILE * 4; q[1] = STATIC_TILE * 4 + 1; q[2] = STATIC_TILE * 4 + 2; }
    g9::Buf *sib = g9::BufCreate(true, 64, 0, si.data(), D3DFMT_INDEX16);
    g9::Buf *ib = g9::BufCreate(true, IBLEN, D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, nullptr, D3DFMT_INDEX16); CHECK(ib && sib, "BufCreate IB");
    uint32_t cursor = 0; bool open = false; VkCommandBuffer cmd = nullptr; uint32_t frame = 0;
    auto begin = [&] {
        cmd = FrameCmd(); VkRenderingAttachmentInfo ca{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO}; ca.imageView = s_view; ca.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; ca.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD; ca.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO}; ri.renderArea = {{0, 0}, {W, H}}; ri.layerCount = 1; ri.colorAttachmentCount = 1; ri.pColorAttachments = &ca;
        vkCmdBeginRendering(cmd, &ri); vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, s_pipe); vkCmdPushConstants(cmd, s_pl, VK_SHADER_STAGE_VERTEX_BIT, 0, 4, &frame); open = true;
    };
    auto end = [&] { if (open) { vkCmdEndRendering(cmd); MemBarrier(cmd); open = false; } };
    auto draw = [&](VkBuffer b, VkDeviceSize off) { if (b == ib->buffer) v9::BufMarkUsed(ib); else if (b == sib->buffer) v9::BufMarkUsed(sib); vkCmdBindIndexBuffer(cmd, b, off, VK_INDEX_TYPE_UINT16); vkCmdDrawIndexed(cmd, 3, 1, 0, 0, 0); };

    uint64_t peakPool = 0, totalStalls = 0, totalDiscards = 0, totalWritten = 0, totalUpload = 0; uint32_t maxDisc = 0, framesStatBad = 0; bool everDiscard = false;
    for (frame = 0; frame < (uint32_t)FR; frame++) {
        cmd = FrameCmd(); const g9::Stats st0 = S; uint32_t fDisc = 0; uint64_t fWritten = 0;
        ImgBarrier(cmd, s_img, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkClearColorValue cv; cv.float32[0] = ((frame * 3 + 10) & 255) / 255.f; cv.float32[1] = ((frame * 7) & 255) / 255.f; cv.float32[2] = ((frame * 13 + 100) & 255) / 255.f; cv.float32[3] = 1.f;
        VkImageSubresourceRange rng{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}; vkCmdClearColorImage(cmd, s_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &cv, 1, &rng);
        ImgBarrier(cmd, s_img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        begin();
        for (int k = 0; k < LOCKS; k++) {
            bool disc = !everDiscard || cursor + CH > (uint32_t)IBLEN;
            if (disc) { end(); cursor = 0; fDisc++; everDiscard = true; }
            uint16_t *p = (uint16_t *)g9::BufLock(ib, cursor, CH, disc ? D3DLOCK_DISCARD : D3DLOCK_NOOVERWRITE);
            if (!p) { fprintf(stderr, "FALLO: BufLock devolvio nullptr (frame %u lock %d)\n", frame, k); return 1; }
            p[0] = (uint16_t)(k * 4); p[1] = (uint16_t)(k * 4 + 1); p[2] = (uint16_t)(k * 4 + 2); for (int i = 3; i < CH / 2; i++) p[i] = (uint16_t)(0xA5A5 ^ (k * 31 + i));
            g9::BufUnlock(ib); fWritten += CH;
            if (disc) { begin(); if (S.bytes_dyn_pool > peakPool) peakPool = S.bytes_dyn_pool; }
            draw(ib->buffer, ib->baseOffset + cursor); cursor += CH;
            if (k == 700) draw(sib->buffer, sib->baseOffset);
            if (k == 500 || k == 1000 || k == 1500) {   // DrawIndexedUP de 64 KB desde el anillo de subida
                int j = k / 500 - 1; end(); RingAlloc ra2; bool ok = RingAlloc_(RING_UPLOAD, UPBYTES, 16, &ra2); CHECK(ok, "RingAlloc_ 64 KB"); if (!ok) return 1;
                uint16_t *u = (uint16_t *)ra2.ptr; int t = UpTile(frame, j); u[0] = (uint16_t)(t * 4); u[1] = (uint16_t)(t * 4 + 1); u[2] = (uint16_t)(t * 4 + 2); for (int i = 3; i < UPBYTES / 2; i++) u[i] = (uint16_t)(i * 3 + frame);
                begin(); draw(ra2.buffer, ra2.offset);
            }
        }
        end(); cmd = FrameCmd();
        ImgBarrier(cmd, s_img, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        VkBufferImageCopy bc{}; bc.bufferOffset = (VkDeviceSize)frame * W * H * 4; bc.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; bc.imageExtent = {W, H, 1}; vkCmdCopyImageToBuffer(cmd, s_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb, 1, &bc);
        // contadores del frame (ResetFrameStats corre dentro de Present)
        uint64_t dW = S.dyn_bytes_written - st0.dyn_bytes_written, dU = S.upload_bytes - st0.upload_bytes; uint32_t dS = S.ring_stalls - st0.ring_stalls;
        if (dW != fWritten || dU != (uint64_t)NUP * UPBYTES) { framesStatBad++; if (framesStatBad < 4) fprintf(stderr, "frame %u: dyn_bytes_written=%llu esperado=%llu upload_bytes=%llu esperado=%llu\n", frame, (unsigned long long)dW, (unsigned long long)fWritten, (unsigned long long)dU, (unsigned long long)NUP * UPBYTES); }
        totalWritten += dW; totalUpload += dU; totalStalls += dS; totalDiscards += fDisc; if (fDisc > maxDisc) maxDisc = fDisc;
        if (frame == 0) printf("[t_buffers] frame 0: dyn_bytes_written=%llu (esperado %llu) upload_bytes=%llu (esperado %llu) stalls=%u discards=%u\n", (unsigned long long)dW, (unsigned long long)fWritten, (unsigned long long)dU, (unsigned long long)NUP * UPBYTES, dS, fDisc);
        g9::Present();
    }
    WaitIdle();
    // ---------------- verificacion exacta de todos los frames
    const uint8_t *rd = (const uint8_t *)rinfo.pMappedData; vmaInvalidateAllocation(g.vma, ra, 0, VK_WHOLE_SIZE);
    std::vector<uint8_t> ex; int badFrames = 0; size_t badPx = 0;
    for (int f = 0; f < FR; f++) {
        Expected(f, ex); const uint8_t *a = rd + (size_t)f * W * H * 4; size_t diff = 0;
        for (size_t i = 0; i < (size_t)W * H; i++) if (memcmp(a + i * 4, &ex[i * 4], 4)) diff++;
        if (diff) { badFrames++; badPx += diff; if (badFrames <= 3) fprintf(stderr, "frame %d: %zu pixeles distintos\n", f, diff); }
        if (f == FR - 1) { char nm[512]; snprintf(nm, sizeof nm, "%s_actual.png", pre); WritePNG(nm, a, W, H); snprintf(nm, sizeof nm, "%s_esperado.png", pre); WritePNG(nm, ex.data(), W, H); }
    }
    const uint64_t bound = 3ull * IBLEN * (maxDisc + 1);
    printf("[t_buffers] (1) frames comparados exactos: %d/%d correctos, %zu pixeles distintos en total\n", FR - badFrames, FR, badPx);
    printf("[t_buffers] (2) pool dinamico: pico=%llu B (%.2f MB) ; cota 3*2MB*(maxDiscards/frame=%u + 1)=%llu B (%.1f MB) ; discards totales=%llu\n", (unsigned long long)peakPool, peakPool / 1048576.0, maxDisc, (unsigned long long)bound, bound / 1048576.0, (unsigned long long)totalDiscards);
    printf("[t_buffers] (3) dyn_bytes_written: total=%llu esperado=%llu (frames con desajuste: %u) ; upload_bytes total=%llu esperado=%llu\n", (unsigned long long)totalWritten, (unsigned long long)FR * LOCKS * CH, framesStatBad, (unsigned long long)totalUpload, (unsigned long long)FR * NUP * UPBYTES);
    printf("[t_buffers] (4) ring_stalls totales en %d frames: %llu\n", FR, (unsigned long long)totalStalls);
    printf("[t_buffers] (5) DrawIndexedUP 64 KB: %d por frame x %d frames (upload_bytes por frame = %d)\n", NUP, FR, NUP * UPBYTES);
    CHECK(badFrames == 0, "imagenes no exactas");
    CHECK(peakPool <= bound, "pool dinamico por encima de la cota");
    CHECK(framesStatBad == 0, "contadores por frame no coinciden");
    if (small) CHECK(totalStalls > 0, "con anillos pequenos debia haber stalls"); else CHECK(totalStalls == 0, "ring_stalls != 0 con tamanos por defecto");
    g9::Release(ib); g9::Release(sib);
    vmaDestroyBuffer(g.vma, rb, ra); vkDestroyPipeline(g.dev, s_pipe, nullptr); vkDestroyPipelineLayout(g.dev, s_pl, nullptr); vkDestroyImageView(g.dev, s_view, nullptr); vmaDestroyImage(g.vma, s_img, ia);
    uint32_t verr = DevValidationErrors(); printf("[t_buffers] errores de validacion: %u\n", verr); CHECK(verr == 0, "errores de validacion");
    g9::Shutdown(); verr = DevValidationErrors(); CHECK(verr == 0, "errores de validacion en Shutdown");
    printf("[t_buffers] modo=%s %s\n", mode, fails ? "FALLO" : "OK");
    return fails ? 1 : 0;
}
