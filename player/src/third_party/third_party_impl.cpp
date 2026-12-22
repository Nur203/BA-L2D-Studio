#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996)
#endif
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>
#ifdef _MSC_VER
#pragma warning(pop)
#endif

// Enable Ogg Vorbis decoding inside miniaudio via stb_vorbis
#define STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>

#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>

// Enable Ogg Opus decoding inside miniaudio via libopus + opusfile
#include <miniaudio_libopus.h>

#undef STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>

// Official spine-cpp requires the host application to provide getDefaultExtension()
#include <spine/Extension.h>

namespace spine {
SpineExtension* getDefaultExtension() {
    return new DefaultSpineExtension();
}
} // namespace spine
