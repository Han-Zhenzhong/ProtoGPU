# tools/generators/

生成器工具。

用途
- 生成/校验 descriptor JSON
- 生成测试 fixtures 或 golden 数据

## Phase 4 Instruction Asset Merge

- `merge_instruction_assets.py`: 对 `assets/ptx2ir/fragments` 和 `assets/ir2uop/fragments` 执行校验与合并。
- 支持模式：`validate` / `merge` / `report`。
- 默认由 CMake 目标 `gpusim-merge-instruction-assets` 在构建期触发，输出：
	- `assets/ptx2ir/ptx64_ir_maps.generated.json`
	- `assets/ir2uop/ir_uop_maps.generated.json`
