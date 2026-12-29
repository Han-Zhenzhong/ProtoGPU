# ProtoGPU

> English version: [README.md](README.md)

## 概览

ProtoGPU 是一个**功能级 GPU 模拟器**，用于调试受支持的 PTX 内核和验证指令语义原型。它模拟指令的执行结果，不模拟指令在真实硬件上的耗时。

可以通过 CLI 运行单个 PTX 内核或回放工作负载，也可以嵌入 C++ 运行时，或通过 Linux/WSL 上的 CUDA Runtime shim 运行受支持的 CUDA 示例。

## 主要功能

- **数据驱动的指令定义：** `--ptx-isa` 将 PTX 指令形式映射到 IR 操作；`--inst-desc` 定义如何将 IR 操作展开为微操作。如果所需的微操作已实现，新增指令形式可以复用现有语义。CMake 根据 [PTX 到 IR](assets/ptx2ir/fragments/) 和 [IR 到微操作](assets/ir2uop/fragments/) 的片段生成默认映射。
- **可配置的 SIMT 执行：** 核心模拟 warp 掩码、谓词执行以及受支持的分支分歧与合流。模拟器配置可选择已实现的 CTA 和 warp 调度器，控制模拟 SM 是否在宿主机上并行执行，并设置跟踪选项。参见[架构选择器](docs/doc_user/modular_hw_sw_mapping.md)。
- **工作负载回放与可观测性：** 工作负载描述缓冲区、PTX 模块、内核启动、内存复制、流和事件依赖。CLI 输出 JSONL 执行轨迹和 JSON 计数器。

## 当前限制

- **PTX 覆盖范围：** ProtoGPU 实现的是 PTX 6.4 的一个子集，以 `sm_70` 为功能基线。即使内核以 `sm_70` 为目标，也可能使用尚未支持的指令或操作数形式。参见 [SM70 基线说明](docs/doc_spec/sm70_profile.md)。
- **CUDA 兼容性：** [CUDA shim](cuda/docs/doc_user/cuda-shim.md) 面向 Linux/WSL 上用 clang 构建的示例，仅实现部分 CUDA Runtime API，不能直接替代 CUDA 运行时。如果 shim 无法从 fatbin 提取 PTX，受支持的程序可单独提供文本 PTX。shim 和 CLI 工作负载回放遵循流的执行顺序，但不模拟不同流之间的执行重叠。
- **硬件性能：** `no_cache_addrspace` 是唯一已实现的内存模型。它区分全局、共享、局部、常量和参数地址空间，但不模拟缓存或 GPU 时序。模拟步数和执行轨迹用于调试，不能用于估算硬件延迟或吞吐量。
- **验证范围：** 回归测试覆盖部分指令语义和示例工作负载，不代表已与 NVIDIA 硬件做过全面的等价性验证。例如，[tiny GPT-2 覆盖测试](tests/tiny_gpt2_minimal_coverage_tests.cpp)验证的是独立的内核操作，不运行完整的模型推理。

## 架构

执行流程依次为 PTX 解析与绑定、PTX 到 IR 映射、根据指令描述展开微操作，以及 SIMT 执行。模块细节见[架构设计](docs/doc_design/arch_design.md)。

[硬件设计图](README.md#architecture)展示的是总体设计，而不是已实现功能的清单。图中包含 L1/L2 缓存等尚未实现的组件。

## 快速开始

### 1. 构建

需要支持 C++17 的编译器、CMake 3.20 或更高版本、Python 3，以及下列命令使用的 Ninja。构建模拟器和运行仓库提供的 PTX 不需要 CUDA Toolkit 或 NVIDIA GPU。请在仓库根目录执行以下命令。

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

也可以使用构建脚本：

```bash
bash scripts/build_all.sh build Release
```

参见[构建指南](docs/doc_build/build.zh-CN.md)和[脚本指南](docs/doc_user/scripts.zh-CN.md)。

### 2. 使用 CLI 运行单个内核

运行一个内核，并将执行轨迹和计数器保存到 `build/`：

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

如需传入设备指针参数并读回结果，可以运行内置 I/O 示例。示例会输出 `io-demo u32 result: 42`。

```bash
./build/gpu-sim-cli --ptx assets/demo_ptx/write_out.ptx --io-demo \
  --trace build/io.trace.jsonl --stats build/io.stats.json
```

### 3. 回放工作负载

[模拟器配置](assets/sim_configs/)决定模拟器如何运行，例如 warp 大小、调度策略和跟踪选项。[工作负载](assets/workloads/)决定运行什么，包括缓冲区、模块和流命令。以下示例定义了一次主机到设备复制、一次内核启动和一次设备到主机复制。

```bash
./build/gpu-sim-cli \
  --config assets/sim_configs/sim_simple_config.json \
  --workload assets/workloads/smoke_single_stream.json \
  --trace build/workload.trace.jsonl \
  --stats build/workload.stats.json
```

`--workload` 不能与 `--ptx`、`--block` 等单内核选项同时使用。参见 [CLI 指南](docs/doc_user/cli.zh-CN.md)。

### 4. 嵌入 C++ 库

使用 [runtime.h](include/gpusim/runtime.h) 中的 `gpusim::Runtime`。内核执行 API 支持传入文件路径，或直接传入内存中的 PTX 和指令 JSON。运行时也提供主机和设备缓冲区分配，以及双向内存复制。参见[公共 API 指南](docs/doc_user/public_api.zh-CN.md)。

### 5. 运行 CUDA shim 示例

在 x86-64 Linux/WSL 上，使用构建出的 `libcudart.so.12` shim 和仓库提供的文本 PTX 运行预编译的 CUDA 示例。如果结果符合预期，示例会输出 `OK`。

```bash
chmod +x cuda/demo/demo
LD_LIBRARY_PATH="$PWD/build" \
  GPUSIM_CUDART_SHIM_PTX_OVERRIDE="$PWD/cuda/demo/demo.ptx" \
  ./cuda/demo/demo
```

shim 内置默认模拟器配置和生成的指令映射。资源覆盖、文本 PTX 输入及 `.cu` 示例的编译方法见 [CUDA shim 指南](cuda/docs/doc_user/cuda-shim.md)和 [CUDA 示例指南](cuda/demo/README.zh-CN.md)。

### 6. 运行回归测试

```bash
bash scripts/run_unit_tests.sh build
bash scripts/run_integration_tests.sh build
```

CMake 默认构建测试。部分 CUDA 集成用例需要兼容的 clang/CUDA 工具链；缺少所需条件时会跳过。参见[脚本指南](docs/doc_user/scripts.zh-CN.md)。

## 文档

- [用户指南](docs/doc_user/)和[构建指南](docs/doc_build/)
- [架构设计](docs/doc_design/)、[技术规范](docs/doc_spec/)、[开发文档](docs/doc_dev/)和[计划](docs/doc_plan/)
- [CUDA shim 文档](cuda/docs/)和[测试文档](tests/README.md)

## 仓库目录

| 路径 | 内容 |
| --- | --- |
| [include/gpusim/](include/gpusim/) 和 [src/](src/) | C++ 头文件、模拟器核心和 CLI |
| [cuda/](cuda/) | CUDA Runtime shim、示例和 shim 文档 |
| [assets/](assets/) | 模拟器配置、工作负载、PTX 示例、指令片段和生成的映射 |
| [schemas/](schemas/) | 指令资源和工作负载的 JSON Schema |
| [tests/](tests/) 和 [scripts/](scripts/) | 回归测试、测试数据和构建与测试脚本 |
| [tools/generators/](tools/generators/) | 指令资源验证与生成 |

## License

源码及其他非文档仓库内容采用 Apache License 2.0 开源协议。详见根目录下的 [LICENSE](LICENSE) 文件。

`blog/`、`docs/` 和 `cuda/docs/` 下的文档内容单独采用 CC BY 4.0 许可。详见 [blog/LICENSE](blog/LICENSE)、[docs/LICENSE](docs/LICENSE) 和 [cuda/docs/LICENSE](cuda/docs/LICENSE)。
