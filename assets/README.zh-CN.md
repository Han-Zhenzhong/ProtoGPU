# assets/

> English version: [README.md](README.md)

这里存放运行和测试 ProtoGPU 所用的内置输入。模拟器配置决定**模拟器如何运行**；工作负载描述**一次运行要执行什么**。

## `sim_configs/`：模拟器设置

两种 CLI 模式均可通过 `--config` 选择模拟器设置，包括 warp 大小、步数上限、调度策略和跟踪选项。

| 文件 | 用途 |
| --- | --- |
| [sim_simple_config.json](sim_configs/sim_simple_config.json) | CLI 默认配置：一个模拟 SM、串行执行、每个 warp 32 个 lane，并启用跟踪。也是 CUDA shim 内置的默认配置。 |
| [sim_parallel_config.json](sim_configs/sim_parallel_config.json) | 启用两个模拟 SM 在宿主机上并行执行。使用包含多个线程块的网格（例如在单内核模式下指定 `--grid 4,1,1`）。 |
| [sim_modular_selectors_config.json](sim_configs/sim_modular_selectors_config.json) | CTA 调度选择 `sm_round_robin`，warp 调度选择 `round_robin_interleave_step`，内存模型选择 `no_cache_addrspace`。 |

[hierarchy_architecture_reference.json](sim_configs/hierarchy_architecture_reference.json) 描述 Volta 上的 CUDA 编程模型，不是可运行的配置，也不是 ProtoGPU 功能清单。[hierarchy_architecture.json](sim_configs/hierarchy_architecture.json) 是空占位文件。支持的设置见[调度器与内存模型选择指南](../docs/doc_user/modular_hw_sw_mapping.md)。

## `demo_ptx/`、`ptx2ir/` 和 `ir2uop/`：单内核输入

| 目录 | 用途 | CLI 默认文件 |
| --- | --- | --- |
| [demo_ptx/](demo_ptx/) | 示例 PTX 内核（`--ptx`） | [demo_kernel.ptx](demo_ptx/demo_kernel.ptx) |
| [ptx2ir/](ptx2ir/) | 将 PTX 指令形式映射到 IR 操作（`--ptx-isa`） | [ptx64_ir_maps.generated.json](ptx2ir/ptx64_ir_maps.generated.json) |
| [ir2uop/](ir2uop/) | 描述 IR 操作如何展开为微操作（`--inst-desc`） | [ir_uop_maps.generated.json](ir2uop/ir_uop_maps.generated.json) |

修改指令定义时，请编辑 [PTX 到 IR 片段](ptx2ir/fragments/)和 [IR 到微操作片段](ir2uop/fragments/)中的源 JSON，不要直接编辑生成的映射。CMake 在构建时通过 `gpusim-merge-instruction-assets` 校验并合并两组片段。非生成版映射文件既不是 CLI 默认输入，也不参与该合并。CUDA shim 同样内置生成的映射；如何覆盖内置资源见 [shim 指南](../cuda/docs/doc_user/cuda-shim.md)。

## `workloads/`：可回放的运行描述

通过 `--workload` 配合 `--config` 回放 [WorkloadSpec](../schemas/workload.schema.json)。工作负载定义主机和设备缓冲区、各模块的 PTX 和指令映射路径，以及内核启动、内存复制和事件依赖等流命令。`--workload` 不能与 `--ptx`、`--ptx-isa`、`--inst-desc`、`--grid` 或 `--block` 等单内核选项同时使用。

- [smoke_single_stream.json](workloads/smoke_single_stream.json)：在同一条流中完成主机到设备复制、启动 `demo_kernel`、设备到主机复制和同步。
- [smoke_two_stream_event.json](workloads/smoke_two_stream_event.json)：在一条流中记录事件，在另一条流中等待该事件，不启动内核。此示例验证依赖顺序，不验证并发执行。

[构建 ProtoGPU](../docs/doc_build/build.zh-CN.md) 后，请在仓库根目录执行以下命令，以便正确解析工作负载中的相对路径：

```bash
./build/gpu-sim-cli \
  --config assets/sim_configs/sim_simple_config.json \
  --workload assets/workloads/smoke_single_stream.json \
  --trace build/workload.trace.jsonl \
  --stats build/workload.stats.json
```

支持的工作负载命令和参数见 [CLI 指南](../docs/doc_user/cli.zh-CN.md)。
