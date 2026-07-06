#pragma once

#include "gpusim/contracts.h"
#include "gpusim/uop_registry.h"

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace gpusim {

struct DescriptorRegistryLoadOptions final {
  // When true, unknown JSON keys at any level (root/inst/uop) will cause load-time failure.
  // Default is false to preserve bring-up/backward-compat behavior.
  bool strict_keys = false;

  // When true, unresolved op names (not in the legacy enum mapping) are rejected at load time.
  // Default is false so migrated ops can be onboarded without enum edits.
  bool strict_op_resolution = false;
};

struct UopTemplate final {
  MicroOpKind kind = MicroOpKind::Exec;
  MicroOpOp op = MicroOpOp::Mov;
  OpId op_id = 0;
  std::string op_name;
  std::vector<int> in_operand_idx;
  std::vector<int> out_operand_idx;
};

struct InstDesc final {
  std::string opcode;
  std::string type_mod;
  std::vector<std::string> operand_kinds;
  std::vector<UopTemplate> uops;
};

class DescriptorRegistry final {
public:
  void load_json_file(const std::string& path);
  void load_json_text(const std::string& text);

  void load_json_file(const std::string& path, const DescriptorRegistryLoadOptions& options);
  void load_json_text(const std::string& text, const DescriptorRegistryLoadOptions& options);

  std::optional<InstDesc> lookup(const InstRecord& inst) const;

private:
  std::vector<InstDesc> descs_;
};

class Expander final {
public:
  std::vector<MicroOp> expand(const InstRecord& inst, const InstDesc& desc, std::uint32_t warp_size) const;
};

std::string operand_kind_to_string(OperandKind k);

} // namespace gpusim
