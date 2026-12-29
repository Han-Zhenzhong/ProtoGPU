# ProtoGPU

> Chinese version: [README.zh-CN.md](README.zh-CN.md)

## Overview

ProtoGPU is a **functional GPU simulator** for debugging supported PTX kernels and prototyping instruction semantics. It models what supported instructions do, not how long they take on hardware.

Run a single PTX kernel or replay a workload with the CLI, embed the C++ runtime, or run the supported CUDA demos through the Linux/WSL shim.

## Features

- **Data-driven instructions:** `--ptx-isa` maps PTX instruction forms to IR operations; `--inst-desc` describes how IR operations expand into micro-ops. New forms can reuse existing semantics when the required micro-ops already exist. CMake generates the default maps from the [PTX-to-IR](assets/ptx2ir/fragments/) and [IR-to-micro-op](assets/ir2uop/fragments/) fragments.
- **Configurable SIMT execution:** The core models warp masks, predication, and supported divergent branches and reconvergence. Simulator configs select supported CTA and warp schedulers, optional host-side parallel execution across simulated SMs, and trace settings. See [architecture selectors](docs/doc_user/modular_hw_sw_mapping.md).
- **Workload replay and observability:** A workload describes buffers, PTX modules, kernel launches, copies, streams, and event dependencies. The CLI writes JSONL traces and JSON counters for inspection.

## Current limitations

- **PTX coverage:** ProtoGPU implements a subset of PTX 6.4 with `sm_70` as the functional baseline. A kernel targeting `sm_70` can still use unsupported instructions or operand forms. See the [SM70 profile](docs/doc_spec/sm70_profile.md).
- **CUDA compatibility:** The [CUDA shim](cuda/docs/doc_user/cuda-shim.md) implements selected CUDA Runtime APIs for clang-built demos on Linux/WSL; it is not a drop-in CUDA runtime. If the shim cannot extract PTX from a fatbin, supported programs can supply text PTX separately. The shim and CLI workload replay enforce stream ordering but do not model execution overlap across streams.
- **Hardware performance:** `no_cache_addrspace` is the only implemented memory model. It distinguishes global, shared, local, constant, and parameter address spaces, but does not model caches or GPU timing. Steps and traces are for debugging, not for estimating hardware latency or throughput.
- **Validation scope:** Regression tests cover selected instruction semantics and demo workloads, not broad equivalence with NVIDIA hardware. For example, the [tiny GPT-2 coverage tests](tests/tiny_gpt2_minimal_coverage_tests.cpp) exercise individual kernel primitives rather than running full model inference.

## Architecture

The execution path is PTX parsing and binding, PTX-to-IR mapping, descriptor-driven micro-op expansion, and SIMT execution. See the [architecture design](docs/doc_design/arch_design.md) for module details.

The [hardware design diagram](docs/doc_spec/gpu_block_diagram.puml) shows the broader design, not an inventory of implemented features. It includes unimplemented components such as L1/L2 caches.

```plantuml
@startuml
title GPU Architecture Block Diagram (for PTX VM / Modular GPU)

skinparam monochrome true
skinparam shadowing false
skinparam componentStyle rectangle
skinparam wrapWidth 260
skinparam maxMessageSize 260

'======================
' Host side
'======================
package "Host / Driver Side" {
  [Host App] as host
  [CUDA-like Runtime API] as hostapi
  [Module Loader\n(PTX Module Load / Link)] as loader
  [PTX Frontend\n(Lex/Parse/Semantic)\n-> Executable PTX (IR0)] as frontend
}

host --> hostapi : launch / memcpy / malloc
hostapi --> loader : load module / resolve symbols
loader --> frontend : parse PTX / build module

'======================
' Device side top-level
'======================
package "Device Side (GPU)" {

  [Runtime (Device)\n- launch orchestration\n- param packing\n- CTA/warp context creation\n- resource instantiation\n- tracing/errors] as rt

  [Global Scheduler\n(CTA Distributor)\n- selects next CTA\n- assigns to SM] as gs

  [Interconnect / NoC\n(optional)] as noc

  package "Memory Subsystem" {
    [L2 Cache] as l2
    [DRAM / Global Memory] as dram
    [Page Tables / VA] as va
  }

  package "Sync & Consistency" {
    [Barrier Manager\n(CTA-level)] as bar
    [Atomics Unit] as atom
    [Fence / Memory Model\n(acquire/release/scope)] as fence
  }

  package "Constant/Texture (optional)" {
    [Const Cache] as ccache
    [Texture/Sampler] as tex
  }

  '======================
  ' SM cluster
  '======================
  package "SM Cluster" {

    node "SM[0]" as sm0 {
      [SM Scheduler\n(warp scheduling)] as sms0
      [SIMT Core\n- warp exec\n- predication\n- reconvergence stack] as simt0
      [Reg File] as rf0
      [Shared Memory / Scratchpad] as sh0
      [L1 / Shared-L1 (optional)] as l10
      [Load/Store Unit] as lsu0
      [SFU/Tensor (optional)] as sfu0
    }

    node "SM[1]" as sm1 {
      [SM Scheduler\n(warp scheduling)] as sms1
      [SIMT Core\n- warp exec\n- predication\n- reconvergence stack] as simt1
      [Reg File] as rf1
      [Shared Memory / Scratchpad] as sh1
      [L1 / Shared-L1 (optional)] as l11
      [Load/Store Unit] as lsu1
      [SFU/Tensor (optional)] as sfu1
    }

    note right of sm0
      Replicate SM nodes as needed:
      SM[0..N-1]
    end note
  }
}

'======================
' Control / launch path
'======================
frontend --> rt : Executable PTX (Module/Function/Inst)\n+ symbols + types
hostapi --> rt : launch config\n(gridDim, blockDim, sharedDyn)\n+ args
rt --> gs : submit CTA contexts\n(ready CTAs)
gs --> sms0 : assign CTA -> SM0
gs --> sms1 : assign CTA -> SM1

'======================
' Within an SM
'======================
sms0 --> simt0 : issue warp (selected)
simt0 --> rf0 : read/write registers
simt0 --> sh0 : shared access
simt0 --> lsu0 : ld/st/atom requests
lsu0 --> l10 : L1 access (optional)
l10 --> noc : miss / refill
lsu0 --> noc : global memory path

sms1 --> simt1 : issue warp (selected)
simt1 --> rf1 : read/write registers
simt1 --> sh1 : shared access
simt1 --> lsu1 : ld/st/atom requests
lsu1 --> l11 : L1 access (optional)
l11 --> noc : miss / refill
lsu1 --> noc : global memory path

'======================
' Memory system path
'======================
noc --> l2 : requests / responses
l2 --> dram : miss / writeback
noc --> va : address translation (if modeled)

'======================
' Sync / atomics / fences
'======================
simt0 --> bar : bar.sync arrive/wait
simt1 --> bar : bar.sync arrive/wait
lsu0 --> atom : atomic ops
lsu1 --> atom : atomic ops
simt0 --> fence : membar / acquire-release
simt1 --> fence : membar / acquire-release
atom --> l2 : atomic to L2/DRAM path
fence --> l2 : ordering/visibility constraints

'======================
' Optional const/texture paths
'======================
simt0 --> ccache : ld.const (optional)
simt1 --> ccache : ld.const (optional)
simt0 --> tex : texture ops (optional)
simt1 --> tex : texture ops (optional)
ccache --> noc
tex --> noc

@enduml
```


## Quick Start

### 1. Build

Requirements: a C++17 compiler, CMake 3.20 or newer, Python 3, and Ninja for the commands below. Building the simulator and running the supplied PTX do not require a CUDA toolkit or an NVIDIA GPU. Run the following commands from the repository root.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Script alternative:

```bash
bash scripts/build_all.sh build Release
```

See the [build guide](docs/doc_build/build.md) and [scripts guide](docs/doc_user/scripts.md).

### 2. Run the CLI

Run a single kernel and save its trace and counters under `build/`:

```bash
./build/gpu-sim-cli \
  --ptx assets/demo_ptx/demo_kernel.ptx \
  --ptx-isa assets/ptx2ir/ptx64_ir_maps.generated.json \
  --inst-desc assets/ir2uop/ir_uop_maps.generated.json \
  --config assets/sim_configs/sim_simple_config.json \
  --grid 1,1,1 \
  --block 32,1,1 \
  --trace build/kernel.trace.jsonl \
  --stats build/kernel.stats.json
```

To run a kernel with a device pointer argument and read back its result, use the built-in I/O demo. It prints `io-demo u32 result: 42`.

```bash
./build/gpu-sim-cli --ptx assets/demo_ptx/write_out.ptx --io-demo \
  --trace build/io.trace.jsonl --stats build/io.stats.json
```

### 3. Replay a workload

[Simulator configs](assets/sim_configs/) set how the simulator runs, including warp size, scheduling, and tracing. [Workloads](assets/workloads/) specify what to run: buffers, modules, and stream commands. This example declares a host-to-device copy, a kernel launch, and a device-to-host copy.

```bash
./build/gpu-sim-cli \
  --config assets/sim_configs/sim_simple_config.json \
  --workload assets/workloads/smoke_single_stream.json \
  --trace build/workload.trace.jsonl \
  --stats build/workload.stats.json
```

Use either `--workload` or the single-kernel options such as `--ptx` and `--block`, not both. See the [CLI guide](docs/doc_user/cli.md).

### 4. Embed as a C++ library

Use `gpusim::Runtime` from [runtime.h](include/gpusim/runtime.h). The kernel execution APIs accept file paths or in-memory PTX and instruction JSON. The runtime also provides host/device allocation and copies in both directions. See the [public API guide](docs/doc_user/public_api.md).

### 5. Run the CUDA shim demo

On x86-64 Linux/WSL, run the prebuilt CUDA demo with the built `libcudart.so.12` shim and the bundled text PTX. The demo prints `OK` if the result matches the expected values.

```bash
chmod +x cuda/demo/demo
LD_LIBRARY_PATH="$PWD/build" \
  GPUSIM_CUDART_SHIM_PTX_OVERRIDE="$PWD/cuda/demo/demo.ptx" \
  ./cuda/demo/demo
```

The shim embeds the default simulator config and generated instruction maps. For asset overrides, text PTX input, and instructions for compiling the `.cu` demos, see the [CUDA shim guide](cuda/docs/doc_user/cuda-shim.md) and [CUDA demo guide](cuda/demo/README.md).

### 6. Run regression tests

```bash
bash scripts/run_unit_tests.sh build
bash scripts/run_integration_tests.sh build
```

CMake builds the tests by default. Some CUDA integration cases require a compatible clang/CUDA toolchain and are skipped if their prerequisites are unavailable. See the [scripts guide](docs/doc_user/scripts.md).


## Documentation

- [User guides](docs/doc_user/) and [build guides](docs/doc_build/)
- [Architecture designs](docs/doc_design/), [specifications](docs/doc_spec/), [developer notes](docs/doc_dev/), and [plans](docs/doc_plan/)
- [CUDA shim documentation](cuda/docs/) and [test documentation](tests/README.md)

## Repository layout

| Path | Contents |
| --- | --- |
| [include/gpusim/](include/gpusim/) and [src/](src/) | C++ headers, simulator core, and CLI |
| [cuda/](cuda/) | CUDA Runtime shim, demos, and shim documentation |
| [assets/](assets/) | Simulator configs, workloads, PTX demos, instruction fragments, and generated maps |
| [schemas/](schemas/) | JSON schemas for instruction assets and workloads |
| [tests/](tests/) and [scripts/](scripts/) | Regression tests, test fixtures, and build/test scripts |
| [tools/generators/](tools/generators/) | Instruction asset validation and generation |

## Contributing

Contributions are welcome! Kindly please be noted that part of this document is generated by AI tools, if there are any mistake kindly please leaving comments.

## License

Source code and other non-documentation repository contents are licensed under the Apache License 2.0. See the [LICENSE](LICENSE) file for details.

Documentation content under `blog/`, `docs/`, and `cuda/docs/` is separately licensed under CC BY 4.0. See [blog/LICENSE](blog/LICENSE), [docs/LICENSE](docs/LICENSE), and [cuda/docs/LICENSE](cuda/docs/LICENSE).
