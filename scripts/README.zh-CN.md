# scripts/

> English version: [README.md](README.md)

用于构建、测试和调试 ProtoGPU 的 Bash 脚本。请在仓库根目录运行以下示例。仓库不提供 `.bat` 脚本。工具要求见[构建指南](../docs/doc_build/build.zh-CN.md)。

## 构建与测试

```bash
bash scripts/build_all.sh build Release
bash scripts/run_unit_tests.sh build
bash scripts/run_integration_tests.sh build
```

| 脚本 | 行为 |
| --- | --- |
| [build_all.sh](build_all.sh) | 接受 `[build_dir] [config]`，分别默认为 `build` 和 `${CONFIG:-Release}`。仅在没有 `CMakeCache.txt` 时配置，然后构建。首次配置时，`BUILD_TESTING` 默认为 `ON`；可用 `GENERATOR` 指定生成器，否则在 Ninja 可用时优先使用 Ninja。 |
| [run_unit_tests.sh](run_unit_tests.sh) | 通过 CTest 运行选定的模拟器和 shim 测试；如果没有 CTest，则尝试直接运行测试程序。 |
| [run_integration_tests.sh](run_integration_tests.sh) | 检查 CLI 内核执行、分支分歧、多 SM 执行、架构选择器、三维启动、内核 I/O 和工作负载回放。若有 CTest，还会运行 Tier-0 回归，并调用下文列出的 CUDA shim 测试脚本。 |

两个测试脚本都接受 `[build_dir]`（默认 `build`），并读取 `CONFIG`（默认 `Release`）。若构建目录或脚本检查的可执行文件缺失，会调用构建脚本；仅修改源码不会触发自动重建。对于已有的单配置构建，`CONFIG` 不会修改缓存中的 `CMAKE_BUILD_TYPE`。

集成测试脚本会清空并重新创建 `<build_dir>/test_out/`，用于保存日志、执行轨迹和统计数据。如需在已有的 Release 构建中仅运行 Tier-0 回归：

```bash
ctest --test-dir build -C Release --output-on-failure -R '^gpu-sim-tiny-gpt2-mincov-tests$'
```

[clean_all_builds.sh](clean_all_builds.sh) 会删除**当前工作目录**下的 `build/` 和 `tmp/`。仅在确实要删除这两个目录时从仓库根目录运行。脚本不接受自定义构建路径。

## 比较指令分派模式

[compare_dispatch_modes.sh](compare_dispatch_modes.sh) 接受 `[build_dir] [workload_json] [base_config_json]`（默认值见下方示例）。脚本需要 Perl，在同一工作负载上比较 `switch_only` 和 `registry_first`。比较项包括模拟步数、去除已知分派专用计数器后的统计数据，以及各类跟踪事件的数量（不比较事件的精确顺序）。结果会覆盖 `<build_dir>/test_out/dispatch_ab/`；如需保留两组结果，请先运行集成测试，再运行此脚本。

```bash
bash scripts/compare_dispatch_modes.sh build \
  assets/workloads/smoke_single_stream.json \
  assets/sim_configs/sim_simple_config.json
```

## CUDA shim 集成测试（Linux/WSL）

每个脚本都接受 `[build_dir]`，并用 `CONFIG` 定位 shim。检测到工具链时，脚本会编译主机程序并生成文本 PTX；否则使用 [cuda/demo/](../cuda/demo/) 中配套的预编译程序和 PTX。缺少产物时，不同脚本可能跳过或报错。共享[工具链辅助脚本](cuda_shim_toolchain_helpers.sh)读取 `CLANGXX`（默认 `clang++`）、`CUDA_PATH`（未设置时依次使用 `CUDA_HOME` 和 `/usr/local/cuda`）及 `GPUSIM_CUDA_ARCH`（默认 `sm_70`）。跳过时，脚本返回 `GPUSIM_TEST_SKIP_RC`（默认 `0`）。

| 脚本 | 覆盖范围 |
| --- | --- |
| [run_cuda_shim_e2e_demo_integration.sh](run_cuda_shim_e2e_demo_integration.sh) | 通过 shim 执行基本的 CUDA 向量加法。 |
| [run_cuda_shim_e2e_multi_ptx_demo_integration.sh](run_cuda_shim_e2e_multi_ptx_demo_integration.sh) | 按顺序查找文本 PTX 覆盖列表，并验证格式错误的列表会被拒绝。 |
| [run_cuda_shim_e2e_streaming_demo_cu.sh](run_cuda_shim_e2e_streaming_demo_cu.sh) | 检查流 API 和异步复制的顺序，不模拟执行重叠。 |
| [run_cuda_shim_e2e_warp_reduce_add_demo_cu.sh](run_cuda_shim_e2e_warp_reduce_add_demo_cu.sh) | 验证自定义 `warp_reduce_add`；从 `warp_reduce_add_demo_alternative.cu` 构建主机程序，从 `warp_reduce_add_demo_ptx.cu` 生成 PTX。 |
| [run_cuda_shim_e2e_warp_reduce_add_demo_alternative_cu.sh](run_cuda_shim_e2e_warp_reduce_add_demo_alternative_cu.sh) | 验证另一种 `warp_reduce_add` 路径；主机程序和 PTX 均来自 `warp_reduce_add_demo_alternative.cu`。 |

如需单独运行基础 shim 示例：

```bash
bash scripts/run_cuda_shim_e2e_demo_integration.sh build
```

## 环境配置与 Git 钩子

- [setup_cudart_shim_running_env.sh](setup_cudart_shim_running_env.sh)：构建 shim 后，使用 `source scripts/setup_cudart_shim_running_env.sh build "$PWD/cuda/demo/demo.ptx"`。脚本将 shim 路径加入 `LD_LIBRARY_PATH` 的开头，在已有文件且未设置相应变量时使用默认资源，并可设置单个文本 PTX 路径或以冒号分隔的路径列表。参见 [shim 指南](../cuda/docs/doc_user/cuda-shim.md)。
- [enable_all_debuggabilities.sh](enable_all_debuggabilities.sh)：使用 `source scripts/enable_all_debuggabilities.sh build` 启用核心和 shim 调试日志，并将 fatbin/PTX 转储路径设在 `<build_dir>/test_out/` 下。用 `source` 加载这两个辅助脚本都会将当前 shell 的工作目录切换到仓库根目录。
- [install-hooks.sh](install-hooks.sh)：在普通克隆中运行 `bash scripts/install-hooks.sh`，将仓库的钩子以符号链接安装到 `.git/hooks`，并将已有的常规钩子文件备份为 `.bak`。
