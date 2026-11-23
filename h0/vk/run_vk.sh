#!/bin/bash
# run_vk.sh [T00] -- ejecuta un binario del backend Vulkan en el Mac con MoltenVK de Homebrew (entorno calculado con brew --prefix).
#   V9_VALIDATE=1 por defecto (0 para desactivar). uso: run_vk.sh <binario> [args]
BREW=$(brew --prefix)
export VK_ICD_FILENAMES=$BREW/etc/vulkan/icd.d/MoltenVK_icd.json
export VK_LAYER_PATH=$BREW/share/vulkan/explicit_layer.d
export DYLD_FALLBACK_LIBRARY_PATH=$BREW/lib${DYLD_FALLBACK_LIBRARY_PATH:+:$DYLD_FALLBACK_LIBRARY_PATH}
export V9_VALIDATE=${V9_VALIDATE:-1}
exec "$@"
