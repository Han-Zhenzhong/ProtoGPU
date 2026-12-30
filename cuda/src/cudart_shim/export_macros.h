#pragma once

#if defined(_WIN32) && defined(GPUSIM_CUDART_SHIM_BUILD)
  #define GPUSIM_CUDART_EXPORT extern "C" __declspec(dllexport)
#elif defined(_WIN32)
  #define GPUSIM_CUDART_EXPORT extern "C" __declspec(dllimport)
#else
  #define GPUSIM_CUDART_EXPORT extern "C" __attribute__((visibility("default")))
#endif
