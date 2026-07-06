#pragma once

#include "gpusim/contracts.h"

#include <functional>
#include <optional>
#include <string>
#include <unordered_map>

namespace gpusim {

struct WarpState;
class ObsControl;

enum class UopDispatchMode : std::uint8_t {
  SwitchOnly,
  RegistryFirst,
};

struct UopKey final {
  MicroOpKind kind = MicroOpKind::Exec;
  std::string op_name;

  bool operator==(const UopKey& rhs) const {
    return kind == rhs.kind && op_name == rhs.op_name;
  }
};

struct UopKeyHash final {
  std::size_t operator()(const UopKey& k) const;
};

struct UopHandlerMetadata final {
  std::string display_name;
  std::string category;
  std::string version_tag;
};

using UopHandlerFn = std::function<StepResult(const MicroOp&, WarpState&, ObsControl&)>;

class UopHandlerRegistry final {
public:
  bool register_handler(const UopKey& key, UopHandlerFn fn, UopHandlerMetadata meta);
  const UopHandlerFn* lookup(const UopKey& key) const;
  const UopHandlerMetadata* metadata(const UopKey& key) const;

  bool freeze();
  bool frozen() const { return frozen_; }

private:
  struct Entry final {
    UopHandlerFn fn;
    UopHandlerMetadata meta;
  };

  std::unordered_map<UopKey, Entry, UopKeyHash> entries_;
  bool frozen_ = false;
};

std::string canonicalize_uop_name(const std::string& s);
std::string micro_op_enum_to_name(MicroOpOp op);
std::optional<MicroOpOp> micro_op_name_to_enum(const std::string& op_name);
OpId resolve_uop_id(MicroOpKind kind, const std::string& op_name);

} // namespace gpusim
