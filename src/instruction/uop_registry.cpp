#include "gpusim/uop_registry.h"

#include <algorithm>
#include <cctype>

namespace gpusim {

std::size_t UopKeyHash::operator()(const UopKey& k) const {
  const auto h1 = static_cast<std::size_t>(k.kind);
  const auto h2 = std::hash<std::string>{}(k.op_name);
  return h1 ^ (h2 + 0x9e3779b97f4a7c15ull + (h1 << 6) + (h1 >> 2));
}

static std::string trim_copy(const std::string& s) {
  std::size_t b = 0;
  while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  std::size_t e = s.size();
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

std::string canonicalize_uop_name(const std::string& s) {
  auto out = trim_copy(s);
  std::transform(out.begin(), out.end(), out.begin(),
                 [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  return out;
}

std::string micro_op_enum_to_name(MicroOpOp op) {
  switch (op) {
  case MicroOpOp::Mov: return "MOV";
  case MicroOpOp::Cvt: return "CVT";
  case MicroOpOp::Add: return "ADD";
  case MicroOpOp::Mul: return "MUL";
  case MicroOpOp::Shl: return "SHL";
  case MicroOpOp::Shfl: return "SHFL";
  case MicroOpOp::Fma: return "FMA";
  case MicroOpOp::WarpReduceAdd: return "WARP_REDUCE_ADD";
  case MicroOpOp::Setp: return "SETP";
  case MicroOpOp::Ld: return "LD";
  case MicroOpOp::St: return "ST";
  case MicroOpOp::Bra: return "BRA";
  case MicroOpOp::Ret: return "RET";
  }
  return "UOP";
}

bool UopHandlerRegistry::register_handler(const UopKey& key,
                                          UopHandlerFn fn,
                                          UopHandlerMetadata meta) {
  if (frozen_) return false;
  if (!fn) return false;

  UopKey normalized{key.kind, canonicalize_uop_name(key.op_name)};
  if (normalized.op_name.empty()) return false;

  Entry e;
  e.fn = std::move(fn);
  e.meta = std::move(meta);
  if (e.meta.display_name.empty()) e.meta.display_name = normalized.op_name;

  auto it = entries_.find(normalized);
  if (it != entries_.end()) return false;
  entries_.emplace(std::move(normalized), std::move(e));
  return true;
}

const UopHandlerFn* UopHandlerRegistry::lookup(const UopKey& key) const {
  UopKey normalized{key.kind, canonicalize_uop_name(key.op_name)};
  auto it = entries_.find(normalized);
  if (it == entries_.end()) return nullptr;
  return &it->second.fn;
}

const UopHandlerMetadata* UopHandlerRegistry::metadata(const UopKey& key) const {
  UopKey normalized{key.kind, canonicalize_uop_name(key.op_name)};
  auto it = entries_.find(normalized);
  if (it == entries_.end()) return nullptr;
  return &it->second.meta;
}

bool UopHandlerRegistry::freeze() {
  frozen_ = true;
  return true;
}

} // namespace gpusim
