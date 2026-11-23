// vk_present.cpp [T08a] -- blit de presentacion compartido (Mac y Android): backbuffer del motor -> imagen de swapchain.
// Letterbox (el backbuffer es fijo; se escala con relacion de aspecto conservada, barras negras) + pre-rotacion segun
// currentTransform. Un pass con dynamic rendering y un triangulo a pantalla completa (sin vertex buffer).
//   - La imagen destino se limpia a negro (loadOp=CLEAR) y el triangulo se dibuja SOLO dentro del rectangulo del letterbox
//     (viewport+scissor), asi las barras son exactamente (0,0,0,255).
//   - Rotacion: la imagen almacenada = la imagen logica rotada en sentido horario el angulo de `transform` [SUPUESTO sobre la
//     convencion de Android; en el Mac solo se usa IDENTITY. T08b debe confirmarlo en el emulador].
//   - Escalado 1:1 => muestreo NEAREST (exacto); si no, LINEAR.
//   - Recursos propios (layout de push descriptor, sampler, pipeline por formato destino) creados al primer uso.
//     PresentShutdown() los libera: lo llama WsiShutdown de CADA WSI (T08b debe hacerlo igual) antes de destruir el dispositivo.
// SPIR-V embebido: compilado con glslangValidator -V (fuentes en el comentario al pie).
#include "vk_internal.h"
#include <map>
#include <math.h>
#include <string.h>

namespace v9 {
namespace {
static const uint32_t k_vert[] = {
  0x07230203, 0x00010000, 0x0008000b, 0x0000005d, 0x00000000, 0x00020011,
  0x00000001, 0x0006000b, 0x00000001, 0x4c534c47, 0x6474732e, 0x3035342e,
  0x00000000, 0x0003000e, 0x00000000, 0x00000001, 0x0008000f, 0x00000000,
  0x00000004, 0x6e69616d, 0x00000000, 0x0000000c, 0x0000001d, 0x0000005b,
  0x00030003, 0x00000002, 0x000001c2, 0x00040005, 0x00000004, 0x6e69616d,
  0x00000000, 0x00030005, 0x00000009, 0x00000074, 0x00060005, 0x0000000c,
  0x565f6c67, 0x65747265, 0x646e4978, 0x00007865, 0x00060005, 0x0000001b,
  0x505f6c67, 0x65567265, 0x78657472, 0x00000000, 0x00060006, 0x0000001b,
  0x00000000, 0x505f6c67, 0x7469736f, 0x006e6f69, 0x00070006, 0x0000001b,
  0x00000001, 0x505f6c67, 0x746e696f, 0x657a6953, 0x00000000, 0x00070006,
  0x0000001b, 0x00000002, 0x435f6c67, 0x4470696c, 0x61747369, 0x0065636e,
  0x00070006, 0x0000001b, 0x00000003, 0x435f6c67, 0x446c6c75, 0x61747369,
  0x0065636e, 0x00030005, 0x0000001d, 0x00000000, 0x00030005, 0x0000002b,
  0x00000075, 0x00030005, 0x0000002d, 0x00004350, 0x00050006, 0x0000002d,
  0x00000000, 0x65646f6d, 0x00000000, 0x00030005, 0x0000002f, 0x00006370,
  0x00030005, 0x0000005b, 0x00007675, 0x00040047, 0x0000000c, 0x0000000b,
  0x0000002a, 0x00030047, 0x0000001b, 0x00000002, 0x00050048, 0x0000001b,
  0x00000000, 0x0000000b, 0x00000000, 0x00050048, 0x0000001b, 0x00000001,
  0x0000000b, 0x00000001, 0x00050048, 0x0000001b, 0x00000002, 0x0000000b,
  0x00000003, 0x00050048, 0x0000001b, 0x00000003, 0x0000000b, 0x00000004,
  0x00030047, 0x0000002d, 0x00000002, 0x00050048, 0x0000002d, 0x00000000,
  0x00000023, 0x00000000, 0x00040047, 0x0000005b, 0x0000001e, 0x00000000,
  0x00020013, 0x00000002, 0x00030021, 0x00000003, 0x00000002, 0x00030016,
  0x00000006, 0x00000020, 0x00040017, 0x00000007, 0x00000006, 0x00000002,
  0x00040020, 0x00000008, 0x00000007, 0x00000007, 0x00040015, 0x0000000a,
  0x00000020, 0x00000001, 0x00040020, 0x0000000b, 0x00000001, 0x0000000a,
  0x0004003b, 0x0000000b, 0x0000000c, 0x00000001, 0x0004002b, 0x0000000a,
  0x0000000e, 0x00000001, 0x0004002b, 0x0000000a, 0x00000010, 0x00000002,
  0x00040017, 0x00000017, 0x00000006, 0x00000004, 0x00040015, 0x00000018,
  0x00000020, 0x00000000, 0x0004002b, 0x00000018, 0x00000019, 0x00000001,
  0x0004001c, 0x0000001a, 0x00000006, 0x00000019, 0x0006001e, 0x0000001b,
  0x00000017, 0x00000006, 0x0000001a, 0x0000001a, 0x00040020, 0x0000001c,
  0x00000003, 0x0000001b, 0x0004003b, 0x0000001c, 0x0000001d, 0x00000003,
  0x0004002b, 0x0000000a, 0x0000001e, 0x00000000, 0x0004002b, 0x00000006,
  0x00000020, 0x40000000, 0x0004002b, 0x00000006, 0x00000022, 0x3f800000,
  0x0004002b, 0x00000006, 0x00000025, 0x00000000, 0x00040020, 0x00000029,
  0x00000003, 0x00000017, 0x0003001e, 0x0000002d, 0x00000018, 0x00040020,
  0x0000002e, 0x00000009, 0x0000002d, 0x0004003b, 0x0000002e, 0x0000002f,
  0x00000009, 0x00040020, 0x00000030, 0x00000009, 0x00000018, 0x00020014,
  0x00000033, 0x00040020, 0x00000037, 0x00000007, 0x00000006, 0x0004002b,
  0x00000018, 0x0000003a, 0x00000000, 0x0004002b, 0x00000018, 0x00000042,
  0x00000002, 0x0004002b, 0x00000018, 0x00000050, 0x00000003, 0x00040020,
  0x0000005a, 0x00000003, 0x00000007, 0x0004003b, 0x0000005a, 0x0000005b,
  0x00000003, 0x00050036, 0x00000002, 0x00000004, 0x00000000, 0x00000003,
  0x000200f8, 0x00000005, 0x0004003b, 0x00000008, 0x00000009, 0x00000007,
  0x0004003b, 0x00000008, 0x0000002b, 0x00000007, 0x0004003d, 0x0000000a,
  0x0000000d, 0x0000000c, 0x000500c4, 0x0000000a, 0x0000000f, 0x0000000d,
  0x0000000e, 0x000500c7, 0x0000000a, 0x00000011, 0x0000000f, 0x00000010,
  0x0004006f, 0x00000006, 0x00000012, 0x00000011, 0x0004003d, 0x0000000a,
  0x00000013, 0x0000000c, 0x000500c7, 0x0000000a, 0x00000014, 0x00000013,
  0x00000010, 0x0004006f, 0x00000006, 0x00000015, 0x00000014, 0x00050050,
  0x00000007, 0x00000016, 0x00000012, 0x00000015, 0x0003003e, 0x00000009,
  0x00000016, 0x0004003d, 0x00000007, 0x0000001f, 0x00000009, 0x0005008e,
  0x00000007, 0x00000021, 0x0000001f, 0x00000020, 0x00050050, 0x00000007,
  0x00000023, 0x00000022, 0x00000022, 0x00050083, 0x00000007, 0x00000024,
  0x00000021, 0x00000023, 0x00050051, 0x00000006, 0x00000026, 0x00000024,
  0x00000000, 0x00050051, 0x00000006, 0x00000027, 0x00000024, 0x00000001,
  0x00070050, 0x00000017, 0x00000028, 0x00000026, 0x00000027, 0x00000025,
  0x00000022, 0x00050041, 0x00000029, 0x0000002a, 0x0000001d, 0x0000001e,
  0x0003003e, 0x0000002a, 0x00000028, 0x0004003d, 0x00000007, 0x0000002c,
  0x00000009, 0x0003003e, 0x0000002b, 0x0000002c, 0x00050041, 0x00000030,
  0x00000031, 0x0000002f, 0x0000001e, 0x0004003d, 0x00000018, 0x00000032,
  0x00000031, 0x000500aa, 0x00000033, 0x00000034, 0x00000032, 0x00000019,
  0x000300f7, 0x00000036, 0x00000000, 0x000400fa, 0x00000034, 0x00000035,
  0x0000003f, 0x000200f8, 0x00000035, 0x00050041, 0x00000037, 0x00000038,
  0x00000009, 0x00000019, 0x0004003d, 0x00000006, 0x00000039, 0x00000038,
  0x00050041, 0x00000037, 0x0000003b, 0x00000009, 0x0000003a, 0x0004003d,
  0x00000006, 0x0000003c, 0x0000003b, 0x00050083, 0x00000006, 0x0000003d,
  0x00000022, 0x0000003c, 0x00050050, 0x00000007, 0x0000003e, 0x00000039,
  0x0000003d, 0x0003003e, 0x0000002b, 0x0000003e, 0x000200f9, 0x00000036,
  0x000200f8, 0x0000003f, 0x00050041, 0x00000030, 0x00000040, 0x0000002f,
  0x0000001e, 0x0004003d, 0x00000018, 0x00000041, 0x00000040, 0x000500aa,
  0x00000033, 0x00000043, 0x00000041, 0x00000042, 0x000300f7, 0x00000045,
  0x00000000, 0x000400fa, 0x00000043, 0x00000044, 0x0000004d, 0x000200f8,
  0x00000044, 0x00050041, 0x00000037, 0x00000046, 0x00000009, 0x0000003a,
  0x0004003d, 0x00000006, 0x00000047, 0x00000046, 0x00050083, 0x00000006,
  0x00000048, 0x00000022, 0x00000047, 0x00050041, 0x00000037, 0x00000049,
  0x00000009, 0x00000019, 0x0004003d, 0x00000006, 0x0000004a, 0x00000049,
  0x00050083, 0x00000006, 0x0000004b, 0x00000022, 0x0000004a, 0x00050050,
  0x00000007, 0x0000004c, 0x00000048, 0x0000004b, 0x0003003e, 0x0000002b,
  0x0000004c, 0x000200f9, 0x00000045, 0x000200f8, 0x0000004d, 0x00050041,
  0x00000030, 0x0000004e, 0x0000002f, 0x0000001e, 0x0004003d, 0x00000018,
  0x0000004f, 0x0000004e, 0x000500aa, 0x00000033, 0x00000051, 0x0000004f,
  0x00000050, 0x000300f7, 0x00000053, 0x00000000, 0x000400fa, 0x00000051,
  0x00000052, 0x00000053, 0x000200f8, 0x00000052, 0x00050041, 0x00000037,
  0x00000054, 0x00000009, 0x00000019, 0x0004003d, 0x00000006, 0x00000055,
  0x00000054, 0x00050083, 0x00000006, 0x00000056, 0x00000022, 0x00000055,
  0x00050041, 0x00000037, 0x00000057, 0x00000009, 0x0000003a, 0x0004003d,
  0x00000006, 0x00000058, 0x00000057, 0x00050050, 0x00000007, 0x00000059,
  0x00000056, 0x00000058, 0x0003003e, 0x0000002b, 0x00000059, 0x000200f9,
  0x00000053, 0x000200f8, 0x00000053, 0x000200f9, 0x00000045, 0x000200f8,
  0x00000045, 0x000200f9, 0x00000036, 0x000200f8, 0x00000036, 0x0004003d,
  0x00000007, 0x0000005c, 0x0000002b, 0x0003003e, 0x0000005b, 0x0000005c,
  0x000100fd, 0x00010038
};
static const uint32_t k_frag[] = {
  0x07230203, 0x00010000, 0x0008000b, 0x0000001b, 0x00000000, 0x00020011,
  0x00000001, 0x0006000b, 0x00000001, 0x4c534c47, 0x6474732e, 0x3035342e,
  0x00000000, 0x0003000e, 0x00000000, 0x00000001, 0x0007000f, 0x00000004,
  0x00000004, 0x6e69616d, 0x00000000, 0x00000009, 0x00000011, 0x00030010,
  0x00000004, 0x00000007, 0x00030003, 0x00000002, 0x000001c2, 0x00040005,
  0x00000004, 0x6e69616d, 0x00000000, 0x00030005, 0x00000009, 0x0000636f,
  0x00030005, 0x0000000d, 0x00637273, 0x00030005, 0x00000011, 0x00007675,
  0x00040047, 0x00000009, 0x0000001e, 0x00000000, 0x00040047, 0x0000000d,
  0x00000021, 0x00000000, 0x00040047, 0x0000000d, 0x00000022, 0x00000000,
  0x00040047, 0x00000011, 0x0000001e, 0x00000000, 0x00020013, 0x00000002,
  0x00030021, 0x00000003, 0x00000002, 0x00030016, 0x00000006, 0x00000020,
  0x00040017, 0x00000007, 0x00000006, 0x00000004, 0x00040020, 0x00000008,
  0x00000003, 0x00000007, 0x0004003b, 0x00000008, 0x00000009, 0x00000003,
  0x00090019, 0x0000000a, 0x00000006, 0x00000001, 0x00000000, 0x00000000,
  0x00000000, 0x00000001, 0x00000000, 0x0003001b, 0x0000000b, 0x0000000a,
  0x00040020, 0x0000000c, 0x00000000, 0x0000000b, 0x0004003b, 0x0000000c,
  0x0000000d, 0x00000000, 0x00040017, 0x0000000f, 0x00000006, 0x00000002,
  0x00040020, 0x00000010, 0x00000001, 0x0000000f, 0x0004003b, 0x00000010,
  0x00000011, 0x00000001, 0x00040017, 0x00000014, 0x00000006, 0x00000003,
  0x0004002b, 0x00000006, 0x00000016, 0x3f800000, 0x00050036, 0x00000002,
  0x00000004, 0x00000000, 0x00000003, 0x000200f8, 0x00000005, 0x0004003d,
  0x0000000b, 0x0000000e, 0x0000000d, 0x0004003d, 0x0000000f, 0x00000012,
  0x00000011, 0x00050057, 0x00000007, 0x00000013, 0x0000000e, 0x00000012,
  0x0008004f, 0x00000014, 0x00000015, 0x00000013, 0x00000013, 0x00000000,
  0x00000001, 0x00000002, 0x00050051, 0x00000006, 0x00000017, 0x00000015,
  0x00000000, 0x00050051, 0x00000006, 0x00000018, 0x00000015, 0x00000001,
  0x00050051, 0x00000006, 0x00000019, 0x00000015, 0x00000002, 0x00070050,
  0x00000007, 0x0000001a, 0x00000017, 0x00000018, 0x00000019, 0x00000016,
  0x0003003e, 0x00000009, 0x0000001a, 0x000100fd, 0x00010038
};
struct PR {
    bool ok = false, failed = false;
    VkDescriptorSetLayout dsl = VK_NULL_HANDLE; VkPipelineLayout pl = VK_NULL_HANDLE;
    VkShaderModule vs = VK_NULL_HANDLE, fs = VK_NULL_HANDLE; VkSampler nearest = VK_NULL_HANDLE, linear = VK_NULL_HANDLE;
    std::map<uint32_t, VkPipeline> pipes;   // por VkFormat destino
} s_p;

bool Create() {
    if (s_p.ok) return true; if (s_p.failed) return false;
    if (!g.caps.pushDescriptor || !vkCmdPushDescriptorSetKHR) { V9_LOG("present: falta push descriptor"); s_p.failed = true; return false; }
    VkDescriptorSetLayoutBinding b{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo di{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO}; di.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR; di.bindingCount = 1; di.pBindings = &b;
    V9_CHECK(vkCreateDescriptorSetLayout(g.dev, &di, nullptr, &s_p.dsl));
    VkPushConstantRange pc{VK_SHADER_STAGE_VERTEX_BIT, 0, 4};
    VkPipelineLayoutCreateInfo li{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO}; li.setLayoutCount = 1; li.pSetLayouts = &s_p.dsl; li.pushConstantRangeCount = 1; li.pPushConstantRanges = &pc;
    V9_CHECK(vkCreatePipelineLayout(g.dev, &li, nullptr, &s_p.pl));
    VkShaderModuleCreateInfo mi{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    mi.codeSize = sizeof k_vert; mi.pCode = k_vert; V9_CHECK(vkCreateShaderModule(g.dev, &mi, nullptr, &s_p.vs));
    mi.codeSize = sizeof k_frag; mi.pCode = k_frag; V9_CHECK(vkCreateShaderModule(g.dev, &mi, nullptr, &s_p.fs));
    VkSamplerCreateInfo si{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO}; si.magFilter = si.minFilter = VK_FILTER_NEAREST; si.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    si.addressModeU = si.addressModeV = si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE; si.maxLod = 0.25f;
    V9_CHECK(vkCreateSampler(g.dev, &si, nullptr, &s_p.nearest)); si.magFilter = si.minFilter = VK_FILTER_LINEAR; V9_CHECK(vkCreateSampler(g.dev, &si, nullptr, &s_p.linear));
    s_p.ok = true; return true;
}
VkPipeline Pipe(VkFormat fmt) {
    auto it = s_p.pipes.find((uint32_t)fmt); if (it != s_p.pipes.end()) return it->second;
    VkPipelineShaderStageCreateInfo st[2]{{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, s_p.vs, "main", nullptr},
                                          {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, s_p.fs, "main", nullptr}};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO}; ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO}; vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO}; rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE; rs.lineWidth = 1.f;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO}; ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState ba{}; ba.colorWriteMask = 0xF;
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO}; cb.attachmentCount = 1; cb.pAttachments = &ba;
    VkDynamicState dyn[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO}; ds.dynamicStateCount = 2; ds.pDynamicStates = dyn;
    VkPipelineRenderingCreateInfo ri{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO}; ri.colorAttachmentCount = 1; ri.pColorAttachmentFormats = &fmt;
    VkGraphicsPipelineCreateInfo gi{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &ri}; gi.stageCount = 2; gi.pStages = st; gi.pVertexInputState = &vi; gi.pInputAssemblyState = &ia; gi.pViewportState = &vp;
    gi.pRasterizationState = &rs; gi.pMultisampleState = &ms; gi.pColorBlendState = &cb; gi.pDynamicState = &ds; gi.layout = s_p.pl;
    VkPipeline p; V9_CHECK(vkCreateGraphicsPipelines(g.dev, VK_NULL_HANDLE, 1, &gi, nullptr, &p)); s_p.pipes[(uint32_t)fmt] = p; return p;
}
void ImgBarrier(VkCommandBuffer c, VkImage img, VkImageLayout from, VkImageLayout to, VkPipelineStageFlags2 s0, VkAccessFlags2 a0, VkPipelineStageFlags2 s1, VkAccessFlags2 a1) {
    VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2}; b.srcStageMask = s0; b.srcAccessMask = a0; b.dstStageMask = s1; b.dstAccessMask = a1; b.oldLayout = from; b.newLayout = to;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; b.image = img; b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; d.imageMemoryBarrierCount = 1; d.pImageMemoryBarriers = &b; vkCmdPipelineBarrier2(c, &d);
}
}  // namespace

// Calculo puro (sin Vulkan) del rectangulo del letterbox y del modo de rotacion; lo usan PresentRecord y los tests.
// tw,th = tamano FISICO de la imagen destino; sw,sh = backbuffer; tr = currentTransform (solo 90/180/270 sin espejo).
// Devuelve el rectangulo fisico (x,y,w,h) donde se dibuja la imagen y *mode (0=0, 1=90, 2=180, 3=270 horario).
// part: 0 = pantalla entera; 1 = mitad logica de arriba; 2 = mitad logica de abajo (modo DS: la visagra parte la pantalla en dos).
static void PresentLayoutPart(uint32_t tw, uint32_t th, uint32_t sw, uint32_t sh, VkSurfaceTransformFlagBitsKHR tr, int part, int rect[4], int *mode) {
    int m = tr == VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR ? 1 : tr == VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR ? 2 : tr == VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR ? 3 : 0;
    int LW = (m & 1) ? (int)th : (int)tw, LH = (m & 1) ? (int)tw : (int)th;          // pantalla logica (sin rotar)
    const int RH = part ? LH / 2 : LH, RY = part == 2 ? LH - RH : 0;                  // region logica donde se encaja la imagen
    double s = fmin((double)LW / sw, (double)RH / sh);
    int dw = (int)floor(sw * s + 0.5), dh = (int)floor(sh * s + 0.5); if (dw > LW) dw = LW; if (dh > RH) dh = RH; if (dw < 1) dw = 1; if (dh < 1) dh = 1;
    int dx = (LW - dw) / 2, dy = RY + (RH - dh) / 2;
    auto map = [&](int a, int b, int *x, int *y) {                                    // punto logico (en pixeles) -> fisico
        switch (m) { case 1: *x = LH - b; *y = a; break; case 2: *x = LW - a; *y = LH - b; break; case 3: *x = b; *y = LW - a; break; default: *x = a; *y = b; }
    };
    int x0, y0, x1, y1; map(dx, dy, &x0, &y0); map(dx + dw, dy + dh, &x1, &y1);
    rect[0] = x0 < x1 ? x0 : x1; rect[1] = y0 < y1 ? y0 : y1; rect[2] = abs(x1 - x0); rect[3] = abs(y1 - y0); *mode = m;
}
void PresentLayout(uint32_t tw, uint32_t th, uint32_t sw, uint32_t sh, VkSurfaceTransformFlagBitsKHR tr, int rect[4], int *mode) { PresentLayoutPart(tw, th, sw, sh, tr, 0, rect, mode); }

// ---- modo DS (Fold con la visagra horizontal): el juego arriba, abajo una capa de controles que dibuja la app en CPU.
// La capa es una imagen RGBA8 LINEAR en memoria visible (sin staging): la app escribe y el blit la muestrea.
namespace { bool s_ds = false; struct Ov { VkImage img = VK_NULL_HANDLE; VkImageView view = VK_NULL_HANDLE; VmaAllocation a = nullptr; uint8_t *p = nullptr; uint32_t w = 0, h = 0, pitch = 0; bool inited = false; } s_ov[2]; int s_front = -1, s_back = 0; }
void DsSet(bool on) { s_ds = on; }
bool DsActive() { return s_ds; }
static void OverlayDestroy() {
    for (auto &o : s_ov) { if (o.view) vkDestroyImageView(g.dev, o.view, nullptr); if (o.img) vmaDestroyImage(g.vma, o.img, o.a); o = Ov(); }
    s_front = -1; s_back = 0;
}
static bool OverlayMake(Ov &o, int w, int h) {
    VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; ci.imageType = VK_IMAGE_TYPE_2D; ci.format = VK_FORMAT_R8G8B8A8_UNORM; ci.extent = {(uint32_t)w, (uint32_t)h, 1};
    ci.mipLevels = ci.arrayLayers = 1; ci.samples = VK_SAMPLE_COUNT_1_BIT; ci.tiling = VK_IMAGE_TILING_LINEAR; ci.usage = VK_IMAGE_USAGE_SAMPLED_BIT; ci.initialLayout = VK_IMAGE_LAYOUT_PREINITIALIZED;
    VmaAllocationCreateInfo ai{}; ai.usage = VMA_MEMORY_USAGE_AUTO; ai.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT; ai.requiredFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
    VmaAllocationInfo info{}; if (vmaCreateImage(g.vma, &ci, &ai, &o.img, &o.a, &info) != VK_SUCCESS || !info.pMappedData) { V9_LOG("DS: no se pudo crear la capa de controles %dx%d", w, h); o.img = VK_NULL_HANDLE; return false; }
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vi.image = o.img; vi.viewType = VK_IMAGE_VIEW_TYPE_2D; vi.format = ci.format; vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    if (vkCreateImageView(g.dev, &vi, nullptr, &o.view) != VK_SUCCESS) return false;
    VkImageSubresource sr{VK_IMAGE_ASPECT_COLOR_BIT, 0, 0}; VkSubresourceLayout sl; vkGetImageSubresourceLayout(g.dev, o.img, &sr, &sl);
    o.p = (uint8_t *)info.pMappedData + sl.offset; o.w = w; o.h = h; o.pitch = (uint32_t)sl.rowPitch; memset(o.p, 0, (size_t)o.pitch * h); return true;
}
// Doble bufer: la app escribe en el de atras y llama a OverlayCommit; el blit solo lee el de delante (nunca se ve un dibujo a medias).
uint8_t *OverlayPixels(int w, int h, int *pitch) {
    if (s_ov[0].img && (s_ov[0].w != (uint32_t)w || s_ov[0].h != (uint32_t)h)) { vkDeviceWaitIdle(g.dev); OverlayDestroy(); }
    if (!s_ov[0].img) { if (!OverlayMake(s_ov[0], w, h) || !OverlayMake(s_ov[1], w, h)) { OverlayDestroy(); return nullptr; } V9_LOG("DS: capa de controles %dx%d x2 (pitch %u)", w, h, s_ov[0].pitch); }
    if (pitch) *pitch = (int)s_ov[s_back].pitch; return s_ov[s_back].p;
}
void OverlayCommit() { if (s_ov[0].img) { s_front = s_back; s_back ^= 1; } }

void PresentRecord(VkCommandBuffer cmd, const PresentSrc &src, const PresentTarget &t) {
    if (!t.image || !t.view || !src.view || !src.w || !src.h || !Create()) return;
    int rect[4], mode; PresentLayoutPart(t.w, t.h, src.w, src.h, t.transform, s_ds ? 1 : 0, rect, &mode);
    const bool oneToOne = !(mode & 1) && (uint32_t)rect[2] == src.w && (uint32_t)rect[3] == src.h;
    // origen -> SHADER_READ_ONLY (el backbuffer lo deja T07 en src.layout; se restituye al final)
    const VkPipelineStageFlags2 allW = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; const VkAccessFlags2 memW = VK_ACCESS_2_MEMORY_WRITE_BIT;
    ImgBarrier(cmd, src.image, src.layout, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, allW, memW, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    ImgBarrier(cmd, t.image, t.layoutBefore, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_2_TRANSFER_BIT | VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0,
               VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    if (s_ds) for (auto &o : s_ov) if (o.img && !o.inited) { ImgBarrier(cmd, o.img, VK_IMAGE_LAYOUT_PREINITIALIZED, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_HOST_BIT, VK_ACCESS_2_HOST_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT); o.inited = true; }
    VkRenderingAttachmentInfo ca{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO}; ca.imageView = t.view; ca.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    ca.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; ca.storeOp = VK_ATTACHMENT_STORE_OP_STORE; ca.clearValue.color.float32[3] = 1.f;
    VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO}; ri.renderArea = {{0, 0}, {t.w, t.h}}; ri.layerCount = 1; ri.colorAttachmentCount = 1; ri.pColorAttachments = &ca;
    vkCmdBeginRendering(cmd, &ri);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, Pipe(t.fmt));
    VkViewport vp{(float)rect[0], (float)rect[1], (float)rect[2], (float)rect[3], 0.f, 1.f}; vkCmdSetViewport(cmd, 0, 1, &vp);
    VkRect2D sc{{rect[0], rect[1]}, {(uint32_t)rect[2], (uint32_t)rect[3]}}; vkCmdSetScissor(cmd, 0, 1, &sc);
    uint32_t pm = (uint32_t)mode; vkCmdPushConstants(cmd, s_p.pl, VK_SHADER_STAGE_VERTEX_BIT, 0, 4, &pm);
    VkDescriptorImageInfo ii{oneToOne ? s_p.nearest : s_p.linear, src.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}; w.dstBinding = 0; w.descriptorCount = 1; w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; w.pImageInfo = &ii;
    vkCmdPushDescriptorSetKHR(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, s_p.pl, 0, 1, &w);
    vkCmdDraw(cmd, 3, 1, 0, 0);
    if (s_ds && s_front >= 0 && s_ov[s_front].img) {   // mitad de abajo: capa de controles (bufer de delante)
        const Ov &ov = s_ov[s_front]; int r2[4], m2; PresentLayoutPart(t.w, t.h, ov.w, ov.h, t.transform, 2, r2, &m2);
        VkViewport vp2{(float)r2[0], (float)r2[1], (float)r2[2], (float)r2[3], 0.f, 1.f}; vkCmdSetViewport(cmd, 0, 1, &vp2);
        VkRect2D sc2{{r2[0], r2[1]}, {(uint32_t)r2[2], (uint32_t)r2[3]}}; vkCmdSetScissor(cmd, 0, 1, &sc2);
        uint32_t pm2 = (uint32_t)m2; vkCmdPushConstants(cmd, s_p.pl, VK_SHADER_STAGE_VERTEX_BIT, 0, 4, &pm2);
        VkDescriptorImageInfo i2{s_p.linear, ov.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet w2{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}; w2.dstBinding = 0; w2.descriptorCount = 1; w2.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; w2.pImageInfo = &i2;
        vkCmdPushDescriptorSetKHR(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, s_p.pl, 0, 1, &w2);
        vkCmdDraw(cmd, 3, 1, 0, 0);
    }
    vkCmdEndRendering(cmd);
    ImgBarrier(cmd, t.image, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_NONE, 0);
    if (src.layout != VK_IMAGE_LAYOUT_UNDEFINED && src.layout != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
        ImgBarrier(cmd, src.image, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, src.layout, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0, allW, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT);
}

// Libera los recursos del blit. Idempotente. Llamar con la GPU parada (WsiShutdown) y ANTES de destruir el dispositivo.
void PresentShutdown() {
    OverlayDestroy();
    if (!s_p.ok) { s_p = PR(); return; }
    for (auto &kv : s_p.pipes) vkDestroyPipeline(g.dev, kv.second, nullptr);
    vkDestroySampler(g.dev, s_p.nearest, nullptr); vkDestroySampler(g.dev, s_p.linear, nullptr);
    vkDestroyShaderModule(g.dev, s_p.vs, nullptr); vkDestroyShaderModule(g.dev, s_p.fs, nullptr);
    vkDestroyPipelineLayout(g.dev, s_p.pl, nullptr); vkDestroyDescriptorSetLayout(g.dev, s_p.dsl, nullptr); s_p = PR();
}
}  // namespace v9
/* Fuentes GLSL del SPIR-V embebido (glslangValidator -V):
 * vert: triangulo a pantalla completa por gl_VertexIndex; uv = t rotado segun push constant `mode` (0:t, 1:(t.y,1-t.x), 2:(1-t.x,1-t.y), 3:(1-t.y,t.x)).
 * frag: oc = vec4(texture(src, uv).rgb, 1). */
