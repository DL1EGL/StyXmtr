/* The miniaudio implementation - a translation unit of its own without our
   strict warnings, so that the third-party code stays unchanged. With decoder
   (WAV and MP3 for Recording), without generator. */
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>
