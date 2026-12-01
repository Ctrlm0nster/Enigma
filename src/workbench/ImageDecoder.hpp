/**
 * @file ImageDecoder.hpp
 * @brief Image decoding routines for bundled assets.
 */

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace workbench {

struct DecodedImage {
  int width{0};
  int height{0};
  std::vector<uint8_t> rgba;
  bool valid{false};
};

DecodedImage decodeJpeg(const std::string &path);
/** Decodes an uncompressed 32-bit top-left TGA sprite. */
DecodedImage decodeTgaSprite(const std::string &path);

} // namespace workbench
