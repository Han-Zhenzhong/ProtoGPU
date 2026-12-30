# Docs（文档索引）

> English version: [README.md](README.md)

这里是 ProtoGPU 模拟器核心的文档索引。CUDA shim 文档和项目文章另有入口，见下文。

## 使用 ProtoGPU

- [快速开始与当前限制](../README.zh-CN.md)和 [CMake 构建指南](doc_build/build.zh-CN.md)
- [CLI 指南](doc_user/cli.zh-CN.md)：单内核执行、工作负载回放、JSONL 执行轨迹和 JSON 统计数据
- [C++ Runtime API](doc_user/public_api.zh-CN.md)：将 ProtoGPU 嵌入 C++ 程序
- [模拟器配置与工作负载示例](../assets/README.zh-CN.md)：`--config` 选择模拟器设置；`--workload` 描述一次运行所用的缓冲区、PTX 模块和流命令
- [用户指南索引](doc_user/README.zh-CN.md)：内核 I/O、多 SM 执行和架构选择器

ProtoGPU 是**功能级模拟器**，以 `sm_70` 为基线，实现 PTX 6.4 的一个子集，不模拟缓存或 GPU 时序。[CUDA shim 指南](../cuda/docs/doc_user/cuda-shim.md)介绍如何在 Linux/WSL 上运行受支持的示例；shim 只实现部分 CUDA Runtime API，不能替代完整的 CUDA 运行时。

## 架构、实现与参考

| 类别 | 入口 |
| --- | --- |
| 架构设计 | [架构总览](doc_design/arch_design.md)和[指令扩展设计](doc_design/instruction_extensibility/README.md) |
| 代码解读 | [实现图解](doc_code_explaination/README.md)：运行时模块交互与 PTX 到 IR 的映射 |
| 开发指南 | [实现说明](doc_dev/README.zh-CN.md)：模块边界、接口和诊断 |
| 基线与背景资料 | [PTX 6.4 基线](doc_spec/ptx64_baseline.md)、[SM70 基线](doc_spec/sm70_profile.md)和[模拟器及 GPU 系统参考资料](doc_spec/) |
| 数据格式 | [JSON Schema 索引](../schemas/README.zh-CN.md)：PTX 映射、指令描述和工作负载 |
| 规划 | [总体计划](doc_plan/overall_plan.md)和[实现计划](doc_plan/plan_dev/) |

设计图和计划说明设计目标，可能包含尚未实现的组件。确认当前行为时，请参照代码和回归测试。

## 测试与相关文档

- [测试目录说明](../tests/README.md)和[构建与测试脚本](../scripts/README.zh-CN.md)
- [指令资源生成器](../tools/generators/README.md)
- [CUDA shim 文档索引](../cuda/docs/README.md)
- [技术文章](technical_article/proto_gpu_arxiv.md)和[项目博客](../blog/README.md)

## License

除非另有说明，本目录内容采用 CC BY 4.0 许可。详见 [LICENSE](LICENSE)。
