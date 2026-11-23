# Third-party sources (not included, fetch them into `native/third_party/`)

The build expects these folders. Pins are those recorded when the project was developed; none of them are redistributed here.

| Folder | Project | Pin / note |
|---|---|---|
| `libvpx` | libvpx (WebM Project, BSD-3 + patent grant) | 1.16.0, VP9 decoder only |
| `opus` | Opus (Xiph.Org, BSD-3) | 1.6.1, float decoder only |
| `astcenc` | ARM astc-encoder (Apache-2.0) | commit `7091bbbf60a110b33c7e5fc2db54372786471340`, only `Source/astcenc_*` (no CLI) |
| `mojoshader` | icculus/mojoshader (zlib) | commit `ad5dff84830c2863c841f4b1f4e3df78c705b383`; our changes are the patches in `h0/gles/patches/` and `h0/vk/patches/` |
| `vma` | VulkanMemoryAllocator (GPUOpen, MIT) | 3.5.0, `vk_mem_alloc.h` unmodified |
| `volk` | zeux/volk (MIT) | `VOLK_HEADER_VERSION` 368, unmodified |
| `xxhash` | xxHash (BSD-2) | commit `2ec67caeb18ec15ae60c0853174331089acddfc0` |
| `miniaudio` | miniaudio (public domain / MIT-0) | 0.11.21 |
| `etcpak` | wolfpld/etcpak (BSD-3) | decoder sources only; exact commit was not recorded |

The Android app also ships the notices for libvpx and Opus (`element-115-android/res/raw/avisos_terceros.txt`).
Note: mojoshader asks contributors not to use generative AI; this project only keeps patches against it and does not send anything upstream.
