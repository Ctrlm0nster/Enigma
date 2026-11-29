#pragma once

#include "DrawCommand.hpp"
#include "Typography.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace workbench {

enum class ButtonTone { Normal, Primary, Selected };

struct ControlPointer {
  Vector2 cursor{-1, -1};
  std::optional<Vector2> press;
};

struct ControlColors {
  Color fill;
  Color edge;
  Color ink;
};

inline ControlColors controlColors(Rectangle bounds, ControlPointer pointer,
                                   bool enabled, ButtonTone tone) {
  constexpr Color disabledInk{130, 139, 151, 255};
  const bool over = enabled && checkCollisionPointRec(pointer.cursor, bounds);
  const bool down = over && pointer.press && checkCollisionPointRec(*pointer.press, bounds);
  if (tone == ButtonTone::Selected) {
    const auto edge = !enabled ? amberLow : down ? wireLit : amber;
    return {over && !down ? amberLow : amberWell, edge, amber};
  }
  if (!enabled) {
    return {well, border, disabledInk};
  }
  if (tone == ButtonTone::Primary) {
    const auto fill = down ? wireLit : over ? amberHover : amber;
    return {fill, fill, well};
  }
  return {down ? well : over ? hoverFill : raised, over ? keyEdge : border, foreground};
}

inline void drawButton(DrawList &draw, const FontAtlas &font, Rectangle bounds,
                       std::string_view caption, ControlPointer pointer, bool enabled = true,
                       ButtonTone tone = ButtonTone::Normal, float size = type::control) {
  const auto colors = controlColors(bounds, pointer, enabled, tone);
  draw.addBox(bounds, colors.fill, colors.edge, 0.22F);
  draw.addCenteredText(font, caption, center(bounds), size, colors.ink);
}

inline void drawWrappedText(DrawList &draw, const FontAtlas &font, Rectangle area,
                            std::string_view text, float size, Color color) {
  if (text.empty() || area.width <= 0 || area.height < size || size <= 0) {
    return;
  }
  const float step = font.lineAdvance(size);
  const auto maxLines = 1 + static_cast<std::size_t>((area.height - size) / step);
  const auto prefix = [&](std::string_view value, float width) {
    float used = 0;
    std::size_t end = 0;
    while (end < value.size()) {
      auto next = end;
      decodeUtf8(value, next);
      used += font.measure(value.substr(end, next - end), size).x;
      if (used > width) {
        break;
      }
      end = next;
    }
    return end;
  };

  std::vector<std::string> lines;
  while (!text.empty() && lines.size() < maxLines) {
    const auto newline = text.find('\n');
    const auto paragraph = text.substr(0, newline);
    auto count = prefix(paragraph, area.width);
    const bool truncated = count < paragraph.size();
    const bool more = truncated || (newline != std::string_view::npos && newline + 1 < text.size());
    if (more && lines.size() + 1 == maxLines) {
      constexpr std::string_view ellipsis = "…";
      count = prefix(paragraph, area.width - font.measure(ellipsis, size).x);
      lines.emplace_back(paragraph.substr(0, count));
      lines.back() += ellipsis;
      break;
    }
    if (truncated) {
      const auto space = paragraph.rfind(' ', count);
      if (space != std::string_view::npos && space > 0) {
        count = space;
      }
      if (count == 0) {
        break;
      }
    }
    lines.emplace_back(paragraph.substr(0, count));
    text.remove_prefix(count + (!truncated && newline != std::string_view::npos ? 1 : 0));
    while (text.starts_with(' ')) {
      text.remove_prefix(1);
    }
  }
  if (lines.empty()) {
    return;
  }
  float y = font.centeredLineTop(center(area).y - static_cast<float>(lines.size() - 1) * step / 2, size);
  draw.setScissor(area);
  for (const auto &line : lines) {
    draw.addText(font, line, {area.x, y}, size, color);
    y += step;
  }
  draw.resetScissor();
}

} // namespace workbench
