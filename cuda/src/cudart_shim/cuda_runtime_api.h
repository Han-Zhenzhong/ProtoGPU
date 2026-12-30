#pragma once

#include "cudart_shim/cuda_abi_min.h"
#include "cudart_shim/export_macros.h"

#include <cstddef>

// Shim declarations for builds without NVIDIA CUDA headers.

// Errors and device synchronization
GPUSIM_CUDART_EXPORT gpusim_cudart_shim::cudaError_t cudaGetLastError();
GPUSIM_CUDART_EXPORT const char* cudaGetErrorString(gpusim_cudart_shim::cudaError_t err);
GPUSIM_CUDART_EXPORT gpusim_cudart_shim::cudaError_t cudaDeviceSynchronize();

// Device memory and copies
GPUSIM_CUDART_EXPORT gpusim_cudart_shim::cudaError_t cudaMalloc(void** devPtr, std::size_t size);
GPUSIM_CUDART_EXPORT gpusim_cudart_shim::cudaError_t cudaFree(void* devPtr);
GPUSIM_CUDART_EXPORT gpusim_cudart_shim::cudaError_t cudaMemcpy(
    void* dst, const void* src, std::size_t count, gpusim_cudart_shim::cudaMemcpyKind kind);
GPUSIM_CUDART_EXPORT gpusim_cudart_shim::cudaError_t cudaMemcpyAsync(
    void* dst, const void* src, std::size_t count, gpusim_cudart_shim::cudaMemcpyKind kind,
    gpusim_cudart_shim::cudaStream_t stream);

// Streams and kernel launch
GPUSIM_CUDART_EXPORT gpusim_cudart_shim::cudaError_t cudaStreamCreate(gpusim_cudart_shim::cudaStream_t* pStream);
GPUSIM_CUDART_EXPORT gpusim_cudart_shim::cudaError_t cudaStreamDestroy(gpusim_cudart_shim::cudaStream_t stream);
GPUSIM_CUDART_EXPORT gpusim_cudart_shim::cudaError_t cudaStreamSynchronize(gpusim_cudart_shim::cudaStream_t stream);
GPUSIM_CUDART_EXPORT gpusim_cudart_shim::cudaError_t cudaStreamQuery(gpusim_cudart_shim::cudaStream_t stream);
GPUSIM_CUDART_EXPORT gpusim_cudart_shim::cudaError_t cudaLaunchKernel(
    const void* func, gpusim_cudart_shim::dim3 gridDim, gpusim_cudart_shim::dim3 blockDim, void** args,
    std::size_t sharedMem, gpusim_cudart_shim::cudaStream_t stream);

// Compiler-generated registration and launch configuration hooks
GPUSIM_CUDART_EXPORT void** __cudaRegisterFatBinary(void* fatCubin);
GPUSIM_CUDART_EXPORT void __cudaRegisterFatBinaryEnd(void** handle);
GPUSIM_CUDART_EXPORT void __cudaUnregisterFatBinary(void** handle);
GPUSIM_CUDART_EXPORT void __cudaRegisterFunction(
    void** fatCubinHandle, const void* hostFun, char* deviceFun, const char* deviceName, int thread_limit,
    void* tid, void* bid, void* bDim, void* gDim, int* wSize);
GPUSIM_CUDART_EXPORT int __cudaPushCallConfiguration(
    gpusim_cudart_shim::dim3 gridDim, gpusim_cudart_shim::dim3 blockDim, std::size_t sharedMem,
    gpusim_cudart_shim::cudaStream_t stream);
GPUSIM_CUDART_EXPORT int __cudaPopCallConfiguration(
    gpusim_cudart_shim::dim3* gridDim, gpusim_cudart_shim::dim3* blockDim, std::size_t* sharedMem,
    gpusim_cudart_shim::cudaStream_t* stream);
