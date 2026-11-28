#pragma once

#include <string_view>

namespace bombe_walkthrough {

// The recipe in documentation/BombeWalkthrough.md uses this same message and key.
inline constexpr std::string_view plaintext =
    "CHECKTHEGAUGESBEFORETHEMORNINGSHIFTANDRECORDTHEREADINGS";
inline constexpr std::string_view ciphertext =
    "JLZLLJBGVRJBBXPSIEBTALQGZELZKJZKLCHBBOSWQCCEQLHYVJSPCPH";
inline constexpr std::string_view shortCrib = "CHE";
inline constexpr std::string_view longCrib = plaintext.substr(0, 41);
inline constexpr std::string_view starts = "MCK";
inline constexpr std::string_view rings = "03 02 05";
inline constexpr std::string_view pairs = "AZ BY CR";

} // namespace bombe_walkthrough
