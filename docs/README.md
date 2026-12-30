# Docs

> Chinese version: [README.zh-CN.md](README.zh-CN.md)

This is the documentation index for the ProtoGPU simulator core. CUDA shim documentation and project articles have separate indexes linked below.

## Use ProtoGPU

- [Quick start and current limitations](../README.md) and [CMake build guide](doc_build/build.md)
- [CLI guide](doc_user/cli.md) for single-kernel execution, workload replay, JSONL traces, and JSON stats
- [C++ Runtime API](doc_user/public_api.md) for embedding ProtoGPU
- [Simulator configs and workload examples](../assets/README.md): `--config` selects simulator settings; `--workload` describes buffers, PTX modules, and stream commands for a run
- [User guide index](doc_user/README.md) for kernel I/O, multi-SM execution, and architecture selectors

ProtoGPU is a **functional simulator** for a subset of PTX 6.4, with `sm_70` as its baseline. It does not model caches or GPU timing. The [CUDA shim guide](../cuda/docs/doc_user/cuda-shim.md) covers a limited CUDA Runtime API for supported Linux/WSL demos, not general CUDA compatibility.

## Architecture, implementation, and reference

| Area | Start here |
| --- | --- |
| Architecture design | [Architecture overview](doc_design/arch_design.md) and [instruction extensibility](doc_design/instruction_extensibility/README.md) |
| Code walkthroughs | [Implementation diagrams](doc_code_explaination/README.md) for runtime interactions and PTX-to-IR mapping |
| Developer guidance | [Implementation notes](doc_dev/README.md) for module boundaries, interfaces, and diagnostics |
| Baselines and background | [PTX 6.4 baseline](doc_spec/ptx64_baseline.md), [SM70 profile](doc_spec/sm70_profile.md), and [simulator and GPU system references](doc_spec/) |
| Data formats | [JSON schemas](../schemas/README.md) for PTX mappings, instruction descriptors, and workloads |
| Roadmap | [Overall plan](doc_plan/overall_plan.md) and [implementation plans](doc_plan/plan_dev/) |

Design diagrams and plans describe intent and may include components that are not implemented. Check the current code and regression tests when verifying behavior.

## Tests and related docs

- [Test layout](../tests/README.md) and [build and test scripts](../scripts/README.md)
- [Instruction asset generator](../tools/generators/README.md)
- [CUDA shim documentation index](../cuda/docs/README.md)
- [Technical article](technical_article/proto_gpu_arxiv.md) and [project blog](../blog/README.md)

## License

Unless otherwise noted, content in this directory is licensed under CC BY 4.0. See [LICENSE](LICENSE).
