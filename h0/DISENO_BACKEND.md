# Diseño del backend gráfico nuevo (sustituto de gles/d3d9_gles) — BO1 Zombies nativo arm64

Fecha: 2026-11-16. Autor: arquitecto (Opus). Estado: DISEÑO, no hay código escrito.
Alcance: sustituir `h0/gles/d3d9_gles.{h,cpp}` por un backend que se desarrolle y pruebe en el Mac (M1) y corra en el
Pixel Fold (Mali-G710) con el mismo código. El GLES actual se queda como alternativa (no se toca) hasta que el nuevo lo iguale.

Leyenda: **[V]** = verificado en esta sesión (con la fuente o el comando entre paréntesis); **[S]** = suposición que hay que comprobar.

---

## 0. Decisión (resumen)

**Vulkan propio, un solo código, sobre un "perfil común Mali∩MoltenVK"; en el Mac corre sobre MoltenVK.**
Es la opción 2, con lo único bueno de la 3: una costura de plataforma mínima (crear la superficie y presentar),
sin una segunda implementación en Metal.

- Shaders: MojoShader, perfil `spirv` (ya está en `third_party/mojoshader`), con un parche local como el del GLSL.
  El MISMO SPIR-V llega a los dos dispositivos: MoltenVK lo traduce a MSL en el Mac y el driver Arm lo consume directamente.
- Memoria: VMA (suballocador) + anillos propios por frame en vuelo con espera por timeline semaphore. No se encola nunca sin tope.
- Texturas DXT: transcodificadas OFFLINE en el Mac a ETC2/ASTC/EAC, con caché direccionada por hash. RGBA8 solo como respaldo, y contado.
- Se descartan SDL_GPU (opción 1) y el híbrido con implementación Metal propia (opción 3). Razones en §1.

---

## 1. Comparación de opciones (A)

### 1.1 Hechos que deciden

| Hecho | Fold (Mali-G710, r54p3) | Mac M1 (MoltenVK 1.4.2) | Fuente |
|---|---|---|---|
| Vulkan | 1.4 | 1.4.357, `driverName=MoltenVK`, `driverInfo=1.4.2` | [V] vkjson.json / `vulkaninfo` con `VK_ICD_FILENAMES=/opt/homebrew/etc/vulkan/icd.d/MoltenVK_icd.json` |
| LAZILY_ALLOCATED | sí (memoryType 2 = DEVICE_LOCAL\|LAZILY) | **sí** (memoryType 2, "transient only", memoryless) | [V] ambos |
| Memoria host | type0 = DL\|HV\|COHERENT (sin caché), type1 = DL\|HV\|CACHED (no coherente, nonCoherentAtomSize 64) | type1 = DL\|HV\|COHERENT\|CACHED | [V] |
| ETC2 / ASTC LDR / BC | sí / sí / **no** | sí / sí / sí | [V] |
| D24_UNORM_S8 | sí | **no** (D32_SFLOAT_S8, D16, D32) | [V] |
| shaderClipDistance | **no** | sí | [V] |
| customBorderColor | sí (`VK_EXT_custom_border_color`) | **no** | [V] |
| samplerMipLodBias (portability) | sí (maxSamplerLodBias 126) | **no** | [V] |
| vertex_input_dynamic_state | sí | **no** | [V] |
| extendedDynamicState (1) | sí | sí | [V] |
| EDS3 colorBlendEnable/WriteMask | **no** | — | [V] |
| push_descriptor | sí (maxPushDescriptors 32) | sí (287) | [V] |
| nullDescriptor (robustness2) | sí | **no** | [V] |
| triangleFans | sí | sí (portability subset) | [V] |
| viewportSubPixelBits | **0** | **0** | [V]: el medio píxel NO se puede hacer desplazando el viewport; va en el VS |
| B8G8R8A8_UNORM como vértice | sí (bufferFeatures 0x58) | [S] (Metal tiene `UChar4Normalized_BGRA`) | [V] Fold |
| maxMemoryAllocationCount | 16384 | — | [V]: hace falta un suballocador (hoy 3634 texturas + buffers) |
| maxPushConstantsSize | 256 | 4096 | [V] |
| memory_budget | no está en la lista | sí | [V]: el tope se cuenta en nuestro lado |

Sobre SDL3:
- **SDL3 en Android necesita SDLActivity (Java)** para el vídeo y la superficie de ventana. La única novedad reciente
  ("decouple JNI setup", `getInitSubsystems()`) también vive dentro de SDLActivity [V] (wiki SDL3 README-android y
  discourse.libsdl.org/t/68698).
  `SDL_ClaimWindowForGPUDevice` exige un `SDL_Window`, así que usar SDL_GPU con nuestro NativeActivity (`hasCode=false`)
  obliga a bifurcar SDL o a añadir Java.
- SDL_GPU Vulkan (copia en el scratchpad, `sdl/SDL_gpu_vulkan.c`) [V]:
  - no tiene formatos ETC2 (solo BC y ASTC);
  - no usa LAZILY_ALLOCATED;
  - no tiene modo de dirección BORDER (`borderColor` fijo, comentado "arbitrary, unused").
- `mojoshader_sdlgpu.c` [V]: en `__APPLE__` usa `SDL_GPU_SHADERFORMAT_MSL`, generado por el **perfil `metal` de MojoShader**,
  salvo que se cargue `SDL3_shadercross`. Resultado: en el Mac se probaría OTRO generador de shaders distinto del de Android,
  y la prueba en el Mac dejaría de valer para el Fold.

### 1.2 Tabla de decisión

| Criterio | 1. SDL_GPU + MojoShader sdlgpu | 2. Vulkan propio (+MoltenVK) | 3. Abstracción propia Metal+Vulkan |
|---|---|---|---|
| NativeActivity sin Java | ✗ (SDLActivity o bifurcar SDL) | ✓ `VK_KHR_android_surface` + `ANativeWindow*` de native_app_glue | ✓ |
| Mismo código Mac/Fold | parcial (el backend de SDL cambia por debajo; shaders MSL≠SPIR-V) | **✓ todo menos la WSI (~300 líneas)** | ✗ dos implementaciones, dos traductores de shaders |
| Mismo shader en los dos | ✗ (salvo con shadercross) | **✓ mismo SPIR-V** | ✗ (MSL del perfil metal frente a SPIR-V) |
| Clip distance opcional | ✓ (no se usa) | ✓ (no se usa) | ✓ |
| Control en tiler (load/store, LAZILY, anillos) | parcial (`cycle`=orphaning, load/store sí; LAZILY no) | **✓ total** | ✓, el doble de trabajo |
| ETC2 / EAC | ✗ (solo ASTC) | ✓ | ✓ |
| Bordes D3DTADDRESS_BORDER | ✗ | presets en el perfil común (custom solo en el Fold) | igual |
| Riesgo | bifurcación de SDL, dos caminos de shader | MoltenVK ≠ driver Arm (ver §4); Vulkan es verboso | el más alto: el doble de superficie de bugs |
| Esfuerzo | medio + bifurcación | medio-alto (lo paralelizan los agentes) | alto |

**Recomendación única: opción 2.** Dentro del diseño:
1. El código Vulkan es uno solo. Solo la WSI difiere: `vk_wsi_mac.mm` (CAMetalLayer, `VK_EXT_metal_surface`) y
   `vk_wsi_android.cpp` (ANativeWindow), más el modo offscreen sin WSI para las pruebas.
2. **Perfil común obligatorio**: el dispositivo se crea pidiendo solo funciones que tienen los DOS. Así lo que funciona
   en el Mac no puede depender de algo que el Fold no tiene, y al revés.
   - Prohibido: BC, clipDistance, fillModeNonSolid, multiViewport, robustBufferAccess2, nullDescriptor,
     vertex_input_dynamic_state, EDS2/EDS3, custom border color y mipLodBias.
   - Permitido: Vulkan 1.3 core (dynamicRendering, sync2, timeline, maintenance4), push_descriptor, EDS1, index_type_uint8.
   - Una variable `V9_PROFILE=native` deja usar extras por plataforma, solo para diagnosticar.
3. En el Mac, MoltenVK de Homebrew (ya instalado [V]: molten-vk 1.4.2, vulkan-loader 1.4.363, validation layers 1.4.363,
   spirv-tools, glslang, volk 3.3.0). KosmicKrisp (Vulkan sobre Metal de LunarG/Mesa) queda como segundo ICD para
   contrastar [S]; no es necesario.

---

## 2. Arquitectura (B)

### 2.1 Costura con el motor (no cambia la API D3D9 que el motor ya usa)

El motor llama a `IDirect3DDevice9` (clases no virtuales de `compat/d3d9.h`). `harness2/trace.cpp` define sus métodos
y reenvía al backend por el espacio de nombres `g9::` cuando `g9::Active()` [V]. Se mantiene **esa misma API plana `g9::`**
como contrato. El backend se elige al enlazar: `d3d9_gles.cpp` (GLES) o `vk/*.cpp` (Vulkan), con `-DD3D9_VK` en lugar
de `-DD3D9_GLES`.

Cambios en el contrato (fichero nuevo `h0/vk/g9_api.h`, superconjunto de `gles/d3d9_gles.h`):

```cpp
namespace g9 {
// --- igual que hoy: Init/SetWindow/SurfaceWidth/Height/Active/Info/ReadbackPNG/ReadbackRGBA, TexCreate..., Set*, Draw*, Present
struct InitDesc { int w, h; int wsi; /*0 offscreen, 1 CAMetalLayer*, 2 ANativeWindow* */ void *window; int framesInFlight; };
bool InitEx(const InitDesc &);
// NUEVO: memoria propiedad del backend (adiós a las copias CPU de trace.cpp). mem==nullptr en TexCreate/BufCreate => el backend la gestiona.
void *BufLock(Buf *, UINT off, UINT len, DWORD d3dLockFlags);        // devuelve un puntero escribible (mapeado persistente o anillo)
void  BufUnlock(Buf *);
void *TexLock(Tex *, int face, int level, UINT *rowPitch, UINT *slicePitch, DWORD flags);   // puntero a staging
void  TexUnlock(Tex *, int face, int level);                          // aquí se transcodifica/sube
void  Release(Tex *); void Release(Buf *); void Release(Surf *); void Release(Shader *); void Release(Decl *);  // destrucción diferida al frame seguro
// NUEVO: lo que hoy son stubs "default" en la traza y el motor usa (StretchRect x15, GetRenderTargetData x6, UpdateSurface x1, CreateQuery x10) [V grep gfx_d3d]
void StretchRect(Surf *src, const RECT *sr, Surf *dst, const RECT *dr, DWORD filter);
bool GetRenderTargetData(Surf *rt, void *dst, UINT pitch);            // síncrono (espera fence); se cuenta
void UpdateSurface(Surf *src, const RECT *sr, Surf *dst, const POINT *dp);
struct Query; Query *QueryCreate(int type); void QueryIssue(Query *); bool QueryDone(Query *, bool flush);  // EVENT -> timeline
struct Stats { /* ver 2.8 */ }; const Stats &GetStats(); void ResetFrameStats();
}
```

`trace.cpp` lleva un `#ifdef D3D9_VK`. Con el backend activo: no reserva `mem` en TTex/TVB/TIB, `Lock` devuelve
`g9::BufLock`/`TexLock`, `Unlock` llama a `*Unlock`, `Release` llama a `g9::Release`. El camino GLES sigue igual.
Con esto desaparecen las copias de RAM de todos los recursos estáticos.

### 2.2 Módulos (todos en `native/h0/vk/`, un fichero por dueño)

| Fichero | Responsabilidad |
|---|---|
| `g9_api.h` | contrato público (2.1) |
| `vk_internal.h` | tipos internos compartidos: `Dev`, `Frame`, `Tex`, `Buf`, `Surf`, `Shader`, `Decl`, prototipos entre módulos. Lo fija la oleada 0 y solo lo cambia su dueño (T00) |
| `vk_device.cpp` | instancia (portability_enumeration en el Mac), volk, perfil común, dispositivo, cola, VMA, validación (`V9_VALIDATE=1`) |
| `vk_frame.cpp` | frames en vuelo (F=2 por defecto, `V9_FRAMES`), timeline semaphore, command buffers, cola de destrucción diferida, `WaitFrame(n)` |
| `vk_ring.cpp` | anillos: subida (staging), UBO de constantes, bloques de buffers dinámicos; con topes y espera |
| `vk_buffer.cpp` | VB/IB estáticos y dinámicos, Lock/Unlock, DrawUP/DrawIndexedUP al anillo, conversión de abanicos/listas si hiciera falta |
| `vk_texture.cpp`, `vk_formats.cpp` | imágenes 2D/3D/cubo, tabla D3DFORMAT→VkFormat+swizzle, vistas UNORM/SRGB, subida por staging, mip-drop `V9_MAXTEX` |
| `vk_texcache.cpp` | lector del paquete de texturas transcodificadas (mmap) y política de respaldo |
| `vk_shader.cpp` | MojoShader→SPIR-V, enlace por par VS/PS + tipos de atributo, caché en disco por hash, VkShaderModule |
| `vk_pipeline.cpp` | clave de pipeline, VkPipelineCache persistente, layout único, creación diferida y registro de claves |
| `vk_state.cpp` | traducción de render/sampler states D3D9: estado dinámico + bits de la clave; caché de VkSampler |
| `vk_pass.cpp` | superficies, render targets, depth/stencil, passes con dynamic rendering, load/store, clears, StretchRect, GetRenderTargetData, readback |
| `vk_draw.cpp` | Prepare+Draw: descriptores por push, constantes al anillo, push constants (medio píxel, alpha test), vínculo de VB/IB |
| `vk_budget.h/.cpp` | contabilidad y topes (generaliza `gles/gl_budget.h`), `Stats`, línea de log por frame |
| `vk_wsi_mac.mm`, `vk_wsi_android.cpp`, `vk_wsi_none.cpp` | superficie, swapchain y blit final con letterbox y pre-rotación |
| `patches/mojoshader_profile_spirv.patch` | parche local de MojoShader (como el de GLSL) |
| `tools/` | `pngdiff.py`, `texcache_build` (C++), `shaderbake` (C++), scripts de medición |
| `tests/` | un ejecutable por módulo (offscreen, Mac) |

Terceros vendorizados en `native/third_party/` (copia local, sin instalar nada global):
- VMA (MIT, cabecera)
- volk (MIT; en el Mac puede usarse el de Homebrew)
- astcenc (Apache-2.0)
- etcpak (BSD)

Las rutas se calculan en tiempo de ejecución (regla "nunca rutas absolutas"). Los scripts usan `brew --prefix` y `$HOME`.

### 2.3 Modelo de recursos

**Buffers (memoria unificada en los dos dispositivos):**
- *Estáticos* (sin `D3DUSAGE_DYNAMIC`): se asignan con VMA en memoria DL|HV (Fold type0, Mac type1) y se mapean de forma
  persistente. `Lock` devuelve el puntero mapeado y no hay staging ni copia CPU. Si se re-bloquea un estático que sigue
  en vuelo (raro), se renombra: bloque nuevo, copia del rango no tocado y destrucción diferida. Se cuenta
  (`static_relock_inflight`). Un `D3DLOCK_READONLY` sobre memoria sin caché del Fold es lento, así que se cuenta
  (`readonly_locks`) [S: se espera 0].
- *Dinámicos* (la causa del pico de 2 GB [V NOTAS H1]): cada Buf dinámico tiene un "respaldo" del tamaño `len` sacado de
  un pool por tamaño.
  - `NOOVERWRITE`: se escribe en el respaldo actual (D3D garantiza que no se pisa lo que está en uso).
  - `DISCARD`: se toma otro bloque del pool. El viejo vuelve al pool cuando su frame termina (timeline).
  - Sin flags: si está en vuelo, se renombra igual que con DISCARD y se copia lo no tocado; se cuenta como `sync_lock`.

  Memoria acotada: `len × (bloques que pide el motor por frame) × (F+1)`. Si el pool supera `V9_DYN_MAX_MB`, se espera al
  frame más antiguo en lugar de crecer. Así se eliminan los `glFinish` cada 8 draws.
- *DrawUP / DrawIndexedUP*: se copian al anillo de subida del frame (VB/IB transitorio con offset).
- Índices de 8 bits no hacen falta. I16/I32 son nativos.

**Texturas:**
- Imagen óptima en DEVICE_LOCAL, subida desde el anillo de staging con `vkCmdCopyBufferToImage` antes del primer pass que
  la use (barreras sync2). `TexLock` devuelve memoria del anillo de staging, o un bloque malloc si el nivel es mayor que el
  tope del anillo. Tras la subida no queda copia CPU, salvo en texturas `DYNAMIC`, o si el motor vuelve a bloquear para
  leer (se cuenta).
- Ritmo de subida: `V9_UPLOAD_MB_FRAME` (16 por defecto). Lo que no cabe espera al frame siguiente y mientras se muestra un
  sustituto 1×1. Para las capturas de prueba se fuerza "subir todo antes de capturar".
- Tabla de formatos (perfil común):

| D3DFORMAT | Vulkan | Nota |
|---|---|---|
| A8R8G8B8 (21) | B8G8R8A8_UNORM / _SRGB | sin conversión CPU (hoy se reordena en CPU) |
| X8R8G8B8 (22) | B8G8R8A8 + swizzle A=ONE | |
| R5G6B5 (23) | R5G6B5_UNORM_PACK16 | misma disposición de bits [S comprobar en el test] |
| A1R5G5B5 (25) | A1R5G5B5_UNORM_PACK16 | |
| A4R4G4B4 (26) | A4R4G4B4_UNORM_PACK16 (1.3 core; Fold formatA4R4G4B4=1 [V]) | Mac [S]; si no, CPU → R4G4B4A4 + swizzle |
| A8 / L8 / A8L8 | R8 / R8 / R8G8 + swizzle (como hoy) | |
| V8U8 / Q8W8V8U8 | R8G8_SNORM / R8G8B8A8_SNORM | **corrige** la aproximación sin signo actual |
| R16F…A32B32G32R32F | equivalentes directos | |
| DXT1 | caché → ETC2_R8G8B8 (o R8G8B8A1 si hay alfa de 1 bit) | 4 bpp, mismo tamaño que DXT1 |
| DXT3/DXT5 | caché → ASTC_4x4 (8 bpp); normales DXT5nm → EAC_R11G11 + swizzle | decide la semántica de GfxImage [S] |
| fallo de caché | RGBA8 decodificado en CPU (el `DecodeDXT` actual) + contador `tex_fallback_bytes` | |
| D24S8 / INTZ / D24X8 | Fold D24_UNORM_S8_UINT; Mac D32_SFLOAT_S8_UINT | el bias se escala según el formato (2.4) |
| D16 | D16_UNORM | |

- sRGB: `D3DSAMP_SRGBTEXTURE` es estado del sampler en D3D9. La imagen se crea con `MUTABLE_FORMAT` + lista {UNORM, SRGB},
  hay dos vistas en caché y se elige al vincular.
- `V9_MAXTEX` (512 por defecto, igual que `G9_MAXTEX`, con el que se hicieron las capturas de referencia del Fold [V]).
  Hay que ajustar `minLod` del sampler o la vista base al quitar mips (hoy está pendiente en GLES).

**Render targets y depth/stencil:**
- Backbuffer: imagen color B8G8R8A8 + depth con el tamaño del motor. Se presenta con un blit (pass de triángulo completo)
  a la imagen de swapchain, con letterbox y la rotación de `currentTransform`.
- Los RT de textura, `CreateRenderTarget` y `CreateDepthStencilSurface` son imágenes con los usos `COLOR/DEPTH_ATTACHMENT | SAMPLED`.
- **LAZILY_ALLOCATED** (TRANSIENT_ATTACHMENT, sin SAMPLED) solo para superficies que la traza demuestre que nunca se
  muestrean ni se reanudan entre passes. Al principio, como mucho el depth del backbuffer si el motor no lo lee. Va en una
  lista blanca por evidencia (`V9_TRANSIENT=`).

### 2.4 Estado y pipelines

- Lo que va en estado dinámico (core + EDS1, en el perfil común):
  - viewport y scissor;
  - depth bias (con `depthBiasEnable` siempre TRUE en la clave y valores dinámicos);
  - blend constants;
  - stencil: compare/write mask y reference por cara, test enable, op;
  - cull mode y front face;
  - depth test/write/compare;
  - topología (dentro de la misma clase).
- **Clave del pipeline (lo que no puede ser dinámico):**
  - módulo VS enlazado + módulo PS;
  - disposición de vértices (por stream: stride, por atributo: formato y offset; sin vertex_input_dynamic en el Mac);
  - clase de topología;
  - blend (enable, src/dst/op de color y alfa);
  - máscara de escritura de color;
  - formatos de color y depth del pass;
  - número de muestras.
- `VkPipelineCache` serializado en disco por dispositivo, con `pipelineCacheUUID` en la cabecera (no es portable).
- **Registro de claves portable** (`pipelines.keys`, texto): se graba en el Mac y en el Fold sirve para precompilar en el
  arranque. GPL no tiene fast linking en Mali [V], así que no se usa GPL.
- Creación diferida: en el primer draw que la necesita. Se cuenta `pipelines_created_this_frame` y el tiempo.
- Traducción de detalles D3D9 que ya resuelve el GLES y se conservan:
  - `D3DBLEND_BOTHSRCALPHA`;
  - `SEPARATEALPHABLENDENABLE`;
  - el color de blend factor en BGRA;
  - cull con la inversión de la Y. En Vulkan, con viewport de altura negativa (1.1 core) se emula el +Y arriba de D3D, y
    el sentido de giro se fija una vez para todos los targets, porque en Vulkan la fila 0 es "arriba" igual que en D3D: sin
    el `vpFlip` del GLES.
  - Depth bias: D3D9 da el bias en unidades de profundidad. Con D24, constant = bias·2²⁴ (como hoy). Con D32F en el Mac,
    aproximación por 2²³ y una nota [S].
- Samplers: caché por clave (como `GetSampler`).
  - BORDER: con el borde negro transparente, negro opaco o blanco opaco se usa el preset; con otro color se usa el preset más
    cercano y se registra (`border_nonpreset`).
  - MIPMAPLODBIAS: en el perfil común se ignora y se cuenta. Si aparece en la traza, se añade al parche del shader [S].
  - Anisotropía hasta 16.

### 2.5 Shaders

- `MOJOSHADER_parse("spirv", …)` por bytecode SM3. El enlace VS↔PS lo hace `MOJOSHADER_spirv_link_attributes` sobre copias
  del SPIR-V (tabla de parches `SpirvPatchTable`, `mojoshader_internal.h` [V]). Los tipos de atributo (float/int) se
  parchean según la decl.
  - Referencia de uso en Vulkan: `mojoshader_sdlgpu.c` (se lee como ejemplo, no se enlaza).
- Parche local `patches/mojoshader_profile_spirv.patch` (copia del perfil + patch, `third_party` queda intacto):
  1. **Medio píxel D3D9** en el epílogo del VS: `pos.xy += halfPx.xy * pos.w`, con `halfPx` de push constant.
     `viewportSubPixelBits=0` en los dos [V] impide hacerlo con el viewport.
  2. **Alpha test** al final del PS (D3DRS_ALPHATESTENABLE/FUNC/REF) desde push constant, con la misma lógica que el parche GLSL.
  3. Sin DEPTH_CLIPPING (Vulkan ya es z∈[0,1] como D3D) y sin FLIP_RENDERTARGET (se usa el viewport negativo).
  4. Reasignación de set/binding al layout único (2.6), usando las entradas `samplers[16]`/`array_*` de la tabla de parches.
- D3DCOLOR: atributo `B8G8R8A8_UNORM` nativo (Fold [V], Mac [S]). Si en el Mac no vale, se usa el swizzle del VS como hoy
  (`colorKey`).
- Caché en disco: clave = xxh64(bytecode VS) ⊕ xxh64(bytecode PS) ⊕ firma de tipos de la decl. Valor = SPIR-V ya enlazado.
  Es portable entre el Mac y el Fold: se genera en el Mac (`tools/shaderbake`) y se empaqueta en el APK o con los datos.
- Compilación diferida: el VkShaderModule y el pipeline se crean en el primer uso. `shaderbake` valida los 6159 shaders
  offline con `spirv-val` y creando un pipeline de prueba en MoltenVK.

### 2.6 Descriptores y constantes

- Un solo `VkPipelineLayout` para todo: set 0 con **push descriptors**.
  - b0 = UBO de constantes del VS (float4 + int4 + bool);
  - b1 = UBO del PS;
  - b2..b17 = 16 samplers del PS;
  - b18..b21 = 4 samplers del VS.

  Son 22 entradas, menos que maxPushDescriptors=32 [V].
- Push constants (≤ 256 B del Fold): `halfPx`, `alphaFunc`, `alphaRef` y un margen.
- Constantes: los `SetVS/PSConstF/I/B` escriben en un espejo CPU (256 VS, 224 PS registros) con un rango sucio. En el draw
  se copia solo el rango que el shader usa (de `parseData->uniforms`) al anillo UBO del frame y se pasa el offset por push
  descriptor. Si nada cambió desde el draw anterior con el mismo shader, se reutiliza el offset.
- Ranura sin textura: textura 1×1 negra propia (no hay nullDescriptor en el Mac [V]).

### 2.7 Sincronización y frames en vuelo

- Un `VkQueue` gráfico. F frames en vuelo (2; 3 como opción), con un único timeline semaphore donde el valor = número de frame.
- `BeginFrame`: espera `timeline ≥ frame-F`, recicla los anillos, los bloques dinámicos, el staging y la cola de destrucción
  de ese frame.
- Si un anillo se llena a mitad de frame: submit parcial + espera al frame más antiguo (nunca crece sin tope). Se cuenta `ring_stalls`.
- Passes: dynamic rendering. El pass se abre de forma perezosa en el primer draw o clear después de cambiar de target.
  - Un `Clear` completo antes del primer draw se convierte en `loadOp=CLEAR` (importante en tiler); si no, `LOAD`.
  - `storeOp=STORE` salvo en el depth del backbuffer en `Present`, que es `DONT_CARE`.
  - Contadores: `passes/frame`, `loads/frame`.
- Barreras con sync2, con seguimiento del layout por subrecurso (nivel/cara). Las subidas se agrupan antes del primer pass del frame.
- `Present`: blit a la swapchain y `vkQueuePresentKHR` (FIFO, 3 imágenes). En offscreen, solo submit.
  - OUT_OF_DATE/SUBOPTIMAL o pliegue/despliegue: se recrea la swapchain.
  - `APP_CMD_TERM_WINDOW`: se destruye la superficie, como hace hoy `SetWindow(nullptr)`.

### 2.8 Presupuesto de memoria, topes y contadores

`vk_budget` sustituye a `gl_budget.h`: misma interfaz `Add/Report`, más categorías y por frame.

- Por categoría (bytes y número): textura, buffer estático, pool dinámico, anillo de subida, anillo UBO, RT, depth,
  transitorio LAZILY, staging, VkPipeline, VkShaderModule.
- Por frame:
  - `upload_bytes` (la meta es ≈1 MB/frame en H4 [V NOTAS H1]);
  - `dyn_bytes_written`, `ring_stalls`, `passes`, `draws`, `pipelines_created`;
  - `tex_fallback_bytes`, `readonly_locks`, `sync_locks`;
  - `cpu_ms_record`, `gpu_ms` (timestamp queries; Mali y MoltenVK los tienen [S]).
- Topes por entorno, iguales en el Mac y el Fold:
  - `V9_MAX_MB` (total, 400 por defecto, el presupuesto Graphics del Fold);
  - `V9_RESMAX_MB` (por recurso, 32: el pendiente del analista "16 MB/textura, 32 MB buffers" [V NOTAS]);
  - `V9_DYN_MAX_MB` (64);
  - `V9_UPLOAD_MB_FRAME` (16);
  - `V9_UPLOAD_MB_S` (abortar si la subida sostenida pasa de 200 MB/s [V NOTAS]).
- Al superar un tope: informe y abort, como hoy. El guardián `memguard.cpp` (RSS) se mantiene.
- Línea `[v9] f=N up=… dyn=… tot=… stalls=… passes=… ms=…` cada 60 frames, y CSV con `V9_CSV=`.

### 2.9 Ventana y presentación

- **Mac**:
  - `vk_wsi_none.cpp` (offscreen: la usan todas las pruebas y capturas; `ReadbackPNG` copia el backbuffer a un buffer y
    escribe el PNG con el código actual).
  - `vk_wsi_mac.mm` (NSWindow + NSView con `CAMetalLayer`, `VK_EXT_metal_surface`, bucle de eventos mínimo; modo
    `P3_WINDOW=1`, solo para jugar o mirar).
  - La instancia activa `VK_KHR_portability_enumeration`.
  - Para ejecutar se exportan `VK_ICD_FILENAMES` y `VK_LAYER_PATH` calculados con `brew --prefix`.
- **Android**: `vk_wsi_android.cpp` con `VK_KHR_android_surface` sobre el `ANativeWindow*` que ya recibe
  `bo1_engine_main` [V main2.cpp].
  - `preTransform = currentTransform`, y la rotación se hace en el blit final (evita la composición extra del SurfaceFlinger).
  - El backbuffer es fijo y se hace letterbox, como hoy.
  - Se enlaza `-lvulkan` del NDK, o volk sin enlazar.

---

## 3. Troceo en tareas (C)

Reglas para todas las tareas:
- Cada tarea es dueña de SUS ficheros (columna "Toca") y no edita los de otra. `vk_internal.h` y `g9_api.h` son de T00; si
  hace falta un cambio, se pide a T00 o al coordinador.
- Todo se prueba en el Mac:
  - offscreen con MoltenVK;
  - `V9_VALIDATE=1` (validation layers) con **0 errores de validación** como condición general de aceptación;
  - `-fsanitize=address` en los tests unitarios.
- Prohibido adb o el Fold salvo en T17/T18 (con guardián).
- Imagen de referencia: PNGs del Fold con GLES en `h0/gles/out_fold/`:
  - `frame.png` (P4);
  - `menu_popup_restart_warning.png` (P5);
  - `h4_expo_0.0625.png` y `h4_unlit_spawn.png` (H4).

  La comparación genérica la hace `pngdiff.py` (T01). `check_png.py` es la prueba exacta del marco P4.

### Oleada 0 — base (secuencial, 1 agente, ~1 tanda)

**T00 — Contrato, esqueleto y dispositivo**
- Entrada: este documento, `gles/d3d9_gles.h`, `harness2/trace.cpp` (solo lectura).
- Salida:
  - `vk/g9_api.h`, `vk/vk_internal.h` (todos los tipos y prototipos entre módulos de §2.2, con comentarios de propiedad);
  - un stub `.cpp` por módulo que compila y enlaza;
  - `vk/vk_device.cpp` real (instancia, perfil común con informe de qué falta, volk, VMA, validación);
  - `vk/vk_frame.cpp` mínimo (1 cmd buffer, timeline);
  - `vk/vk_wsi_none.cpp`;
  - `vk/build_vk.sh` (lib estática `libv9.a` para mac|ndk, y tests);
  - `vk/tests/t_clear.cpp`;
  - vendorización en `third_party/` de VMA y volk, con la versión anotada.
- Toca: `native/h0/vk/**` (lo crea), `native/third_party/{vma,volk}`.
- Aceptación:
  1. `vk/tests/t_clear` (Mac) escribe un PNG 1280×720 de un clear (255,0,0). `pngdiff --exact` contra un PNG sintético da 0 píxeles distintos.
  2. Imprime el informe del perfil común: todas las funciones requeridas presentes en MoltenVK.
  3. Validación con 0 errores.
  4. `build_vk.sh ndk` compila `libv9.a` para arm64-android (sin ejecutar).

#### T00 -- Resultado y decisiones de ejecucion (2026-11-16, ejecutor T00)

Hecho en `native/h0/vk/`: `g9_api.h`, `vk_internal.h`, `vk_budget.h` (provisional), un `.cpp` por modulo (stubs salvo `vk_device`,
`vk_frame`, `vk_wsi_none`, `vk_budget` provisional), `build_vk.sh`, `run_vk.sh`, `tests/t_clear.cpp`, `tests/verify_png.py`; y
`native/third_party/{volk,vma}` con VERSION.txt. Decisiones / correcciones al documento (no se borra nada de lo anterior):
1. **CORRECCION a la linea 88**: el `volk 3.3.0` de Homebrew NO es el meta-loader de Vulkan: es la libreria DSP de GNU Radio. Se ha
   VENDORIZADO el volk de zeux (master, VOLK_HEADER_VERSION 368, MIT) en `third_party/volk` y VMA 3.5.0 en `third_party/vma` (descargados de GitHub).
   Los demas paquetes de Homebrew (molten-vk 1.4.2, vulkan-loader, headers 1.4.363, validation layers, glslang, spirv-tools) si estan.
2. **Version del dispositivo**: la instancia se crea con `apiVersion=1.3` y MoltenVK devuelve `Vulkan 1.3.357` (el doc decia 1.4.357 en
   `vulkaninfo`; ahi la app pedia 1.4). Irrelevante: el perfil comun es 1.3 core. Se exige loader >= 1.3.
3. **Portability subset**: en el Mac se activa `VK_KHR_portability_subset` con TODAS sus caracteristicas soportadas (triangleFans incluido),
   y la instancia lleva `VK_KHR_portability_enumeration`. Requiere `VK_ENABLE_BETA_EXTENSIONS` (esta en `build_vk.sh`).
4. **Cabeceras del NDK 28 son 1.3.275**: se usan los nombres `*_KHR/_EXT` para push descriptor e index_type_uint8 (existen en las dos
   versiones). `build_vk.sh ndk` compila `libv9.a` para aarch64-android26 (verificado, no ejecutado). Por defecto WSI=none tambien en ndk;
   T08b anade `vk_wsi_android.cpp` y se activa con `WSI=android`.
5. **Superficie antes de la cola**: para elegir una familia de cola con presentacion hace falta la surface, asi que `DevInit` llama a
   `WsiCreateSurface(instance, desc)` ANTES de elegir cola/crear dispositivo, y `WsiInit` (despues) solo crea la swapchain. Contrato WSI
   (T08a/T08b, ver `vk_internal.h`): `WsiInstanceExtensions`, `WsiCreateSurface`, `WsiInit`, `WsiShutdown`, `WsiSetWindow`, `WsiWidth/Height`,
   `WsiAcquire(PresentTarget*)`, `WsiPresent`. Flujo de `FrameEnd`: `PassFlush` -> `PassBackbufferForPresent(&src)` (T07) -> `WsiAcquire` ->
   `PresentRecord(cmd, src, target)` (vk_present.cpp, T08a) -> submit con wait/signal de los semaforos del target -> `WsiPresent`.
   Si no hay backbuffer o no hay swapchain: solo submit.
6. **`g9::GetStats/ResetFrameStats`** viven en `vk_budget.cpp` (T09), no en vk_frame. La forma de `g9::Stats` queda fijada en `g9_api.h`.
   `vk_budget.h` (interfaz `v9b::Add/S`) es provisional: T09 puede ampliarla sin romper las firmas.
7. **Reparto de funciones `g9::` por modulo**: tabla al principio de `g9_api.h`. `SetTexture/SetVS/PS/Decl/Stream/Indices/Const*` y `DeclCreate`
   van a `vk_draw.cpp` (T11); `SetRS/SetSampler/SetViewport/SetScissor` a `vk_state.cpp` (T06, mirror `v9::State()`); `ShaderCreate` a vk_shader.
   Los stubs de T00 ya implementan lo trivial (mirror de estado, guardar decl/bytecode) para que `libv9.a` enlace completa desde hoy.
8. **Extensibilidad de los tipos**: `g9::Buf/Tex/Surf/Shader/Decl` se definen en `vk_internal.h` con campos comunes y un `void *impl`
   para estado propio; los duenos NO editan `vk_internal.h` (piden el cambio a T00).
9. **Build**: el test enlaza `-lz` (macOS) solo para escribir el PNG; `libv9.a` no depende de zlib. Para ejecutar en el Mac usar `vk/run_vk.sh <binario>`
   (exporta VK_ICD_FILENAMES, VK_LAYER_PATH, DYLD_FALLBACK_LIBRARY_PATH con `brew --prefix` y V9_VALIDATE=1). Sin `DYLD_FALLBACK_LIBRARY_PATH` volk no
   encuentra `libvulkan.dylib` de /opt/homebrew/lib.
10. **Criterio 1 (`pngdiff --exact`)**: pngdiff es de T01 y aun no existe. T00 lo cubre con la comparacion exacta dentro de `t_clear` (0 pixeles distintos
    contra la imagen sintetica) y con `tests/verify_png.py` (decodificador independiente, solo stdlib). Cuando exista T01, repetir con pngdiff.

### Oleada 1 — módulos en paralelo (dependen solo de T00; 11 agentes)

**T01 — Herramientas de imagen y medida**
- Salida:
  - `vk/tools/pngdiff.py`, que reutiliza el `load()` de `check_png.py`. Calcula PSNR, error medio absoluto, % de píxeles con
    |Δ|>N, caja del mayor error, mapa de diferencias en PNG y modo `--exact`.
  - `vk/tools/run_mac.sh`: entorno de MoltenVK, validación y ejecución de p3 con `BACKEND=vk`.
  - `vk/tools/csvsum.py`: resumen de las líneas `[v9]`.
- Toca: `vk/tools/{pngdiff.py,run_mac.sh,csvsum.py}`.
- Aceptación: `pngdiff frame.png frame.png` → PSNR=inf y 0 %. Contra una copia con un rectángulo alterado detecta la caja
  exacta. Prueba en `vk/tools/test_pngdiff.sh`.

**T02 — Anillos y buffers**
- Salida: `vk/vk_ring.cpp`, `vk/vk_buffer.cpp`, `vk/tests/t_buffers.cpp`.
- Toca: esos 3 ficheros.
- Prueba sintética del patrón del motor, 300 frames × 1948 locks NOOVERWRITE sobre un IB dinámico de 2 MB + DISCARD al dar
  la vuelta. Cada draw pinta un triángulo con índices recién escritos y se lee de vuelta.
- Aceptación:
  1. La imagen coincide exacta (`--exact`) con la esperada.
  2. Memoria máxima del pool dinámico ≤ 3 × 2 MB × (discards/frame + 1).
  3. `upload/dyn_bytes_written` por frame = bytes escritos de verdad (±0).
  4. `ring_stalls=0` con F=2 y tamaños por defecto; al forzar anillos pequeños, stalls>0 sin errores de validación ni corrupción.
  5. DrawUP de 64 KB.

**T03 — Texturas y formatos**
- Salida: `vk/vk_texture.cpp`, `vk/vk_formats.cpp`, `vk/tests/t_textures.cpp`.
- Toca: esos ficheros.
- Aceptación, por cada D3DFORMAT de la tabla 2.3 (2D, cubo y 3D, con mips):
  1. Un quad que muestrea con point sampling se lee de vuelta. Coincide EXACTO con la decodificación CPU de referencia
     (formatos sin compresión) y PSNR≥40 dB (DXT por el respaldo RGBA8).
  2. sRGB on/off da los dos valores esperados.
  3. Bytes contabilizados = tamaño nativo del formato.
  4. Mip-drop `V9_MAXTEX=512` correcto (minLod).

**T04 — Transcodificación offline y caché de texturas**
- Salida:
  - `vk/tools/texcache_build/` (C++; astcenc + etcpak vendorizados en `third_party/`).
  - `vk/vk_texcache.cpp` (lector mmap del paquete: índice ordenado por xxh64 de los bytes DXT del nivel + formato + tamaño).
  - Modo de grabación `V9_TEXREC=dir`, que vuelca cada nivel DXT único durante una ejecución en el Mac.
- Toca: esos ficheros y `third_party/{astcenc,etcpak,xxhash}`.
- Aceptación:
  1. Paquete de zombie_pentagon + zonas base construido en el Mac.
  2. PSNR medio ≥ 36 dB frente a la decodificación DXT (por formato, con informe) y ninguna textura < 30 dB.
  3. Tamaño en GPU ≤ 0,35 × el RGBA8 equivalente (hoy 266 MB RGBA8 [V NOTAS]).
  4. Tasa de acierto ≥ 99 % en una ejecución H4 (la mide T14).
  5. Lectura ≤ 2 ms por cada 100 texturas en el M1.
- Decisión que debe documentar con datos: ASTC 4×4 frente a ETC2 en DXT5, y detección de normales.

**T05 — Shaders SPIR-V y caché**
- Salida:
  - `vk/patches/mojoshader_profile_spirv.patch` (medio píxel, alpha test, bindings §2.6).
  - `vk/build_mojoshader_vk.sh`.
  - `vk/vk_shader.cpp`.
  - `vk/tools/shaderbake/`: lee los 6159 programas volcados con `H0_SHADER_DIR` (método H2 [V NOTAS]), los traduce, los
    valida y crea un pipeline de prueba.
- Toca: esos ficheros.
- Aceptación:
  1. 6159/6159 pasan `spirv-val`.
  2. 6159/6159 crean VkShaderModule y un pipeline de prueba en MoltenVK sin errores de validación.
  3. Segunda ejecución: 100 % de acierto de caché y tiempo de traducción ≈0.
  4. Test de 1 VS+PS conocido (el del marco P4) con alpha test (cada D3DCMP) y medio píxel. Un rectángulo en (100,100)-(400,300)
     tiene los bordes exactos (±0 px) en la lectura.

**T06 — Estado, samplers y pipelines**
- Salida: `vk/vk_state.cpp`, `vk/vk_pipeline.cpp`, `vk/tests/t_state.cpp`.
- Toca: esos ficheros.
- Aceptación:
  1. Matriz de pruebas: blend (todas las D3DBLEND y ops), cull CW/CCW/NONE en el backbuffer y en un RT de textura, stencil
     a dos caras, depth func, color write mask, depth bias, scissor.
  2. Cada caso se compara EXACTO con una imagen generada por un rasterizador de referencia en CPU para quads alineados
     (sencillo y determinista).
  3. VkPipelineCache en disco: segunda ejecución con 0 compilaciones nuevas ("cache hit" según `VK_EXT_pipeline_creation_feedback`).
  4. `pipelines.keys` se escribe y se recarga.

**T07 — Passes, render targets y lectura**
- Salida: `vk/vk_pass.cpp` (superficies, dynamic rendering perezoso, clears con loadOp, StretchRect, GetRenderTargetData,
  UpdateSurface, ReadbackPNG/RGBA), `vk/tests/t_pass.cpp`.
- Toca: esos ficheros.
- Aceptación:
  1. Render a textura y su muestreo.
  2. Las 6 caras de un cubo.
  3. Pass solo de depth y su muestreo (INTZ).
  4. Clear con rects.
  5. StretchRect con escalado lineal y point.
  6. GetRenderTargetData exacto.
  7. Contador `passes` = número esperado en un guion de 5 cambios de target.
  8. Un Clear completo antes del primer draw produce loadOp=CLEAR (comprobado por un contador interno).

**T08a — WSI Mac (ventana)**
- Salida: `vk/vk_wsi_mac.mm` y el blit de presentación compartido `vk/vk_present.cpp` (letterbox + rotación, lo usa también T08b).
- Toca: esos 2 ficheros.
- Aceptación:
  1. `vk/tests/t_window` abre una ventana, presenta 600 frames de un patrón animado y los cierra sin errores de validación.
  2. Redimensionar la ventana recrea la swapchain.
  3. Tiempo de frame registrado.
  4. `--shot` lee la imagen de swapchain, y el letterbox coincide con el cálculo (pngdiff exacto en las barras).

**T08b — WSI Android (sin Fold)**
- Salida: `vk/vk_wsi_android.cpp` (superficie, swapchain, `currentTransform`, recreación, pérdida de ventana).
- Toca: ese fichero.
- Prueba sin Fold: en el **emulador de Android del SDK**. Ya está la imagen `android-37.2 google_apis_playstore_ps16k arm64-v8a` [V];
  la AVD se crea en `~/.android/avd`, en el usuario. La GPU del emulador es Vulkan vía host o gfxstream [S].
- Aceptación:
  1. Un APK mínimo `vk/tests/android_min/` (NativeActivity sin Java, como nativeapp) presenta un patrón 300 frames en el
     emulador. `adb -e` (EMULADOR, nunca `-s` del Fold) + `screencap` → pngdiff contra el patrón.
  2. Rotación del emulador → recreación de la swapchain sin crash.
  3. Si el emulador no da Vulkan: aceptación degradada a "compila, enlaza y pasa `readelf -d` (NEEDED libvulkan.so o ninguno con volk)".

**T09 — Presupuesto y contadores**
- Salida: `vk/vk_budget.h`, `vk/vk_budget.cpp`, `vk/tests/t_budget.cpp` (como `gles/test_budget.cpp`).
- Toca: esos ficheros.
- Aceptación:
  1. Los tests de tope total, tope por recurso y ritmo (MB/s) devuelven los códigos esperados.
  2. El CSV tiene las columnas documentadas.
  3. El coste por `Add` es < 50 ns en el M1.

**T10 — Índice estático del mundo y culling (sin backend nuevo: con TRACE)**
- Salida:
  - Construir al cargar un IB estático con `g_worldDraw->indices`.
  - Variante de `R_DrawBspTris` que dibuja desde él con `baseIndex = tris->baseIndex`, sin `R_SetIndexData` [V r_draw_bsp.cpp:370].
  - Culling por frustum (AABB de las superficies) en el camino H4.
- Toca: `harness2/world_h4.cpp`, `harness2/world_h4.h` y un override nuevo `harness2/bsp_static.cpp`. Preferible a editar
  `zdec/src/gfx_d3d/r_draw_bsp.cpp`; si fuera imprescindible, solo T10 lo toca y se hace commit en la rama android-arm64,
  sin atribución de IA.
- Aceptación en el Mac con `harness2/h4mac.sh` (TRACE):
  1. Línea `[H1]` con locks del IB dinámico del mundo 1948 → ≤ 10 por frame, y MB marcados ≈0 para el mundo.
  2. Draws por frame con la cámara de referencia: se informa la reducción por culling (esperado < 50 % del total).
  3. La traza de llamadas Draw* sin culling tiene los mismos (prims, vs, ps, tex0) que antes, en multiconjunto: prueba de equivalencia.

### Integración tras la Oleada 1 (2026-11-16, integrador)

Resultado de la Oleada 1: T01, T02, T03, T04, T05, T07, T08a, T09 y T10 aceptadas; T06 y T08b suspendidas (ver 1 y 2). El integrador es el
único que ha tocado `vk_internal.h`, `g9_api.h`, `build_vk.sh`, `vk_device.cpp` y `vk_frame.cpp` (más un comentario de `vk_state.cpp:37`).
Las firmas existentes no cambian: solo se AÑADEN declaraciones (redeclaraciones idénticas a las locales que ya tenían los módulos/tests).
[V] = verificado en el Mac en esta integración; [S] = supuesto.

**Decisiones sobre los `contractChangesNeeded`** (A = aceptado, Aj = aceptado con ajuste, R = rechazado):

1. **T06, criterio 3** (0 compilaciones nuevas según `pipeline_creation_feedback`): imposible en MoltenVK (nunca marca
   `APPLICATION_PIPELINE_CACHE_HIT`; `MTLRenderPipelineState` se recompila siempre). Se ACEPTA en el Mac el criterio sustituto medido:
   2ª ejecución precalentada con `pipelines.keys` ⇒ 0 pipelines nuevos en las escenas, `spirvToMSL=0` y caché de disco leída y validada
   [V: 316/316 precalentados, 0 creados en escenas]. El criterio literal queda para el Fold (T17) [S].
2. **T08b**: el único bloqueo es que la ronda prohibía todo `adb`; criterios 1 y 2 exigen el EMULADOR (nunca el Fold). Queda pendiente de
   autorizar `adb` SOLO sobre `emulator-5580` (`tests/android_min/run_emulator.sh` ya rechaza otros seriales). Datos nuevos para T08b/T15:
   `avdmanager` deja la imagen android-37.2 con `target=android-0` y `hw.gpu.enabled=no` (corregir `config.ini` a mano); Vulkan 1.3 solo
   con `-gpu swangle_indirect` (SwiftShader); con `-gpu host` el guest ve 1.1.323 (insuficiente).
   **Corrección pendiente (la hace quien edite `vk_wsi_android.cpp` después)**: `CreateSwapchain` devuelve false SIN `w.failed=true` (ni
   `w.failWait`) en tres rutas: líneas ~80 (QueryCaps), ~88 (sin B8G8R8A8/R8G8B8A8 UNORM) y ~94 (sin TRANSFER_DST) ⇒ `WsiAcquire` repite
   `vkDeviceWaitIdle` + recreación + log en cada frame. Además, el blit de `vk_present` es un draw (COLOR_ATTACHMENT): exigir TRANSFER_DST
   sobra salvo que se quiera; revisar.
3. **`g9::Shutdown`** (T02/T05/T06/T07/T08a) — A. Nuevo `Teardown()` en `vk_device.cpp`, usado por `Shutdown` y por TODAS las rutas de
   error de `InitEx`. Orden: `PassFlush` (cierra el rendering abierto) → `WaitIdle` → `PipelineShutdown` (guarda VkPipelineCache +
   pipelines.keys, destruye pipelines y samplers) → `ShaderShutdown` → `PassShutdown` (backbuffer) → `WsiShutdown` → `PresentShutdown` →
   `TexCacheClose` → `FrameShutdown` (cola diferida + anillos; `RingShutdown` ya llama a `BufPoolShutdown`) → `DevShutdown`. Todas las
   `*Shutdown` son idempotentes, así que los tests que las llaman a mano siguen igual [V: los 11 tests]. `g9::Shutdown` doble = no-op [V].
   `FrameInit` ya no deja pools/timeline sin liberar si falla `RingInit`.
4. **`InitEx` llama a `PassSetBackbufferSize(d.w, d.h)`** (T07) — A [V: InitDesc 320x200 ⇒ backbuffer 320x200].
5. **Cuatro funciones de `vk_pass.cpp`** (T07) — A: `PassSetBackbufferSize`, `PassShutdown`, `PassSetDepthOnly` declaradas en
   `vk_internal.h`; `PassDebugCounters` solo con DECLARACIÓN ADELANTADA + `PassDebug()` (la definición sigue en `vk_pass.cpp` y su copia en
   `t_pass.cpp`; cuando el dueño de T07 vuelva a tocarlos, mover el struct a `vk_internal.h` y borrar las copias). Pass solo de depth:
   `SetRenderTarget(0,nullptr)` sigue ignorado (semántica D3D9); quien quiera depth-only llama a `PassSetDepthOnly` (lo decide T12).
6. **`PresentShutdown`, `PresentLayout`** (T08a) — A, declaradas; `WsiSwapchainGen/WsiFrameStats` declaradas como diagnóstico SOLO Mac.
   `PresentRecord` tolera `layoutBefore=UNDEFINED` y debe leer `src.layout` (hoy `TRANSFER_SRC_OPTIMAL`) — documentado.
7. **`VK_KHR_swapchain` sin surface inicial** (T08a) — Aj: se activa si hay surface **o** si `InitDesc.wsi != WSI_NONE` (Android puede
   arrancar con `window=nullptr` y llegar la ventana por `SetWindow`; antes `vkCreateSwapchainKHR` habría sido un puntero nulo de volk).
   Con `WSI_NONE` no se activa (offscreen puro). La comprobación de presentación de la cola sin surface inicial es [S].
8. **`vk_frame` llama a `v9b::EndFrame(steady_clock)` antes de `ResetFrameStats`** (T09) — A [V: línea `[v9] f=60…300` en t_buffers y
   t_integ; `csvsum.py` la resume con las 8 claves]. `cpu_ms_record` y `gpu_ms` siguen sin rellenar (ms=0.00).
9. **MojoShader en `build_vk.sh`** (T05) — Aj: `build_vk.sh` construye `build_mojoshader_vk.sh` (en `<salida>/ms`, solo si falta o el parche
   es más nuevo) y **mete sus .o dentro de `libv9.a`**, en vez de añadir `libmojoshader_vk.a` a cada enlace. Motivo: `g9::Shutdown` llama a
   `ShaderShutdown`, que arrastra `vk_shader.o` a TODO binario (incluidos `t_window.sh` y `android_min/build.sh`, que enlazan libv9.a a su
   manera y no son del integrador). Riesgo para T12: el harness con `BACKEND=vk` NO debe enlazar además la MojoShader de GLES
   (`gles/out_*/ms/libmojoshader.a`): símbolos `MOJOSHADER_*` duplicados. Nuevo `V9_OUT=dir` para compilar fuera de `out_<t>` compartido.
10. **Formato de textura DXT decidido antes de crear la imagen** (T03/T04) — A, solución elegida: **creación perezosa** con
    `v9::TexMaterialize(Tex*)` (declarada; la implementa T03 en la Oleada 2). TexCreate de DXT deja `image=VK_NULL_HANDLE`; TexLock da
    memoria CPU; la imagen se crea cuando todos los (cara,nivel) conservados se han desbloqueado o en el primer uso (vk_draw antes de
    `PassTransitionForSample`, SurfFromTex, StretchRect/UpdateSurface). Consulta por (cara,nivel) con `v9tc::HashLevel`; todos aciertan con
    el mismo formato ⇒ ese formato; alguno falla ⇒ RGBA8 para todos. Re-lock de una DXT ya en ASTC que falle ⇒ se recrea una vez en RGBA8.
    Descartado: decidir en TexCreate (no hay bytes en CreateTexture; no hay identidad estable de textura para la caché) y "pista de formato"
    en TexCreate (cambia `g9_api.h` y trace.cpp no la conoce).
11. **Tabla 2.3: DXT1 → ASTC_4x4 (8 bpp) en vez de ETC2, y RGBA8 sin pérdida para las cadenas que no llegan a 30 dB** (T04) — A, con los
    datos de T04 reproducidos por su verificador: ETC2 en DXT1 da 36,3 dB de media, 540 niveles < 30 dB, mínimo 11,9 dB; ASTC_4x4 da
    72,0 dB. Paquete final (`T04b/rep3.txt`): 64,14 dB de media por nivel, mínimo 30,05 dB, 0 niveles < 30 dB; 11 cadenas (60 niveles,
    144 716 B) en R8G8B8A8_UNORM; tamaño 53,8 MB frente a 214,6 MB RGBA8 = **0,251** (criterio ≤ 0,35). El coste (DXT1 ocupa el doble que
    con ETC2) entra de sobra en el criterio. La fila de normales → EAC_R11G11 se retira por defecto (ASTC ya da > 30 dB; `--normals eac`
    queda como opción de la herramienta). Consecuencia en `DevInit`: ETC2/EAC pasan a OPCIONALES en el informe de perfil y
    `textureCompressionETC2` solo se activa si existe. Aviso: el suelo de 30 dB tiene 0,05 dB de margen y depende del decodificador de
    referencia (bcdec); con otro decodificador un nivel 4x4 DXT3 da 29,98 dB. Tabla 2.3 corregida (sustituye a las filas DXT1/DXT3/DXT5):

    | D3DFORMAT | Vulkan | Nota |
    |---|---|---|
    | DXT1/DXT3/DXT5 | caché → ASTC_4x4_UNORM (8 bpp; vista _SRGB con MUTABLE_FORMAT) | 72 dB DXT1; ETC2 descartado |
    | DXT1/3/5 (11 cadenas < 30 dB en ASTC) | caché → R8G8B8A8_UNORM sin pérdida | 144 KB en total |
    | fallo de caché en cualquier nivel | RGBA8 decodificado en CPU para TODA la textura + `tex_fallback_bytes` | un formato por imagen |

12. **Hook `BufMarkUsed(g9::Buf*)`** (T02) — A: declarado en `vk_internal.h`; lo llama vk_draw (T11) por cada VB/IB ligado y lo implementa
    T02 (marca `LastSubmitValue()+1`; el relock de estáticos/dinámicos sin flags solo renombra si `TimelineDone()` < marca). Debe entrar
    en la Oleada 2 a la vez que T11 (sin definición, T11 no enlazaría).
13. **Subidas agrupadas sin partir el pass** (T03 pedía `TexFlushPending`) — Aj: en su lugar `v9::FrameUploadCmd()` en `vk_frame.cpp`: cmd de
    subidas perezoso que se envía ANTES que `FrameCmd()` en el mismo submit (las barreras valen por orden de envío). Regla: solo para
    subrecursos que FrameCmd aún no haya usado en este submit; si ya se usaron, copia en FrameCmd tras PassFlush. [V: t_integ graba primero
    en FrameCmd y luego en FrameUploadCmd y el resultado final es el de FrameCmd ⇒ el de subidas va antes]. T03 lo adopta en la Oleada 2.
14. **Comentarios**: `vk_internal.h` `DepthBiasScale` decía 2^23 en D32F; el valor real es 2^24 (exacto con z en [0,5,1), menor con z<0,5)
    — corregido. `vk_state.cpp:37` decía que con z<0,5 el bias "sale más grande": sale MÁS PEQUEÑO (la mitad por octava) — corregido.
    `topoClass` pasa a 0..5 con topología ESTÁTICA (T06, para quitar 308 avisos de MoltenVK) — A, documentado. `RingAlloc_` devuelve
    false si `size` > SECTOR por frame (no el total) y el stall reinicia el sector — documentado; RING_UPLOAD ya suma `upload_bytes`.
    `halfPx`: la fórmula es `(1/vk.width, 1/vk.height)` con el viewport Vulkan CON SIGNO; T06 usa altura negativa ⇒ (+1/W, −1/H); T05 midió
    (+1/W, +1/H) con viewport positivo: no hay contradicción. Con viewport negativo es [S] hasta T11.
15. **Otros, aceptados como documentación**: `Tex::layout[face*levels+level]` en niveles D3D, mip Vulkan = level − firstLevel; mip-drop sin
    minLod (lod 0 = primer nivel conservado; `MAXMIPLEVEL` se resta `firstLevel` en T11); `TexLevelBytes`/`TexConvertLevel` declaradas;
    el WSI es dueño de `g.surface`; `ShaderShutdown` declarada; `PipelineKey.colorFmt/depthFmt` con `g.colorFmt/g.depthFmt` (tokens
    portables). TexCacheHit.fmt ∈ {ASTC_4x4_UNORM, R8G8B8A8_UNORM}.
16. **Rechazados / aplazados**: `MIRROR_CLAMP_TO_EDGE` para `D3DTADDRESS_MIRRORONCE` — R por ahora (pide `samplerMirrorClampToEdge` fuera
    del perfil común; se queda MIRRORED_REPEAT salvo que la traza muestre su uso). `VK_EXT_swapchain_maintenance1` — R (no garantizada en
    el emulador). `TexCacheRecord` con texId/semántica — R (no hace falta con el diseño por defecto). `-landroid` en `build_vk.sh` — no
    aplica (build_vk no enlaza tests en ndk); lo pone el enlace final (android_min ya lo hace; T12 igual).

**Verificación de la integración (Mac M1, árbol copiado en el scratchpad, MoltenVK 1.4.2 + validación)** [V]: compila `libv9.a` mac
(WSI none y mac) y ndk (WSI none y android) y el APK `android_min`; pasan t_clear, t_buffers default/small, t_textures, t_pass, t_state
(1ª, 2ª con 316 claves y --xdev), t_budget, t_texcache (pkg3 + rec3), t_present, t_window (600 frames, redimensionado, letterbox OK),
test_pngdiff.sh, shaderbake/accept.sh (T05) y el H4 de T10 en TRACE; 0 líneas `VALIDATION ERROR` en todos los logs. Prueba propia de
integración (fuera del proyecto): backbuffer de InitDesc, orden de FrameUploadCmd, `pipeline_cache_*.bin` escrito por `g9::Shutdown`,
Shutdown idempotente, 0 errores de validación contando el cierre.

**Pendiente antes/durante la Oleada 2** (T11 draw, T12 harness): ver la lista del informe de integración; lo bloqueante es
`TexMaterialize` (T03b), `BufMarkUsed` (T02b), los fallos de `v9b::Add` (bajas con bytes==0 o n por defecto desbordan/incrementan; los
llamadores ignoran el retorno 1), liberar en Shutdown los Tex/Surf vivos que el motor no haya liberado (VMA comprueba con assert las asignaciones
vivas al destruir el asignador [S: no probado con el motor]), y no enlazar dos MojoShader en el harness.


### Oleada 2 — ensamblaje (depende de T02, T03, T05, T06, T07, T09)

**T11 — Draw**
- Salida: `vk/vk_draw.cpp` (Prepare: decl → disposición de vértices, vínculo de VB/IB con offset, constantes al anillo UBO,
  push descriptors y push constants, pipeline; DrawIndexed/Draw/UP), `vk/tests/t_draw.cpp`.
- Toca: esos 2 ficheros.
- Aceptación:
  1. Escena sintética con 3 decls distintas (con D3DCOLOR, SHORT2N, FLOAT16), 2 streams y baseVertex.
  2. Coincidencia exacta frente al rasterizador de referencia de T06.
  3. 2000 draws por frame con un coste de grabación CPU < 2 ms en el M1 (-O2).

**T12 — Integración en el harness y la traza**
- Salida:
  - `harness2/trace.cpp` (`#ifdef D3D9_VK`: Lock/Unlock/Release/StretchRect/GetRenderTargetData/Query hacia `g9::`, sin `mem` CPU);
  - `harness2/build.sh` (`BACKEND=vk` en mac y ndk, enlaza `libv9.a` + MojoShader con el perfil spirv);
  - `harness2/main2.cpp` (InitEx; en el Mac `BACKEND=vk` deja de ser solo TRACE).
- Toca: esos 3 ficheros (los únicos del harness que se cambian en esta oleada; T10 ya terminó con `world_h4`).
- Aceptación:
  1. Mac: `harness2/build.sh` con `BACKEND=vk` y ejecución del marco P4 → `gles/check_png.py p4_frame.png` da **TODO OK**,
     sin errores de validación.
  2. `BACKEND=trace` y el build GLES ndk siguen compilando igual (sin regresión).

### Oleada 3 — paridad, medida y Android (en paralelo; T13-T16 en el Mac)

**T13 — Paridad de imagen en el Mac**
- Usa `tools/run_mac.sh`. Escenarios:
  - (a) menú `popup_restart_warning` contra `gles/out_fold/menu_popup_restart_warning.png`;
  - (b) H4 zombie_pentagon con la misma cámara y el mismo entorno que las referencias (`H4_EXPO=0.0625`, `V9_MAXTEX=512`,
    texturas en el modo RGBA8 de respaldo para que sean comparables) contra `h4_expo_0.0625.png`;
  - (c) `H4_TECH=4` contra `h4_unlit_spawn.png`.

  La cámara exacta de esas capturas se saca de los logs `gles/out_fold/h4_*` y `run_h4_fold.sh`. Si no consta, se vuelven a
  capturar en el Fold dentro de T17.
- Toca: solo `vk/tests/parity/` (scripts y resultados). Los fallos se devuelven al dueño del módulo como tarea de corrección.
- Aceptación:
  - (a) PSNR ≥ 35 dB y ≤ 0,5 % de píxeles con |Δ|>24;
  - (b) y (c) PSNR ≥ 30 dB y ≤ 2 % de píxeles con |Δ|>24. La diferencia esperada es solo de precisión Apple frente a Mali.
  - Con texturas ETC2/ASTC: ≥ 28 dB frente a la referencia.
  - Se guarda un "golden Mac" para la regresión futura.

**T14 — Memoria y rendimiento en el Mac**
- Toca: `vk/tests/perf/`.
- H4 con 300 frames, cámara fija y luego recorrido con `H4_CAM` en bucle.
- Aceptación: tabla CSV con
  - (1) `upload_bytes/frame` en régimen ≤ 1,5 MB (la meta es ≈1 MB [V NOTAS]);
  - (2) total del presupuesto en régimen ≤ 250 MB con ETC2/ASTC, y constante (pendiente ≈0 entre los frames 100 y 300);
  - (3) `ring_stalls`, `pipelines_created=0` después del frame 2 con la cámara fija;
  - (4) tiempo de frame CPU y GPU (timestamps);
  - (5) acierto de la caché de texturas ≥ 99 % (cierra T04-4).
  - Comparación con las mismas cifras con el backend TRACE (línea `[H1]`).

**T15 — Empaquetado Android**
- Toca: `nativeapp/build.sh` (`BACKEND=vk`) y `nativeapp/src/android_main.cpp`: pasar el `ANativeWindow*` a `InitEx`, y
  meter el SPIR-V y `pipelines.keys` en assets o en `files/`.
- Aceptación:
  1. El APK se construye sin Gradle ni Java (`hasCode=false` intacto).
  2. `llvm-readelf -d libmain.so` muestra las dependencias esperadas.
  3. Arranca en el EMULADOR (`adb -e`) hasta el menú y saca una captura comparable con pngdiff (umbral de (a) en T13), si
     el emulador da Vulkan (ver T08b).

**T16 — Guardián y scripts del Fold (preparación, sin ejecutar)**
- Toca: `vk/fold/` (nuevo):
  - `run_vk_safe.sh` = el análogo de `gles/run_h4_safe.sh`;
  - reutiliza `gles/mon_kill_fold.sh` sin modificarlo;
  - con `V9_MAX_MB=300` y `MG_RSS_MAX_MB=1200`.
- Aceptación: `bash -n`, y la ejecución en seco (`DRY=1`) imprime los comandos adb sin lanzarlos. Revisado por el coordinador.

### Oleada 4 — Fold (SOLO con guardián activo; un agente a la vez y el coordinador presente)

**T17 — Verificación en el Fold**
- `vk/fold/run_vk_safe.sh` con el marco P4, el menú y H4. Pull de PNG y CSV.
- Aceptación:
  1. `check_png.py` da TODO OK en el marco.
  2. pngdiff contra las referencias GLES del Fold con los umbrales de T13.
  3. Pico Graphics ≤ 400 MB y RSS < 1,2 GB durante 170 s (el CSV de `mon_kill_fold.sh`).
  4. Ningún disparo del guardián.
- Antes, sondeo de los 6159 shaders en el Fold (análogo a glprobe H2): 6159/6159 crean pipeline.

**T18 — Medición en el Fold**
- 300 frames H4, -O2.
- Resultado: fps en régimen, ms de CPU y GPU, `upload/frame`, passes por frame, tiempo del primer frame con y sin la
  caché de pipelines precalentada.
- Aceptación: cifras registradas en `NOTAS.md` (sección nueva), sin errores ni stalls sostenidos.

### Resumen de dependencias

```
T00 ──┬─ T01 T02 T03 T04 T05 T06 T07 T08a T08b T09   (oleada 1, paralelo)
      │   T10 (no depende ni de T00: puede empezar YA, con TRACE)
      ├─ T11 (T02,T05,T06,T07,T09) ─ T12 (T11,T03,T08a opcional)
      └─ T13 T14 (T12,T04,T01) · T15 (T08b,T12) · T16 (ninguna)
            └─ T17 (T13,T15,T16) ─ T18
```

Paralelismo máximo: 12 agentes en la oleada 1 (T01–T09 + T08b + T10), 2 en la oleada 2 (T11, y después T12), 4 en la
oleada 3. Las correcciones de T13/T14 vuelven a su dueño como microtareas.

---

## 4. Riesgos; verificado frente a suposición (D)

### 4.1 Verificado en esta sesión
- Funciones del Fold y del Mac de la tabla §1.1 (vkjson.json del Fold y `vulkaninfo` de MoltenVK 1.4.2 en el M1).
- `viewportSubPixelBits=0` en los dos, que obliga al medio píxel en el VS.
- SDL3 en Android depende de SDLActivity. SDL_GPU no tiene ETC2, LAZILY ni BORDER. `mojoshader_sdlgpu` usa MSL en Apple.
- El motor no usa clip planes: sin `SetClipPlane` ni `D3DRS_CLIPPLANEENABLE` en `gfx_d3d/*.cpp`, así que clipDistance no hace falta.
  Sí usa StretchRect, GetRenderTargetData, UpdateSurface y CreateQuery, que hoy son stubs.
- MojoShader tiene el perfil SPIR-V con la tabla de parches para enlazar y reasignar bindings.
- `R_DrawBspTris` copia los índices del mundo a un IB dinámico en cada draw: es el origen de los 1948 locks.

### 4.2 Suposiciones que hay que comprobar (con la tarea que lo hace)
- B8G8R8A8 como formato de vértice en MoltenVK (T11; hay respaldo).
- A4R4G4B4 y R5G6B5/A1R5G5B5 con la disposición de bits igual que D3D (T03).
- La traza no usa `MIPMAPLODBIAS` ni bordes no preset (T06, con contadores).
- Normales en DXT5nm, detectables por la semántica de GfxImage (T04).
- El motor no lee los buffers bloqueados (`readonly_locks`, T12/T14).
- El emulador de Android da Vulkan usable para probar la WSI (T08b/T15).
- La escala del depth bias en D32F en el Mac (T06; solo afecta al Mac).
- Timestamp queries útiles en los dos (T14/T18).
- Rendimiento de MoltenVK representativo para la CPU (no para la GPU).

### 4.3 Diferencias Apple GPU / MoltenVK frente a Mali que el Mac NO reproduce (se comprueban en el Fold sí o sí, T17/T18)
1. **Memoria y residencia**: el driver Arm, "Graphics" en dumpsys y `total_gpu_mem`. VMA solo ve lo que reservamos nosotros;
   la memoria interna del driver (como la cola por draw que causó los 2 GB) solo se mide en el Fold. Es la razón de T17-3.
2. **Precisión**: Mali puede tratar `mediump`/RelaxedPrecision como fp16 de verdad; Apple casi siempre usa fp32. El SPIR-V
   de MojoShader no debe decorar RelaxedPrecision, y T05 lo comprueba con `spirv-dis | grep RelaxedPrecision`. Aun así, los
   PNG del Fold pueden diferir.
3. **Formato de depth**: D24S8 en el Fold, D32FS8 en el Mac. El z-fighting y el bias de decals solo se ven en el Fold.
4. **Compilador de shaders**: MSL de SPIRV-Cross en el Mac frente al compilador de Arm en el Fold. Hay errores propios de cada
   uno: el sondeo de los 6159 pipelines en el Fold es obligatorio, como lo fue en H2 (sin la precisión inyectada solo pasaban 3138/5414).
5. **Tiler**: los dos son TBDR, pero el coste de los passes partidos, loads y stores, y el ancho de banda real de Mali solo se
   miden en el Fold (T18: passes/frame y fps).
6. **Compilación de pipelines**: Mali sin GPL fast-link. El tiempo del primer frame y los tirones solo se miden en el Fold
   (caché de pipelines + precalentado con `pipelines.keys`).
7. **WSI real**: pantalla interior/exterior, pliegue en caliente, `currentTransform` del Fold, NativeActivity en segundo
   plano. El emulador solo lo aproxima.
8. **Subida de texturas**: memoria sin caché en el Fold (type0) frente a caché en el Mac. El coste de escritura CPU en buffers
   mapeados puede variar; leer es caro solo en el Fold.

### 4.4 Riesgos principales y mitigación
- **R1: diferencias de comportamiento MoltenVK↔Arm** → el perfil común (§1.2.2), la validación siempre activa en el Mac, y
  T17 antes de dar nada por hecho.
- **R2: la explosión de pipelines** (VS×PS×decl×blend) → estado dinámico EDS1, registro de claves y caché persistente.
  T14 mide los pipelines únicos por mapa.
- **R3: el parche SPIR-V de MojoShader** (enlace, bindings, alpha test) → T05 prueba los 6159 y tiene tests de píxel exacto.
  El parche está aislado: `third_party` queda intacto.
- **R4: regresión del camino GLES** → GLES no se toca. T12 comprueba que los builds `BACKEND=trace` y GLES ndk siguen igual.
- **R5: tocar el Fold sin control** → solo T17/T18, con guardián (`mon_kill_fold.sh` + memguard + topes `V9_*`) y el coordinador presente.
- **R6: los licenciamientos de terceros** → VMA/volk MIT, astcenc Apache-2.0, etcpak BSD, MoltenVK Apache-2.0. Uso personal: sin problema.

---

## 5. Qué NO entra (para no planificar de más)

Sombras, FX, cielo, modelos (smodels), audio y controles pertenecen a H4/H5+ y no cambian el backend; solo aportan
casos de prueba nuevos cuando lleguen. El HUD de estadísticas en pantalla tampoco entra: basta con la línea `[v9]` y el CSV.

---

## E. Vía alternativa: el .exe original con Wine + Box64/FEX + DXVK (Winlator / GameNative / Mobox)

La vía principal sigue siendo el backend propio. Esta sección solo deja los criterios para decidir. La parte de "qué
informes reales hay" de otros usuarios con BO1 en Mali la investiga otro agente: **[HUECO: resultados de esa búsqueda]**.

### E.1 Comparación breve

| Criterio | Wine + Box64/FEX + DXVK | Backend propio (este documento) |
|---|---|---|
| Coste | bajo para la primera prueba (instalar la app, copiar el juego de Steam); alto para ajustarlo y no controlable (cajas negras) | alto en total, repartido en agentes; todo bajo nuestro control |
| Riesgo técnico | alto en el Fold. DXVK actual exige funciones que el Mali no tiene [V: informe DXVK en el scratchpad, `dxvk/`]. Las apps usan DXVK antiguo o parcheado, o WineD3D sobre GL, con calidad variable [S]. El .exe es Win32 **x86 de 32 bits** [V ADR]: hace falta WoW64 de Wine o box86, además de la traducción x86→arm64 | medio: los riesgos de §4, que se pueden medir en el Mac |
| Rendimiento en Mali sin BC | dudoso. Sin `textureCompressionBC` [V], las texturas DXT se descomprimen en CPU o con un compute de la capa de compatibilidad, cada vez que se carga [S]; más el coste de la traducción x86 y de D3D9→Vulkan genérico | código nativo arm64 (-O2), DXT→ETC2/ASTC offline sin coste en ejecución, culling y un IB estático hechos a medida |
| Memoria | probablemente peor: Wine + emulador + DXVK. Las texturas BC descomprimidas a RGBA8 ocupan 4-8× [S]. El presupuesto del Fold (Graphics 250-400 MB, RSS < 1,2 GB) se ve en riesgo | contable y con topes (§2.8); objetivo ≤ 250 MB |
| Co-op / online | el .exe de Steam necesita Steam (steam_api/DRM) y sus servidores; no habla con el relay de vel.gg; LAN entre Wines [S] | sockets propios y la "bomba" hacia el relay de vel.gg [V ADR Hallazgos], con compatibilidad de paquetes aún sin verificar |
| Mantenimiento | depende de las versiones de Winlator/GameNative/Mobox y de los drivers Mali | nuestro |
| Fidelidad | la del juego original (si arranca) | hay que conseguirla con H4/H5+ |

### E.2 Qué dato decidiría

La alternativa solo merece trabajo si en la prueba de §E.3 se cumple **todo** esto:
1. Zombies (Kino o Five) llega a partida y se juega **≥ 25-30 fps sostenidos** a la resolución de la pantalla interior,
   con calidad baja o media.
2. **Graphics ≤ 400 MB y RSS < 1,2 GB** sin crecer durante 20 min.
3. **Cero cuelgues** en una sesión de 30-45 min y texturas correctas (sin negro ni basura).
4. Hay un camino creíble para el co-op. Si no lo hay, solo valdría para jugar en solitario.

Si falla 1 o 2: se descarta y se sigue con el backend propio sin más discusión.
Si cumple 1-3 pero no 4: queda como "jugar ya en solitario" mientras sigue el port nativo, no como sustituto.

### E.3 Prueba de 1-2 h en el Fold (solo cuando el usuario esté en casa, con guardián)

1. **Preparación (15 min).** Instala la app candidata el usuario o bajo su supervisión, porque es un APK de terceros. Se
   copia su BO1 de Steam (propiedad legal: es su copia). Se anotan la versión de la app, de Wine, de Box64/FEX, de DXVK
   (o WineD3D) y del driver.
2. **Guardián (siempre).** `gles/mon_kill_fold.sh <proceso>` con el nombre del proceso de la app, porque mata con
   Graphics > 800 MB o MemAvailable < 3 GB y deja el CSV. Al principio se usa `LIMITE_MB=600`.
3. **Arranque (15 min).**
   - Hay que medir: tiempo hasta el menú, y si arranca con DXVK o hay que pasar a WineD3D.
   - Errores de Vulkan en logcat: funciones o extensiones que faltan.
4. **Partida (30-45 min, Kino/Five en solitario).**
   - fps: el contador de la app, o `dumpsys gfxinfo`/`SurfaceFlinger --latency`.
   - CSV de memoria (Gpu, Graphics, RSS, PSS) cada segundo.
   - Temperatura y estrangulamiento: `dumpsys thermalservice` al principio y al final.
   - Capturas con `screencap -d <interior>` en 3 sitios fijos, para mirar la calidad de las texturas.
5. **Resultado.** Tabla con E.2-1…4 y CSV en `vk/fold/alt_wine/`. Con esos datos se decide según E.2.

No se compara con el backend propio en esta prueba: todavía no hay nada del nuevo backend que correr en el Fold. La
comparación justa llegará con T18, usando las mismas métricas.
