# scripts/

> Chinese version: [README.zh-CN.md](README.zh-CN.md)

Bash entry points for building, testing, and debugging ProtoGPU. Run the examples from the repository root. There are no `.bat` entry points. See the [build guide](../docs/doc_build/build.md) for tool requirements.

## Build and test

```bash
bash scripts/build_all.sh build Release
bash scripts/run_unit_tests.sh build
bash scripts/run_integration_tests.sh build
```

| Script | Behavior |
| --- | --- |
| [build_all.sh](build_all.sh) | Accepts `[build_dir] [config]`, defaulting to `build` and `${CONFIG:-Release}`. Configures only when `CMakeCache.txt` is absent, then builds. On initial configuration, `BUILD_TESTING` defaults to `ON`, and `GENERATOR` overrides the automatic preference for Ninja when available. |
| [run_unit_tests.sh](run_unit_tests.sh) | Runs a selected set of simulator and shim tests with CTest, or tries test executables directly if CTest is unavailable. |
| [run_integration_tests.sh](run_integration_tests.sh) | Checks CLI kernel execution, divergence, multi-SM execution, architecture selectors, 3D launches, kernel I/O, and workload replay. Also runs the Tier-0 regression when CTest is available and invokes the CUDA shim runners below. |

Both test runners accept `[build_dir]` (default `build`) and use `CONFIG` (default `Release`). They call the build script if the directory or the executable they check for is missing; they do not rebuild automatically just because sources changed. For an existing single-config build, `CONFIG` does not change its cached `CMAKE_BUILD_TYPE`.

The integration runner clears and recreates `<build_dir>/test_out/` for logs, traces, and stats. To run only the Tier-0 regression in an existing Release build:

```bash
ctest --test-dir build -C Release --output-on-failure -R '^gpu-sim-tiny-gpt2-mincov-tests$'
```

[clean_all_builds.sh](clean_all_builds.sh) removes `build/` and `tmp/` relative to the **current working directory**. Run it only from the repository root when you intend to delete both directories. It does not accept a custom build path.

## Compare instruction dispatch modes

[compare_dispatch_modes.sh](compare_dispatch_modes.sh) accepts `[build_dir] [workload_json] [base_config_json]` (defaults shown below). It requires Perl and compares `switch_only` with `registry_first` on the same workload. It checks step counts, stats with known dispatch telemetry removed, and trace action counts (not exact event order). It replaces `<build_dir>/test_out/dispatch_ab/` with the results, so run it after the integration runner if you want to keep both sets of outputs.

```bash
bash scripts/compare_dispatch_modes.sh build \
  assets/workloads/smoke_single_stream.json \
  assets/sim_configs/sim_simple_config.json
```

## CUDA shim integration (Linux/WSL)

Each runner accepts `[build_dir]` and uses `CONFIG` to locate the shim. When the toolchain is detected, the runners compile the host demo and generate text PTX. Otherwise, they use the matching prebuilt executable and PTX under [cuda/demo/](../cuda/demo/); missing artifacts may cause a skip or an error depending on the runner. The shared [toolchain helper](cuda_shim_toolchain_helpers.sh) looks for `CLANGXX` (default `clang++`), the toolkit at `CUDA_PATH` (falling back to `CUDA_HOME`, then `/usr/local/cuda`), and uses `GPUSIM_CUDA_ARCH` (default `sm_70`). On skip, the runners return `GPUSIM_TEST_SKIP_RC` (default `0`).

| Runner | Coverage |
| --- | --- |
| [run_cuda_shim_e2e_demo_integration.sh](run_cuda_shim_e2e_demo_integration.sh) | Basic CUDA vector addition through the shim. |
| [run_cuda_shim_e2e_multi_ptx_demo_integration.sh](run_cuda_shim_e2e_multi_ptx_demo_integration.sh) | Ordered lookup across a text PTX override list and rejection of a malformed list. |
| [run_cuda_shim_e2e_streaming_demo_cu.sh](run_cuda_shim_e2e_streaming_demo_cu.sh) | Stream APIs and async-copy ordering, without modeling execution overlap. |
| [run_cuda_shim_e2e_warp_reduce_add_demo_cu.sh](run_cuda_shim_e2e_warp_reduce_add_demo_cu.sh) | Custom `warp_reduce_add`; builds the host from `warp_reduce_add_demo_alternative.cu` and PTX from `warp_reduce_add_demo_ptx.cu`. |
| [run_cuda_shim_e2e_warp_reduce_add_demo_alternative_cu.sh](run_cuda_shim_e2e_warp_reduce_add_demo_alternative_cu.sh) | Alternative `warp_reduce_add` path; builds the host and PTX from `warp_reduce_add_demo_alternative.cu`. |

To run just the basic shim demo:

```bash
bash scripts/run_cuda_shim_e2e_demo_integration.sh build
```

## Environment and Git hooks

- [setup_cudart_shim_running_env.sh](setup_cudart_shim_running_env.sh): source it as `source scripts/setup_cudart_shim_running_env.sh build "$PWD/cuda/demo/demo.ptx"` after building the shim. It prepends the shim location to `LD_LIBRARY_PATH`, sets available default assets if not already configured, and optionally sets a text PTX path or colon-separated path list. See the [shim guide](../cuda/docs/doc_user/cuda-shim.md).
- [enable_all_debuggabilities.sh](enable_all_debuggabilities.sh): source it as `source scripts/enable_all_debuggabilities.sh build` to enable core and shim debug logs and set fatbin/PTX dump paths under `<build_dir>/test_out/`. Both sourceable helpers change the current shell's working directory to the repository root.
- [install-hooks.sh](install-hooks.sh): run `bash scripts/install-hooks.sh` to symlink the repository's hooks into `.git/hooks` in a standard clone. It backs up existing regular hook files as `.bak`.
