# scripts/

> Chinese version: [README.zh-CN.md](README.zh-CN.md)

Script entry points.

## Purpose

- Helper scripts for local build/run/test/format (Windows-friendly).

## Notes

- Build and environment requirements are documented here:
  - [docs/doc_build/build.md](../docs/doc_build/build.md)
- `run_unit_tests.*` / `run_integration_tests.*` will automatically call `scripts/build_all.sh` on Bash-based platforms or `scripts/build.bat` on Windows to configure + build if the `build/` directory or target executables are missing.
- To remove local build artifacts on Bash-based platforms, use `scripts/clean_all_builds.sh`.

## Test scripts

This directory provides two entry points:

- Unit tests: run `gpu-sim-tests` / `ctest`
- Integration tests: run `gpu-sim-cli` demo paths and validate key outputs/artifacts
- Dispatch A/B equivalence: run `scripts/compare_dispatch_modes.sh` to compare `switch_only` vs `registry_first` on the same workload/config while ignoring known registry-only telemetry keys

On Linux/WSL, integration tests will also try to run an end-to-end CUDA Runtime shim demo regression (if `cuda/demo/demo` exists and the shim has been built):

- `scripts/run_cuda_shim_e2e_demo_integration.sh`
- `scripts/run_cuda_shim_e2e_streaming_demo_cu.sh`
- `scripts/run_cuda_shim_e2e_multi_ptx_demo_integration.sh`

If clang + CUDA Toolkit are installed (i.e. `CUDA_PATH/include/cuda_runtime.h` is found), integration tests will also attempt to:

- Build and run `cuda/demo/demo.cu`, and generate PTX override from the same source for the base shim demo path
- Script entry: `scripts/run_cuda_shim_e2e_demo_integration.sh`
- Build and run `cuda/demo/streaming_demo.cu` (via the shim + `GPUSIM_CUDART_SHIM_PTX_OVERRIDE`, which may be a single PTX path or a `:`-delimited PTX path list on Linux/WSL)
- Script entry: `scripts/run_cuda_shim_e2e_streaming_demo_cu.sh`
- Build and run `cuda/demo/warp_reduce_add_demo_alternative.cu`, and generate PTX override from `cuda/demo/warp_reduce_add_demo_ptx.cu` (inline PTX `warp_reduce_add` end-to-end path via shim + PTX override)
- Script entry: `scripts/run_cuda_shim_e2e_warp_reduce_add_demo_cu.sh`

In addition, the test scripts include a minimal end-to-end tiny GPT-2 bring-up regression (CTests):

- `gpu-sim-tiny-gpt2-mincov-tests`

By default, the build directory is `build/`. You can also pass a custom build directory as the first argument.

### Windows (cmd)

```bat
scripts\run_unit_tests.bat build
scripts\run_integration_tests.bat build
```

For Visual Studio multi-config generators, set `CONFIG=Debug|Release`:

```bat
set CONFIG=Release
scripts\run_unit_tests.bat build
```

### Bash (Git Bash / WSL / Linux / macOS)

```bash
bash scripts/run_unit_tests.sh build
bash scripts/run_integration_tests.sh build
bash scripts/clean_all_builds.sh
```

You can also use `CONFIG=Debug|Release` for multi-config:

```bash
CONFIG=Release bash scripts/run_integration_tests.sh build

bash scripts/compare_dispatch_modes.sh build assets/workloads/smoke_single_stream.json assets/sim_configs/sim_simple_config.json
```

## Tier-0 (merge gate)

The single Tier-0 merge-gate CTest name is:

- `gpu-sim-tiny-gpt2-mincov-tests`

To run only Tier-0:

```bash
ctest --test-dir build -C Release -V -R "^gpu-sim-tiny-gpt2-mincov-tests$"
```
