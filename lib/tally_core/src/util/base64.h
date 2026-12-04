#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace tally {

std::string base64Encode(const std::uint8_t* data, std::size_t len);

template <typename Container>
std::string base64Encode(const Container& c) {
  return base64Encode(reinterpret_cast<const std::uint8_t*>(c.data()), c.size());
}

}  // namespace tally
