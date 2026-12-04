#include "source_session.h"

namespace tally {

const char* toString(SourceType t) {
  switch (t) {
    case SourceType::None: return "none";
    case SourceType::Atem: return "atem";
    case SourceType::Vmix: return "vmix";
    case SourceType::Obs: return "obs";
  }
  return "?";
}

bool parseSourceType(const std::string& s, SourceType& out) {
  if (s == "none") out = SourceType::None;
  else if (s == "atem") out = SourceType::Atem;
  else if (s == "vmix") out = SourceType::Vmix;
  else if (s == "obs") out = SourceType::Obs;
  else return false;
  return true;
}

std::uint16_t defaultPort(SourceType t) {
  switch (t) {
    case SourceType::Atem: return 9910;
    case SourceType::Vmix: return 8099;
    case SourceType::Obs: return 4455;
    case SourceType::None: return 0;
  }
  return 0;
}

}  // namespace tally
