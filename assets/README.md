# assets/

> Chinese version: [README.zh-CN.md](README.zh-CN.md)

Built-in inputs for running and testing ProtoGPU. A simulator config controls **how the simulator runs**; a workload describes **what a particular run does**.

## `sim_configs/`: simulator settings

Use `--config` in either CLI mode to select simulator settings such as warp size, the step limit, scheduling, and tracing.

| File | Purpose |
| --- | --- |
| [sim_simple_config.json](sim_configs/sim_simple_config.json) | CLI default: one simulated SM, serial execution, 32-lane warps, and tracing enabled. Also embedded as the CUDA shim's default config. |
| [sim_parallel_config.json](sim_configs/sim_parallel_config.json) | Enables host-side parallel execution with two simulated SMs. Use a grid with multiple blocks (for example, `--grid 4,1,1` in single-kernel mode). |
| [sim_modular_selectors_config.json](sim_configs/sim_modular_selectors_config.json) | Selects `sm_round_robin` for CTA scheduling, `round_robin_interleave_step` for warp scheduling, and `no_cache_addrspace` for memory. |

[hierarchy_architecture_reference.json](sim_configs/hierarchy_architecture_reference.json) describes the CUDA programming model on Volta; it is not a runnable config or a list of ProtoGPU features. [hierarchy_architecture.json](sim_configs/hierarchy_architecture.json) is an empty placeholder. See the [scheduler and memory selector guide](../docs/doc_user/modular_hw_sw_mapping.md) for supported settings.

## `demo_ptx/`, `ptx2ir/`, and `ir2uop/`: single-kernel inputs

| Directory | Role | CLI default |
| --- | --- | --- |
| [demo_ptx/](demo_ptx/) | Example PTX kernels (`--ptx`) | [demo_kernel.ptx](demo_ptx/demo_kernel.ptx) |
| [ptx2ir/](ptx2ir/) | Maps PTX instruction forms to IR operations (`--ptx-isa`) | [ptx64_ir_maps.generated.json](ptx2ir/ptx64_ir_maps.generated.json) |
| [ir2uop/](ir2uop/) | Describes how IR operations expand into micro-ops (`--inst-desc`) | [ir_uop_maps.generated.json](ir2uop/ir_uop_maps.generated.json) |

Edit the source JSON under [PTX-to-IR fragments](ptx2ir/fragments/) and [IR-to-micro-op fragments](ir2uop/fragments/), not the generated maps. CMake validates and merges both sets of fragments through `gpusim-merge-instruction-assets` as part of the build. The non-generated map files are not the CLI defaults or inputs to this merge. The CUDA shim also embeds the generated maps; its asset overrides are documented in the [shim guide](../cuda/docs/doc_user/cuda-shim.md).

## `workloads/`: replayable run specifications

Use `--workload` with `--config` to replay a [WorkloadSpec](../schemas/workload.schema.json). The workload defines host and device buffers, each module's PTX and instruction map paths, and stream commands such as kernel launches, copies, and event dependencies. Do not combine `--workload` with single-kernel options such as `--ptx`, `--ptx-isa`, `--inst-desc`, `--grid`, or `--block`.

- [smoke_single_stream.json](workloads/smoke_single_stream.json): host-to-device copy, `demo_kernel` launch, device-to-host copy, and sync in one stream.
- [smoke_two_stream_event.json](workloads/smoke_two_stream_event.json): records an event in one stream and waits for it in another, without launching a kernel. This exercises dependency ordering, not concurrent execution.

After [building ProtoGPU](../docs/doc_build/build.md), run the following from the repository root so the relative paths inside the workload resolve:

```bash
./build/gpu-sim-cli \
  --config assets/sim_configs/sim_simple_config.json \
  --workload assets/workloads/smoke_single_stream.json \
  --trace build/workload.trace.jsonl \
  --stats build/workload.stats.json
```

See the [CLI guide](../docs/doc_user/cli.md) for supported workload commands and arguments.
