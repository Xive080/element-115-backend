#pragma once
// vk_shader.h [T05] -- API EXTRA de vk_shader.cpp para T11 (draw), tests y shaderbake. NO es un fichero de contrato (vk_internal.h/g9_api.h
// no cambian): lo posee T05. T11 debe incluirlo para leer las ubicaciones de entrada del VS y para liberar los modulos al cerrar.
#include "vk_internal.h"

namespace v9 {

// Ubicacion (VkVertexInputAttributeDescription.location) de cada entrada del VS. MojoShader usa el NUMERO DE REGISTRO de entrada v#
// del VS como location (no el usage). `usage`/`index` son los de la declaracion (D3DDECLUSAGE_*, UsageIndex). -1 si el VS no lo lee.
// Es la tabla que T11 usa para construir VkPipelineVertexInputStateCreateInfo a partir de la g9::Decl.
int ShaderVsInputLocation(const LinkedProgram *p, int d3dUsage, int usageIndex);
int ShaderVsInputCount(const LinkedProgram *p);                       // numero de entradas del VS
bool ShaderVsInput(const LinkedProgram *p, int i, int *d3dUsage, int *usageIndex, int *location);

// Destruye todos los VkShaderModule y vacia la cache en memoria. Llamar ANTES de DevShutdown (si no, la validacion cuenta fugas).
void ShaderShutdown();

struct ShaderCacheStats {
    uint32_t links = 0;           // llamadas a ShaderGetProgram
    uint32_t memHits = 0;         // ya enlazado en memoria
    uint32_t diskHits = 0;        // leido de la cache en disco (sin MojoShader)
    uint32_t translations = 0;    // MojoShader parse+link realizados (fallos de cache)
    uint32_t failures = 0;
    uint64_t translateUs = 0;     // tiempo total en MojoShader (parse+link) en microsegundos
    uint64_t moduleUs = 0;        // tiempo total creando VkShaderModule
    uint32_t cacheRecords = 0;    // registros en el fichero de cache
};
ShaderCacheStats ShaderStats();
void ShaderStatsReset();

// Traduce SIN enlazar ni crear modulos (tools/shaderbake): SPIR-V del shader suelto, sin cola de parches. false si MojoShader falla (err relleno).
bool ShaderTranslateRaw(bool vs, const DWORD *code, unsigned dwords, std::vector<uint32_t> *spirv, std::string *err);

// Gancho de depuracion/validacion: se llama con el SPIR-V EXACTO que va a vkCreateShaderModule (VS y luego PS), tanto si viene de la
// cache de disco como si acaba de traducirse. Lo usa shaderbake para pasar spirv-val a todos. nullptr lo desactiva.
typedef void (*ShaderSpirvHook)(bool isVs, const uint32_t *words, size_t nwords, void *user);
void ShaderSetSpirvHook(ShaderSpirvHook h, void *user);

// Fichero de cache: V9_SHADERCACHE=<ruta> (relativa o absoluta); "off" la desactiva; por defecto "v9_shaders.spvc" en el cwd.
// Cambiar la ruta en caliente (tests): cierra el fichero actual y vacia el indice en memoria.
void ShaderCacheSetPath(const char *path);

}  // namespace v9
