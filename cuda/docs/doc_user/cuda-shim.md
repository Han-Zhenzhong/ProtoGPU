# CUDA Runtime Shim user guide (run `cuda/demo/demo` on ProtoGPU)

This doc explains how to run the clang-built CUDA host demo against ProtoGPU via the CUDA Runtime shim.

Scope:
- MVP: Linux/WSL, `cuda/demo/demo` loads `libcudart.so.12` from this repo build.
- The shim currently implements: `cudaMalloc/cudaFree/cudaMemcpy/cudaMemcpyAsync/cudaDeviceSynchronize/cudaGetLastError/cudaGetErrorString` plus basic stream APIs (`cudaStreamCreate/Destroy/Synchronize/Query`) and the `__cudaRegister*` and `__cudaPush/PopCallConfiguration` hooks.
- Kernel launch (`cudaLaunchKernel`) is implemented for the demo path using fatbin→PTX extraction + PTX `.param` arg packing.
- For the complete set of shim entry points and signatures, see [cuda_runtime_api.h](../../src/cudart_shim/cuda_runtime_api.h).

---

## 1) Build first

Follow the build instructions:
- `cuda/docs/doc_build/cuda-shim-build.md`

---

## 2) Run the demo with the shim

Prereq:
- Run on Linux or WSL2 (the demo binary is ELF).

From repo root:

```bash
# Make sure the dynamic loader can find our shim first
export LD_LIBRARY_PATH="$PWD/build:${LD_LIBRARY_PATH}"

# Optional: enable shim logging
export GPUSIM_CUDART_SHIM_LOG=1

./cuda/demo/demo
```

Notes:
- If you forget to set `LD_LIBRARY_PATH`, the demo will likely load your system CUDA `libcudart` instead (and you may see errors like "CUDA driver version is insufficient for CUDA runtime version").
- If you see `libcudart.so.12: no version information available`, ensure you are running a recent build of the shim (it uses an ELF version script on Linux/WSL).

If you want to verify linkage:

```bash
ldd ./cuda/demo/demo | grep -E 'cudart|not found'
```

---

## 2.1) Run a streaming CUDA C demo you compiled (clang + CUDA Toolkit)

This repo includes `cuda/demo/streaming_demo.cu`. Because fatbin→PTX extraction is still MVP-grade, run it with a PTX override built from the same source:

```bash
# 1) build the shim (produces build/libcudart.so.12)
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build

# 2) compile the CUDA C demo (toolkit-provided headers & system libcudart for link)
cd cuda/demo
clang++ streaming_demo.cu -o streaming_demo \
	--cuda-path=/usr/local/cuda \
	--cuda-gpu-arch=sm_70 \
	-I/usr/local/cuda/include -L/usr/local/cuda/lib64 -lcudart

# 3) generate text PTX for the shim override
clang++ streaming_demo.cu -S -o streaming_demo.ptx \
	--cuda-path=/usr/local/cuda \
	--cuda-gpu-arch=sm_70 \
	--cuda-device-only --cuda-feature=+ptx64 \
	-I/usr/local/cuda/include

# 4) run under the shim
export LD_LIBRARY_PATH="$PWD/../../build:${LD_LIBRARY_PATH}"
export GPUSIM_CUDART_SHIM_PTX_OVERRIDE="$PWD/streaming_demo.ptx"
./streaming_demo
```

---

## 3) Assets input policy (env override or embedded fallback)

The shim loads 3 assets using **two-level priority**:

1) If env var is set, load from that path (fail-fast if unreadable/unparseable)
2) Otherwise, use embedded JSON compiled into the shim

Env vars:
- `GPUSIM_CONFIG` — config json
- `GPUSIM_PTX_ISA` — PTX ISA mapping json
- `GPUSIM_INST_DESC` — instruction descriptor json

Example:

```bash
export GPUSIM_CONFIG=$PWD/assets/sim_configs/sim_simple_config.json
export GPUSIM_PTX_ISA=$PWD/assets/ptx2ir/ptx64_ir_maps.json
export GPUSIM_INST_DESC=$PWD/assets/ir2uop/ir_uop_maps.json
export GPUSIM_TRACE=$PWD/out/shim.trace.jsonl
export GPUSIM_STATS=$PWD/out/shim.stats.json
```

Fail-fast behavior:
- If any env var is set to a bad path, the first shim API call that needs init will return `cudaErrorInitializationError` and latch the error for subsequent calls.

---

## 4) Debugging tips

### 4.1 Check last error

The shim maintains per-thread last error.

- `cudaGetLastError()` returns and clears last error.
- `cudaGetErrorString()` returns a string for shim-defined error codes.

### 4.2 Enable logging

```bash
export GPUSIM_CUDART_SHIM_LOG=1
```

This prints basic shim events to stderr.

### 4.2.1 Export trace and stats

Optional env vars:

- `GPUSIM_TRACE=<path>`: write the current runtime trace snapshot as JSONL when `cudaDeviceSynchronize()` or `cudaStreamSynchronize()` completes.
- `GPUSIM_STATS=<path>`: write the current runtime counters snapshot as JSON when `cudaDeviceSynchronize()` or `cudaStreamSynchronize()` completes.

Behavior notes:

- files are overwritten on each synchronize call with the latest cumulative snapshot for the process
- directories are created automatically if needed
- if neither env var is set, the shim behaves exactly as before

Example:

```bash
export GPUSIM_TRACE=$PWD/out/shim.trace.jsonl
export GPUSIM_STATS=$PWD/out/shim.stats.json
./cuda/demo/demo
```

### 4.3 Debug fatbin / PTX extraction

Optional env vars (MVP debugging aids):

- `GPUSIM_CUDART_SHIM_DUMP_FATBIN=<path>`: dump up to 4MiB starting at the fatbin payload pointer.
- `GPUSIM_CUDART_SHIM_DUMP_FATBIN_WRAPPER=<path>`: dump the first 32 bytes of the wrapper passed to `__cudaRegisterFatBinary`.
- `GPUSIM_CUDART_SHIM_DUMP_PTX=<pathPrefix>`: dump extracted PTX modules as `<pathPrefix>_<i>.ptx`.

If your toolchain embeds PTX in a tokenized/compressed form inside the fatbin (so the dumped `.ptx` looks garbled),
you can provide known-good PTX text file path(s) to the shim:

- `GPUSIM_CUDART_SHIM_PTX_OVERRIDE=<path/to/module.ptx>`: use this PTX text instead of extracting PTX from the fatbin.
- `GPUSIM_CUDART_SHIM_PTX_OVERRIDE=<path/a.ptx>:<path/b.ptx>` on Linux/WSL: load multiple PTX text files in order.
- `GPUSIM_CUDART_SHIM_PTX_OVERRIDE=<path\\a.ptx>;<path\\b.ptx>` on Windows: load multiple PTX text files in order.

Multi-PTX rules:
- the override is authoritative once the env var is set; the shim does not fall back to fatbin extraction if any listed element is invalid
- listed PTX files are searched in order
- the first PTX text containing the requested `.entry` wins
- empty path-list elements are rejected as configuration errors

---

## 5) Current limitations (MVP in progress)

- Fatbin parsing is MVP-grade and is only intended to handle the clang-produced demo format in this repo.
- Streams preserve FIFO ordering but execute synchronously (no true overlap yet).

---

## 6) Tests

On Linux/WSL, there is an end-to-end integration test that runs the prebuilt demo binary against the shim.

Via CTest:

```bash
ctest --test-dir build -V -R "^cudart-shim-demo-integration$"
```

Via repo script (also invoked by `scripts/run_integration_tests.sh`):

```bash
bash scripts/run_cuda_shim_e2e_demo_integration.sh build
```

There is also an end-to-end streaming CUDA integration test that runs `cuda/demo/streaming_demo.cu` through the shim.

Via CTest:

```bash
ctest --test-dir build -V -R "^cudart-shim-streaming-demo-integration$"
```

Via repo script:

```bash
bash scripts/run_cuda_shim_e2e_streaming_demo_cu.sh build
```

There is also an end-to-end multi-PTX integration test that verifies ordered PTX lookup across multiple override files and a malformed-list failure case.

Via CTest:

```bash
ctest --test-dir build -V -R "^cudart-shim-multi-ptx-demo-integration$"
```

Via repo script:

```bash
bash scripts/run_cuda_shim_e2e_multi_ptx_demo_integration.sh build
```
