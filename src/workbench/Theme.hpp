#pragma once

#include "Geometry.hpp"

namespace workbench::theme {

inline constexpr Color canvas{240, 242, 239};
inline constexpr Color sheet{253, 253, 251};
inline constexpr Color ink{31, 43, 39};
inline constexpr Color secondaryInk{83, 99, 92};
inline constexpr Color disabledInk{104, 115, 110};
inline constexpr Color sheetRule{211, 219, 212};
inline constexpr Color field{247, 249, 246};
inline constexpr Color paper{245, 242, 232};
inline constexpr Color controlEdge{200, 209, 203};
inline constexpr Color controlHover{231, 236, 232};
inline constexpr Color controlPressed{218, 226, 222};
inline constexpr Color primary{37, 61, 53};
inline constexpr Color primaryHover{54, 80, 70};
inline constexpr Color primaryPressed{26, 44, 38};
inline constexpr Color focus{33, 103, 150};
inline constexpr Color selectionFill{214, 231, 241};
inline constexpr Color amberInk{122, 77, 25};
inline constexpr Color cribFill{248, 232, 207};
inline constexpr Color amberFill{246, 204, 141};
inline constexpr Color amberEdge{211, 161, 91};
inline constexpr Color errorInk{142, 57, 29};
inline constexpr Color scrim{14, 24, 20, 112};
inline constexpr Color popupShadow{11, 22, 18, 76};

inline constexpr Color chassis{33, 40, 39};
inline constexpr Color chassisRule{60, 71, 67};
inline constexpr Color chassisWell{24, 31, 30};
inline constexpr Color chassisHover{61, 76, 70};
inline constexpr Color chassisInk{247, 245, 238};
inline constexpr Color chassisMuted{175, 190, 182};
inline constexpr Color chassisFocus{155, 211, 255};

inline constexpr Color statusInk(StatusTone tone) {
  return tone == StatusTone::Error ? errorInk : secondaryInk;
}

} // namespace workbench::theme
