#pragma once

#include "DrawCommand.hpp"
#include "Theme.hpp"
#include "Typography.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace workbench {

enum class LightAction : std::uint8_t { Quiet, Outline, Primary };

struct ControlPointer {
  Vector2 cursor{-1, -1};
  std::optional<Vector2> press;

  bool over(Rectangle bounds) const {
    return checkCollisionPointRec(cursor, bounds);
  }

  bool down(Rectangle bounds) const {
    return over(bounds) && press && checkCollisionPointRec(*press, bounds);
  }
};

struct ControlColors {
  Color fill;
  Color edge;
  Color ink;
};

inline ControlColors controlColors(Rectangle bounds, ControlPointer pointer,
                                   bool enabled, LightAction style, bool selected = false) {
  constexpr Color transparent{0, 0, 0, 0};
  const bool over = enabled && pointer.over(bounds);
  const bool down = enabled && pointer.down(bounds);
  if (style == LightAction::Primary && enabled) {
    const auto fill = down ? theme::primaryPressed : over ? theme::primaryHover : theme::primary;
    return {fill, transparent, white};
  }
  const auto text = enabled ? theme::ink : theme::disabledInk;
  const bool outlined = style != LightAction::Quiet;
  const auto fill = down || selected ? theme::controlPressed
                   : over ? theme::controlHover : outlined ? theme::sheet : transparent;
  return {fill, outlined ? theme::controlEdge : transparent, text};
}

inline void drawLightAction(DrawList &draw, const FontAtlas &font, Rectangle bounds,
                            std::string_view label, ControlPointer pointer,
                            LightAction style = LightAction::Quiet,
                            bool enabled = true, bool selected = false) {
  const auto colors = controlColors(bounds, pointer, enabled, style, selected);
  if (colors.edge.a > 0) {
    draw.addBox(bounds, colors.fill, colors.edge, 0.43F);
  } else if (colors.fill.a > 0) {
    draw.addRectangleRounded(bounds, 0.43F, 8, colors.fill);
  }
  draw.addCenteredText(font, label, center(bounds), type::control, colors.ink);
}

inline void drawPopupFrame(DrawList &draw, Rectangle bounds, float roundness) {
  draw.addRectangleRounded({bounds.x, bounds.y + 4, bounds.width, bounds.height},
                           roundness, 10, theme::popupShadow);
  draw.addBox(bounds, theme::sheet, theme::sheetRule, roundness);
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
