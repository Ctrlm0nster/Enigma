#pragma once

#include "Geometry.hpp"

#include <limits>
#include <span>
#include <vector>

namespace workbench {

struct FocusTarget {
  int id;
  Rectangle bounds;
  int group = 0;
  bool oneTabStop = false;
};

using FocusTargets = std::vector<FocusTarget>;

inline const FocusTarget *findFocus(std::span<const FocusTarget> targets, int id) {
  const auto found = std::ranges::find(targets, id, &FocusTarget::id);
  return found == targets.end() ? nullptr : &*found;
}

inline const FocusTarget *tabFocus(std::span<const FocusTarget> targets, int current,
                                   bool backwards) {
  if (targets.empty()) {
    return nullptr;
  }
  const auto *from = findFocus(targets, current);
  if (!from) {
    return backwards ? &targets.back() : &targets.front();
  }

  auto index = static_cast<std::size_t>(from - targets.data());
  for (std::size_t i = 0; i < targets.size(); ++i) {
    index = (index + (backwards ? targets.size() - 1 : 1)) % targets.size();
    const auto &candidate = targets[index];
    if (!from->oneTabStop || candidate.group != from->group) {
      return &candidate;
    }
  }
  return from;
}

inline const FocusTarget *arrowFocus(std::span<const FocusTarget> targets,
                                     int current, Vector2 direction) {
  const auto *from = findFocus(targets, current);
  if (!from || from->group == 0) {
    return from;
  }
  const auto origin = center(from->bounds);
  const FocusTarget *best = from;
  float bestDistance = std::numeric_limits<float>::infinity();
  for (const auto &target : targets) {
    if (target.group != from->group) {
      continue;
    }
    const auto point = center(target.bounds);
    const float x = point.x - origin.x;
    const float y = point.y - origin.y;
    const float advance = x * direction.x + y * direction.y;
    if (advance > 0.5F) {
      const float sideways = std::abs(x * direction.y - y * direction.x);
      const float distance = advance + 3 * sideways;
      if (distance < bestDistance) {
        best = &target;
        bestDistance = distance;
      }
    }
  }
  return best;
}

} // namespace workbench
