#pragma once
// vk_state_ext.h [T06] -- extras PROPIOS de T06 (no estan en vk_internal.h, que es de T00). vk_draw (T11) y vk_pass (T07) los pueden usar.
#include "vk_internal.h"
namespace v9 {
// Clase de topologia para PipelineKey::topoClass. La topologia es ESTATICA del pipeline (topologia dinamica => MoltenVK emite un aviso por pipeline):
// 0 puntos, 1 lista de lineas, 2 lista de triangulos, 3 tira de lineas, 4 tira de triangulos, 5 abanico. vk_draw la usa con el D3DPRIMITIVETYPE del motor.
uint8_t StateTopologyClass(D3DPRIMITIVETYPE t);
// Tamano del target actual (lo fija vk_pass al abrir un pass): se usa si el viewport D3D esta sin fijar (Width==0) y para el scissor desactivado.
void StateSetTargetSize(uint32_t w, uint32_t h);
// Contadores y persistencia de pipelines.
struct PipelineInfo { uint32_t created = 0 /*vkCreateGraphicsPipelines llamados*/, cacheHits = 0 /*con APPLICATION_PIPELINE_CACHE_HIT*/, feedbackValid = 0, loadedKeys = 0, droppedKeys = 0 /*claves de pipelines.keys descartadas por formato no soportado*/; double createMs = 0; uint64_t cacheBytesLoaded = 0; };
PipelineInfo PipelineGetInfo();
bool PipelineSave();                                    // escribe VkPipelineCache + pipelines.keys ahora (PipelineShutdown tambien lo hace)
const std::vector<PipelineKey> &PipelineLoadedKeys();  // claves leidas de pipelines.keys al arrancar (precompilado: T11/T05 las resuelven a LinkedProgram)
LinkedProgram *ShaderProgramByKey(uint64_t key);       // vk_shader.cpp: programa por clave de cache (memoria o v9_shaders.spvc), nullptr si no esta
}
namespace g9 {                                          // precompilado al arrancar (vk_pipeline.cpp; pantalla "Loading shaders" del harness/app)
int PrewarmCount(); bool PrewarmCold(); int PrewarmStep(int i);
}
