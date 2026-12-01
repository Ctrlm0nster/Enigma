#include "View.hpp"

#include "AudioEngine.hpp"
#include "Charactermap.hpp"
#include "Controls.hpp"
#include "EnigmaSettings.hpp"
#include "ImageDecoder.hpp"
#include "Input.hpp"
#include "Layout.hpp"
#include "RuntimePaths.hpp"
#include "Session.hpp"
#include "Typography.hpp"
#include "VulkanRenderer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <span>
#include <string>
#include <string_view>

namespace workbench {

std::string resolveAssetDirectory() {
  namespace fs = std::filesystem;
  auto candidates = executableResourceDirectories("assets");
  candidates.insert(candidates.end(), {"assets", "../assets"});

  for (const auto &cand : candidates) {
    std::error_code error;
    if (fs::is_regular_file(cand / type::titleFace, error)) {
      return cand.string();
    }
  }
  return "assets";
}

namespace {

using namespace theme;

constexpr float headingSize = 17;

void drawSurface(const ImageTexture &texture, Rectangle bounds, Color tint,
                 DrawList &drawList) {
  if (texture.id == 0) {
    return;
  }
  const float scale = std::max(bounds.width / texture.size.x,
                               bounds.height / texture.size.y);
  const float width = bounds.width / scale;
  const float height = bounds.height / scale;
  drawList.addTexturedQuad(texture.id,
                          {(texture.size.x - width) * 0.5F,
                           (texture.size.y - height) * 0.5F, width, height},
                          bounds, tint, texture.size);
}

void rightText(const FontAtlas &font, std::string_view value, float edge,
               float centerY, float size, Color color, DrawList &drawList) {
  const Vector2 extent = font.measure(value, size);
  drawList.addText(font, value,
                   {edge - extent.x, font.centeredLineTop(centerY, size)},
                   size, color);
}

std::string grouped(std::string_view message) {
  std::string result;
  result.reserve(message.size() + message.size() / 5);
  for (std::size_t i = 0; i < message.size(); ++i) {
    if (i != 0 && i % 5 == 0) {
      result.push_back(' ');
    }
    result.push_back(message[i]);
  }
  return result;
}

void writeTape(const FontAtlas &mono, std::string_view message, Rectangle area,
               Color color, DrawList &drawList) {
  constexpr float size = 18;
  constexpr std::size_t groupSize = 5;
  const float advance = mono.measure("M", size).x;
  if (message.empty() || advance <= 0.0F || area.width <= 0.0F) {
    return;
  }
  const auto perLine = std::max(
      std::size_t{1}, static_cast<std::size_t>((area.width + advance) / (6 * advance)));
  const float lineSpacing = std::max(22.0F, mono.lineAdvance(size));
  const auto rows = 1 + static_cast<std::size_t>(
      std::max(0.0F, (area.height - size) / lineSpacing));
  const auto groupCount = (message.size() + groupSize - 1) / groupSize;
  const auto groupsVisible = std::min(groupCount, perLine * rows);
  const bool truncated = groupCount > groupsVisible;
  const auto lineCount = (groupsVisible + perLine - 1) / perLine;
  const auto start = (groupCount - groupsVisible + static_cast<std::size_t>(truncated)) * groupSize;
  auto tail = message.substr(std::min(start, message.size()));
  const float firstCenter = center(area).y - static_cast<float>(lineCount - 1) * lineSpacing / 2;
  const float y = mono.centeredLineTop(firstCenter, size);
  drawList.setScissor(area);
  for (std::size_t row = 0; row < lineCount; ++row) {
    const bool ellipsis = truncated && row == 0;
    const auto segment = tail.substr(0, (perLine - static_cast<std::size_t>(ellipsis)) * groupSize);
    auto line = grouped(segment);
    if (ellipsis) {
      line.insert(0, "… ");
    }
    drawList.addText(mono, line, {area.x, y + static_cast<float>(row) * lineSpacing}, size, color);
    tail.remove_prefix(segment.size());
  }
  drawList.resetScissor();
}

std::string letterAt(int index) {
  return std::string(1, indexToChar(index));
}

const char *rotorName(const Session &session, std::size_t rotor) {
  const auto model = static_cast<std::size_t>(session.rotorTypeAt(rotor));
  return model < enigma::rotorNames.size() ? enigma::rotorNames[model]
                                          : rotorNames[rotor];
}

const char *reflectorName(const Session &session) {
  const auto model = static_cast<std::size_t>(session.reflectorIndex());
  return model < enigma::reflectorNames.size() ? enigma::reflectorNames[model]
                                               : enigma::reflectorNames[1];
}

void readout(const Assets &assets, Rectangle bounds, const std::string &label,
             const std::string &message, bool cipher, DrawList &drawList) {
  constexpr float captionWidth = 112;
  if (cipher) {
    drawList.addRectangleRounded(bounds, 0.29F, 8, paper);
    drawSurface(assets.tapePaper, insetBy(bounds, 4), Color{249, 249, 247, 29},
                drawList);
  }
  const float labelY = assets.ui.centeredLineTop(center(bounds).y, type::control);
  drawList.addText(assets.ui, label, {bounds.x + 12, labelY}, type::control,
                   secondaryInk);

  const Rectangle display{bounds.x + captionWidth, bounds.y,
                          bounds.width - captionWidth - 12, bounds.height};
  if (!message.empty()) {
    writeTape(assets.mono, message, display, ink, drawList);
  } else {
    const float phY = assets.ui.centeredLineTop(center(bounds).y, type::control);
    drawList.addText(assets.ui, cipher ? "—" : "Type or paste a message",
                     {display.x, phY}, type::control, secondaryInk);
  }
}

void drawMessage(const Session &session, const Layout &layout,
                 const Assets &assets, ControlPointer pointer, DrawList &drawList) {
  const auto &bounds = layout.message;
  drawList.addBox(bounds, sheet, sheetRule, 0.22F);
  const float headerCenter = center(layout.paste).y;
  const float headingX = bounds.x + 24;
  const float headingY = assets.uiEmphasis.centeredLineTop(headerCenter, headingSize);
  drawList.addText(assets.uiEmphasis, "Message", {headingX, headingY}, headingSize, ink);
  const std::string count = std::to_string(session.input().size()) + " / " +
                            std::to_string(messageLimit) + " letters";
  const float countX = headingX + assets.uiEmphasis.measure("Message", headingSize).x + 16;
  drawList.addText(assets.mono, count,
                   {countX, assets.mono.centeredLineTop(headerCenter, type::caption)},
                   type::caption, secondaryInk);
  drawLightAction(drawList, assets.ui, layout.createChallenge, "Create challenge",
                  pointer, LightAction::Outline, session.input().size() >= 2);
  drawLightAction(drawList, assets.ui, layout.paste, "Paste", pointer,
                  LightAction::Quiet, session.input().size() < messageLimit);
  drawLightAction(drawList, assets.ui, layout.clear, "Clear", pointer,
                  LightAction::Quiet, !session.input().empty());
  drawLightAction(drawList, assets.uiEmphasis, layout.copy, "Copy ciphertext", pointer,
                  LightAction::Primary, !session.output().empty());

  const float tapeHeight = (bounds.height - 50) * 0.5F;
  const Rectangle plain{bounds.x + 12, bounds.y + 40, bounds.width - 24, tapeHeight};
  const Rectangle cipher{plain.x, bottom(plain), plain.width, tapeHeight};
  readout(assets, plain, "Plaintext", session.input(), false, drawList);
  readout(assets, cipher, "Ciphertext", session.output(), true, drawList);
}

void drawKey(Rectangle bounds, char letter, const Assets &assets, bool pressed,
             bool over, DrawList &drawList) {
  Vector2 keyCenter = center(bounds);
  const float radius = keyboardKeyRadius(bounds);
  if (pressed) {
    keyCenter.y += 2.0F;
  }
  drawList.addCircle({keyCenter.x, keyCenter.y + (pressed ? 1.0F : 3.0F)},
                     radius, Color{16, 21, 20});
  drawList.addCircle(keyCenter, radius, over ? Color{142, 159, 150} : Color{89, 104, 98});
  const Color face = pressed ? Color{31, 53, 45}
                             : over ? chassisHover : Color{48, 60, 56};
  drawList.addCircle(keyCenter, radius - 1, face);
  drawSurface(assets.keycap,
              {keyCenter.x - radius, keyCenter.y - radius, 2 * radius, 2 * radius},
              Color{193, 207, 200, 68}, drawList);
  drawList.addCenteredGlyph(assets.mono, letter, keyCenter, radius * 1.15F, chassisInk);
}

void drawLampboard(const Session &session, const Layout &layout,
                   const Assets &assets, DrawList &drawList) {
  const Rectangle bounds = layout.lampboard;
  const float headingCenter = bounds.y + 16;
  const float headingY = assets.uiEmphasis.centeredLineTop(headingCenter, headingSize);
  drawList.addText(assets.uiEmphasis, "Lampboard", {bounds.x + 18, headingY},
                   headingSize, chassisInk);
  const auto &trace = session.trace();
  const float radius = std::min(12.0F, layout.lampRadius);

  for (int i = 0; i < 26; ++i) {
    const Vector2 lampCenter = layout.lampCenters[idx(i)];
    const char letter = indexToChar(i);
    const bool lit = trace && trace->output == letter;
    if (lit) {
      drawList.addBloomDisc(lampCenter, radius, radius + 6,
                            Color{255, 183, 82, 75}, Color{255, 183, 82, 0});
    }
    drawList.addCircle(lampCenter, radius, lit ? amberFill : chassisWell);
    drawList.addCenteredGlyph(assets.mono, letter, lampCenter, 14,
                             lit ? ink : chassisMuted);
  }
}

void drawKeyboard(const Layout &layout, const Assets &assets, const InterfaceState &state,
                  Vector2 cursor, DrawList &drawList) {
  const Rectangle bounds = layout.keyboard;
  const float headingCenter = bounds.y + 16;
  const float headingY = assets.uiEmphasis.centeredLineTop(headingCenter, headingSize);
  drawList.addText(assets.uiEmphasis, "Keyboard", {bounds.x + 18, headingY},
                   headingSize, chassisInk);

  for (int i = 0; i < 26; ++i) {
    const Rectangle key = layout.keys[idx(i)];
    const char letter = indexToChar(i);
    const bool pressed = state.pressedKey == letter;
    const bool over = checkCollisionPointCircle(cursor, center(key), keyboardKeyRadius(key));
    drawKey(key, letter, assets, pressed, over, drawList);
  }
}

void arrowAt(Vector2 point, float direction, Color color, DrawList &drawList) {
  const float start = point.x - 4 * direction;
  drawList.addLine({start, point.y - 3}, point, 1, color);
  drawList.addLine({start, point.y + 3}, point, 1, color);
}

void traceNode(const Assets &assets, Vector2 point, char letter,
               const char *caption, bool reflector, bool lit,
               DrawList &drawList) {
  const Rectangle cell{point.x - 12, point.y - 12, 24, 24};
  const Color fill = lit ? amberFill : reflector ? controlHover : sheet;
  drawList.addBox(cell, fill, lit ? amberEdge : sheetRule, 0.42F);
  drawList.addCenteredGlyph(assets.mono, letter, point, 16, ink);
  drawList.addCenteredText(assets.ui, caption, {point.x, point.y + 21},
                           type::caption, secondaryInk);
}

void drawSignal(const Session &session, Rectangle bounds, const Assets &assets,
                DrawList &drawList) {
  const auto &trace = session.trace();
  const float labelCenter = trace ? center(bounds).y : bounds.y + 18;
  const auto headingY = assets.uiEmphasis.centeredLineTop(labelCenter, headingSize);
  drawList.addText(assets.uiEmphasis, "Signal path", {bounds.x + 24, headingY}, headingSize, ink);
  const float diagramX = bounds.x + 142;
  if (!trace) {
    const float y = assets.ui.centeredLineTop(labelCenter, type::control);
    drawList.addText(assets.ui, "Press a key to trace the circuit", {diagramX + 14, y},
                     type::control, secondaryInk);
    return;
  }
  const auto count = session.rotorCount();
  const auto columnCount = count + 3;
  struct Column {
    const char *outboundLabel = nullptr;
    const char *returnLabel = nullptr;
    char outboundLetter = 0;
    char returnLetter = 0;
  };
  std::array<Column, maximumRotorCount + 3> columns{};
  columns[0] = {"Key", "Lamp", trace->input, trace->output};
  columns[1] = {"Plug", "Plug", trace->plugboardForward, trace->output};
  for (std::size_t i = 0; i < count; ++i) {
    const auto rotor = count - 1 - i;
    const char *rName = rotorName(session, rotor);
    columns[i + 2] = {rName, rName, trace->rotorForward[i], trace->rotorBackward[rotor]};
  }
  columns[columnCount - 1] = {reflectorName(session), nullptr, trace->reflected};

  const float turn = right(bounds) - 22;
  const float slot = (turn - diagramX) / static_cast<float>(columnCount);
  const float start = diagramX + slot * 0.5F;
  const float laneCenter = center(bounds).y - 7;
  const float top = laneCenter - 21;
  const float base = laneCenter + 21;
  constexpr Color wire{129, 151, 141};

  drawList.addLine({start, top}, {turn, top}, 1, wire);
  drawList.addLine({turn, top}, {turn, base}, 1, wire);
  drawList.addLine({start, base}, {turn, base}, 1, wire);

  for (std::size_t i = 0; i < columnCount; ++i) {
    const float x = start + static_cast<float>(i) * slot;
    if (i != 0) {
      arrowAt({x - slot * 0.5F + 2, top}, 1, wire, drawList);
      arrowAt({x - slot * 0.5F - 2, base}, -1, wire, drawList);
    }
    const auto &column = columns[i];
    const bool reflector = i == columnCount - 1;
    traceNode(assets, {x, top}, column.outboundLetter, column.outboundLabel,
              reflector, false, drawList);
    if (column.returnLabel != nullptr) {
      traceNode(assets, {x, base}, column.returnLetter, column.returnLabel,
                false, i == 0, drawList);
    }
  }
}

float stepperX(const Stepper &stepper) {
  return (center(stepper.decrease).x + center(stepper.increase).x) * 0.5F;
}

void drawDeckAction(const FontAtlas &font, Rectangle bounds, std::string_view label,
                    ControlPointer pointer, bool enabled, DrawList &drawList,
                    float size = type::control) {
  if (enabled && pointer.over(bounds)) {
    drawList.addRectangleRounded(bounds, 0.4F, 8,
                                 pointer.down(bounds) ? chassisWell : chassisHover);
  }
  drawList.addCenteredText(font, label, center(bounds), size,
                           enabled ? chassisInk : chassisMuted);
}

void drawStepper(const Stepper &stepper, const std::string &value,
                 const Assets &assets, ControlPointer pointer, DrawList &drawList,
                 bool canDecrease = true, bool canIncrease = true) {
  const auto &left = stepper.decrease;
  drawList.addBox({left.x, left.y, right(stepper.increase) - left.x, left.height},
                  chassisWell, chassisRule, 0.4F);
  drawDeckAction(assets.mono, left, "−", pointer, canDecrease, drawList, 15);
  drawDeckAction(assets.mono, stepper.increase, "+", pointer, canIncrease, drawList, 15);
  drawList.addCenteredText(assets.mono, value,
                           {stepperX(stepper), center(left).y}, 15, chassisInk);
}

void drawModelButton(const FontAtlas &font, Rectangle bounds, std::string_view caption,
                      ControlPointer pointer, DrawList &drawList) {
  const bool over = pointer.over(bounds);
  drawList.addBox(bounds, over && !pointer.down(bounds) ? chassisHover : chassisWell,
                  over ? chassisMuted : chassisRule, 0.4F);
  const auto point = center(bounds);
  drawList.addCenteredText(font, caption, {point.x - 6, point.y}, type::control,
                           chassisInk);
  const float edge = right(bounds) - 11;
  drawList.addLine({edge - 3, point.y - 1}, {edge, point.y + 2}, 1.3F, chassisMuted);
  drawList.addLine({edge, point.y + 2}, {edge + 3, point.y - 1}, 1.3F, chassisMuted);
}

void drawRotors(const Session &session, const Layout &layout,
                const Assets &assets, const InterfaceState &state,
                ControlPointer pointer, DrawList &drawList) {
  const auto &first = layout.rotorRows.front();
  const float x = first.bounds.x;
  const auto count = session.rotorCount();
  const float headingY = assets.uiEmphasis.centeredLineTop(
      center(layout.rotorCountControl.decrease).y, headingSize);
  drawList.addText(assets.uiEmphasis, "Rotors", {x, headingY}, headingSize, chassisInk);
  drawModelButton(assets.ui, layout.reflectorButton, reflectorName(session), pointer,
                  drawList);
  drawStepper(layout.rotorCountControl, std::to_string(count), assets, pointer,
              drawList, count > minimumRotorCount, count < maximumRotorCount);
  const float labelsY = first.bounds.y - 12;
  drawList.addCenteredText(assets.ui, "Model", {center(first.modelButton).x, labelsY},
                           type::caption, chassisMuted);
  drawList.addCenteredText(assets.ui, "Live", {center(first.liveWindow).x, labelsY},
                           type::caption, chassisMuted);
  drawList.addCenteredText(assets.ui, "Start", {stepperX(first.start), labelsY},
                           type::caption, chassisMuted);
  drawList.addCenteredText(assets.ui, "Ring", {stepperX(first.ring), labelsY},
                           type::caption, chassisMuted);

  for (std::size_t i = 0; i < count; ++i) {
    const auto &row = layout.rotorRows[i];
    drawModelButton(assets.mono, row.modelButton, rotorName(session, i), pointer, drawList);
    const bool stepped = state.steppedRotors[i];
    drawList.addBox(row.liveWindow, stepped ? Color{71, 57, 39} : chassisWell,
                    stepped ? Color{144, 113, 73} : chassisRule, 0.25F);
    drawList.addCenteredGlyph(assets.mono, indexToChar(session.positionAt(i)),
                              center(row.liveWindow), 17, stepped ? amberFill : chassisInk);
    std::string ring = std::to_string(session.ringAt(i) + 1);
    if (ring.size() == 1) {
      ring.insert(ring.begin(), '0');
    }
    drawStepper(row.start, letterAt(session.startAt(i)), assets, pointer,
                drawList);
    drawStepper(row.ring, ring, assets, pointer, drawList);
  }
}

void drawPlugboard(const Session &session, const Layout &layout,
                   const Assets &assets, ControlPointer pointer, DrawList &drawList) {
  const auto cursor = pointer.cursor;
  const float x = layout.clearPlugboard.x;
  const auto bounds = layout.plugboard;
  const float headingCenter = bounds.y + 17;
  const float y = assets.uiEmphasis.centeredLineTop(headingCenter, headingSize);
  const auto &pairs = session.plugPairs();
  const auto selected = session.selectedPlug();
  drawList.addText(assets.uiEmphasis, "Plugboard", {x, y}, headingSize, chassisInk);
  rightText(assets.mono, std::to_string(pairs.size()) + " / 10",
            right(bounds) - 12, headingCenter, type::control, chassisMuted, drawList);

  drawList.setScissor({bounds.x + 6, bounds.y + 31, bounds.width - 12,
                        layout.clearPlugboard.y - bounds.y - 33});
  std::string hoveredLead;
  for (const auto &[first, second] : pairs) {
    const auto a = layout.plugCenters[idx(first)];
    const auto b = layout.plugCenters[idx(second)];
    const bool hover = checkCollisionPointCircle(cursor, a, layout.plugRadius) ||
                       checkCollisionPointCircle(cursor, b, layout.plugRadius);
    if (hover) {
      hoveredLead = letterAt(first) + "–" + letterAt(second);
    }

    const float dist = std::hypot(b.x - a.x, b.y - a.y);
    const float spaceBelow = layout.clearPlugboard.y - std::max(a.y, b.y);
    const float sag = std::min(18.0F + dist * 0.28F, spaceBelow * 0.68F);
    const Vector2 c1{a.x, a.y + sag};
    const Vector2 c2{b.x, b.y + sag};

    const Color cordColor = hover ? amberFill : Color{137, 159, 148, 150};
    drawList.addCubicBezier(a, c1, c2, b, hover ? 2.4F : 1.4F, cordColor);
  }

  if (selected && checkCollisionPointRec(cursor, bounds)) {
    const auto a = layout.plugCenters[idx(*selected)];
    const auto b = cursor;
    const float dist = std::hypot(b.x - a.x, b.y - a.y);
    const float sag = 15.0F + dist * 0.22F;
    const Vector2 c1{a.x, a.y + sag};
    const Vector2 c2{b.x, b.y + sag};
    drawList.addCubicBezier(a, c1, c2, b, 2, amberFill);
  }
  drawList.resetScissor();

  const float hintEdge = right(bounds) - 78;
  if (selected) {
    rightText(assets.ui, "Connect " + letterAt(*selected), hintEdge,
              headingCenter, type::caption, amberFill, drawList);
  } else if (pairs.empty()) {
    rightText(assets.ui, "Select two sockets", hintEdge, headingCenter,
              type::caption, chassisMuted, drawList);
  } else if (!hoveredLead.empty()) {
    rightText(assets.mono, hoveredLead, hintEdge, headingCenter,
              type::caption, amberFill, drawList);
  }

  for (int i = 0; i < 26; ++i) {
    const Vector2 point = layout.plugCenters[idx(i)];
    const float radius = layout.plugRadius;
    const bool connected = session.isPlugConnected(i);
    const bool active = selected == i;
    const bool over = checkCollisionPointCircle(cursor, point, radius);
    const Color collar = active || over ? amberFill
                                      : connected ? Color{115, 140, 127} : chassisRule;
    drawList.addCircle(point, radius + 1, collar);
    const Color fill = active ? amberFill : connected ? Color{54, 75, 66} : chassisWell;
    drawList.addCircle(point, radius, fill);
    drawList.addCenteredText(assets.mono, letterAt(i), point, type::caption,
                             active ? ink : chassisInk);
  }
  drawDeckAction(assets.ui, layout.clearPlugboard, "Clear leads", pointer,
                  !pairs.empty() || selected.has_value(), drawList, type::caption);
}

void drawMachineDeck(const Layout &layout, const Assets &assets, DrawList &drawList) {
  const auto bounds = layout.machine;
  drawList.addRectangleRounded({bounds.x, bounds.y + 3, bounds.width, bounds.height},
                               0.08F, 12, Color{31, 47, 40, 35});
  drawList.addRectangleRounded(bounds, 0.08F, 12, chassis);
  drawSurface(assets.enamel, insetBy(bounds, 10), Color{213, 227, 222, 27},
              drawList);

  const float seamX = (right(layout.lampboard) + layout.rotors.x) * 0.5F;
  drawList.addLine({seamX, bounds.y + 22}, {seamX, bottom(bounds) - 22}, 1,
                   chassisRule);
  const float keysY = layout.keyboard.y - 2;
  drawList.addLine({layout.keyboard.x + 18, keysY},
                   {right(layout.keyboard) - 12, keysY}, 1, chassisRule);
  const float socketsY = layout.plugboard.y - 2;
  drawList.addLine({layout.plugboard.x + 12, socketsY},
                   {right(layout.plugboard) - 12, socketsY}, 1, chassisRule);
}

void drawPresetsMenu(const Layout &layout, const Assets &assets, ControlPointer pointer,
                     DrawList &drawList) {
  const auto presets = enigma::historicalPresets();
  const Rectangle menuBounds = layout.presetsMenu;

  drawPopupFrame(drawList, menuBounds, 0.07F);

  const float titleY = assets.uiEmphasis.centeredLineTop(menuBounds.y + 17, type::control);
  drawList.addText(assets.uiEmphasis, "Historical presets", {menuBounds.x + 18, titleY},
                   type::control, ink);
  drawList.addLine({menuBounds.x + 16, menuBounds.y + 32},
                   {right(menuBounds) - 16, menuBounds.y + 32}, 1, sheetRule);

  for (std::size_t i = 0; i < presets.size(); ++i) {
    const Rectangle itemBounds = layout.presetRow(i);
    const bool over = checkCollisionPointRec(pointer.cursor, itemBounds);
    if (over) {
      drawList.addRectangleRounded(itemBounds, 0.26F, 8, controlHover);
    }

    const auto &p = presets[i];
    const float textX = itemBounds.x + 10;
    const float nameCenter = itemBounds.y + 14;
    const float nameY = assets.uiEmphasis.centeredLineTop(nameCenter, type::control);
    drawList.addText(assets.uiEmphasis, p.name, {textX, nameY}, type::control,
                     ink);
    rightText(assets.mono, p.date, right(itemBounds) - 10, nameCenter,
              type::caption, secondaryInk, drawList);

    drawWrappedText(drawList, assets.ui,
                    {textX, itemBounds.y + 25, itemBounds.width - 20,
                     itemBounds.height - 28},
                    p.description, type::caption, secondaryInk);
  }
}

void drawModelMenu(const ModelPicker &picker, const Session &session,
                    const Layout &layout, const Assets &assets, ControlPointer pointer,
                    DrawList &drawList) {
  const auto menu = picker.menu(layout);
  const auto bounds = menu.bounds;
  drawPopupFrame(drawList, bounds, 0.1F);
  const std::string title = picker.rotor ? "Rotor " + std::to_string(*picker.rotor + 1) + " model"
                                         : "Reflector model";
  const float titleY = assets.uiEmphasis.centeredLineTop(bounds.y + 20, type::body);
  drawList.addText(assets.uiEmphasis, title, {bounds.x + 12, titleY}, type::body, ink);
  drawList.addLine({bounds.x + 10, bounds.y + 34}, {right(bounds) - 10, bounds.y + 34},
                   1, sheetRule);

  const auto choices = picker.choices();
  const auto current = picker.current(session);
  for (std::size_t i = 0; i < choices.size(); ++i) {
    const auto tile = menu.option(i);
    const bool selected = static_cast<int>(i) == current;
    const auto colors = controlColors(tile, pointer, true, LightAction::Quiet, selected);
    if (colors.fill.a > 0) {
      drawList.addRectangleRounded(tile, 0.43F, 8, colors.fill);
    }
    const auto point = center(tile);
    const float labelY = assets.mono.centeredLineTop(point.y, type::control);
    drawList.addText(assets.mono, choices[i], {tile.x + 10, labelY}, type::control,
                     colors.ink);
    if (selected) {
      const float edge = right(tile) - 13;
      drawList.addLine({edge - 5, point.y}, {edge - 2, point.y + 3}, 1.4F, primary);
      drawList.addLine({edge - 2, point.y + 3}, {edge + 4, point.y - 3}, 1.4F, primary);
    }
  }
}

void drawWorkbenchMenu(const Layout &layout, const Assets &assets,
                       const AudioEngine *audio, ControlPointer pointer,
                       DrawList &drawList) {
  const auto bounds = layout.workbenchMenu;
  drawPopupFrame(drawList, bounds, 0.1F);
  const float titleY = assets.uiEmphasis.centeredLineTop(bounds.y + 18, type::control);
  drawList.addText(assets.uiEmphasis, "Tools", {bounds.x + 14, titleY}, type::control, ink);
  drawList.addLine({bounds.x + 10, bounds.y + 34},
                   {right(bounds) - 10, bounds.y + 34}, 1, sheetRule);

  const bool soundMuted = audio ? audio->isMuted() : false;
  drawLightAction(drawList, assets.ui, layout.soundToggle,
                  soundMuted ? "Sound off" : "Sound on", pointer);
  drawLightAction(drawList, assets.ui, layout.openPhoto, "Machine photo", pointer);
  drawLightAction(drawList, assets.ui, layout.keyboardHelp, "Keyboard help", pointer);
  drawLightAction(drawList, assets.ui, layout.reset, "Reset session", pointer);
}

void drawKeyboardHelp(const Layout &layout, const Assets &assets,
                      ControlPointer pointer, DrawList &drawList,
                      int screenWidth, int screenHeight) {
  const auto frame = layout.helpViewer;
  drawList.addRectangle({0, 0, static_cast<float>(screenWidth),
                         static_cast<float>(screenHeight)}, scrim);
  drawPopupFrame(drawList, frame, 0.07F);
  drawList.addText(assets.uiEmphasis, "Keyboard & controls",
                   {frame.x + 22, frame.y + 20}, type::section, ink);
  drawLightAction(drawList, assets.ui, layout.closeHelp, "Close", pointer, LightAction::Outline);

  const float left = frame.x + 22;
  const float middle = center(frame).x + 8;
  const float top = frame.y + 74;
  constexpr float line = 32;
  struct Shortcut {
    std::string_view key;
    std::string_view action;
  };
  const auto helpLine = [&](float x, float y, Shortcut shortcut) {
    drawList.addText(assets.mono, shortcut.key, {x, y}, type::caption, amberInk);
    drawList.addText(assets.ui, shortcut.action, {x + 112, y}, type::control, ink);
  };
  helpLine(left, top, {"A–Z", "Type on the machine"});
  helpLine(left, top + line, {"Backspace", "Undo the last letter"});
  helpLine(left, top + 2 * line, {"Ctrl+V", "Paste letters"});
  helpLine(left, top + 3 * line, {"Ctrl+C", "Copy all ciphertext"});
  helpLine(middle, top, {"Tab", "Move between controls"});
  helpLine(middle, top + line, {"Shift+Tab", "Move focus backward"});
  helpLine(middle, top + 2 * line, {"Arrows", "Move within a group"});
  helpLine(middle, top + 3 * line, {"Enter / Space", "Activate focused control"});
  helpLine(middle, top + 4 * line, {"Escape", "Close a menu or dialog"});
  drawWrappedText(drawList, assets.ui,
                  {left, bottom(frame) - 70, frame.width - 44, 48},
                  "Start and Ring set the pre-message rotor window and internal ring offset. Live shows the current window after the tape is replayed.",
                  type::control, secondaryInk);
}

void drawPhotoViewer(const Layout &layout, const Assets &assets, ControlPointer pointer,
                     DrawList &drawList, int screenWidth, int screenHeight) {
  const Rectangle frame = layout.photoViewer;
  drawList.addRectangle({0, 0, static_cast<float>(screenWidth),
                         static_cast<float>(screenHeight)}, scrim);
  drawPopupFrame(drawList, frame, 0.045F);
  drawList.addText(assets.uiEmphasis, "Imperial War Museum",
                   {frame.x + 18, frame.y + 19}, type::section, ink);
  drawLightAction(drawList, assets.ui, layout.closePhoto, "Close", pointer, LightAction::Outline);

  const Rectangle picture{frame.x + 16, frame.y + 56, frame.width - 32,
                          frame.height - 95};
  if (assets.photoAvailable && assets.photoTextureId != 0) {
    const float width = static_cast<float>(assets.photoWidth);
    const float height = static_cast<float>(assets.photoHeight);
    const float scale =
        std::min(picture.width / width, picture.height / height);
    const auto point = center(picture);
    const Rectangle target{point.x - width * scale * 0.5F,
                           point.y - height * scale * 0.5F, width * scale,
                           height * scale};
    drawList.addTexturedQuad(assets.photoTextureId, {0, 0, width, height},
                             target, white, {width, height});
  } else {
    drawList.addCenteredText(assets.ui, "Photograph unavailable", center(picture),
                             type::body, secondaryInk);
  }
  drawList.addCenteredText(assets.ui, "Karsten Sperling · Public domain",
                           {center(frame).x, bottom(frame) - 18},
                           type::control, secondaryInk);
}

} // namespace

bool loadFontWithFallback(FontAtlas &atlas, const std::string &root,
                          const std::string &primaryFace, int size,
                          std::span<const uint32_t> extraCodepoints) {
  const std::vector<std::string> searchFaces = {
      primaryFace, type::uiFace, type::monoFace, type::titleFace,
      type::emphasisFace, "Montserrat-Medium.ttf", "JetBrainsMono-Medium.ttf"};

  for (const auto &face : searchFaces) {
    if (atlas.load(root + face, size, extraCodepoints)) {
      if (face != primaryFace) {
        std::clog << "[Assets] Font '" << primaryFace
                  << "' unavailable, using fallback '" << face << "'"
                  << '\n';
      }
      return true;
    }
  }
  return false;
}

namespace {

int scaledFontSize(int baseSize, float dpiScale) {
  const float clamped = std::clamp(dpiScale, 1.0F, 4.0F);
  return std::max(1, static_cast<int>(std::lround(static_cast<float>(baseSize) *
                                                  clamped)));
}

void uploadAtlas(VulkanRenderer &renderer, FontAtlas &atlas) {
  if (!atlas.bitmap().empty()) {
    atlas.setTextureId(renderer.createTexture(
        atlas.bitmap().data(), atlas.atlasWidth(), atlas.atlasHeight(), false,
        true));
  }
}

bool loadFontAtlases(VulkanRenderer &renderer, Assets &assets,
                    const std::string &root, float dpiScale) {
  if (!loadFontWithFallback(assets.title, root, type::titleFace,
                            scaledFontSize(64, dpiScale)) ||
      !loadFontWithFallback(assets.ui, root, type::uiFace,
                            scaledFontSize(48, dpiScale), controlGlyphs) ||
      !loadFontWithFallback(assets.uiEmphasis, root, type::emphasisFace,
                            scaledFontSize(48, dpiScale), controlGlyphs) ||
      !loadFontWithFallback(assets.mono, root, type::monoFace,
                            scaledFontSize(44, dpiScale), controlGlyphs)) {
    return false;
  }

  for (auto *atlas : {&assets.title, &assets.ui, &assets.uiEmphasis, &assets.mono}) {
    uploadAtlas(renderer, *atlas);
  }
  return !renderer.isInitialized() || assets.fontTexturesReady();
}

ImageTexture uploadImage(VulkanRenderer &renderer, const DecodedImage &image) {
  if (!image.valid) {
    return {};
  }
  return {renderer.createTexture(image.rgba.data(), image.width, image.height,
                                 true, false),
          {static_cast<float>(image.width), static_cast<float>(image.height)}};
}

void destroyFontTextures(VulkanRenderer &renderer, const Assets &assets) {
  for (auto id : {assets.title.textureId(), assets.ui.textureId(),
                  assets.uiEmphasis.textureId(), assets.mono.textureId()}) {
    if (id != 0) {
      renderer.destroyTexture(id);
    }
  }
}

} // namespace

Assets loadAssets(VulkanRenderer &renderer, const std::string &assetDir,
                  float dpiScale) {
  const std::string root =
      (assetDir.empty() ? resolveAssetDirectory() : assetDir) + "/";

  Assets assets{};
  assets.fontsLoaded = loadFontAtlases(renderer, assets, root, dpiScale);
  if (!assets.fontsLoaded) {
    return assets;
  }

  const auto photo = decodeJpeg(root + "Enigma-Imperial-War-Museum.jpg");
  assets.photoWidth = photo.width;
  assets.photoHeight = photo.height;
  assets.photoTextureId = uploadImage(renderer, photo).id;
  assets.photoAvailable = (assets.photoTextureId != 0);
  assets.brandMark = uploadImage(renderer, decodeTgaSprite(root + "enigma-mark.tga"));
  assets.enamel = uploadImage(renderer, decodeJpeg(root + "workbench-enamel.jpg"));
  assets.keycap = uploadImage(renderer, decodeTgaSprite(root + "workbench-keycap.tga"));
  assets.tapePaper = uploadImage(renderer, decodeJpeg(root + "workbench-paper.jpg"));

  return assets;
}

bool reloadFontAtlases(VulkanRenderer &renderer, Assets &assets, float dpiScale,
                       const std::string &assetDir) {
  const std::string root =
      (assetDir.empty() ? resolveAssetDirectory() : assetDir) + "/";

  Assets next;
  if (!loadFontAtlases(renderer, next, root, dpiScale)) {
    destroyFontTextures(renderer, next);
    return false;
  }
  destroyFontTextures(renderer, assets);
  assets.title = std::move(next.title);
  assets.ui = std::move(next.ui);
  assets.uiEmphasis = std::move(next.uiEmphasis);
  assets.mono = std::move(next.mono);
  assets.fontsLoaded = true;
  return true;
}

void unloadAssets(VulkanRenderer &renderer, const Assets &assets) {
  destroyFontTextures(renderer, assets);
  for (const auto id : {assets.photoTextureId, assets.brandMark.id, assets.enamel.id,
                        assets.keycap.id, assets.tapePaper.id}) {
    if (id != 0) {
      renderer.destroyTexture(id);
    }
  }
}

void drawPageHeader(DrawList &draw, const Assets &assets, Rectangle body,
                    std::string_view page) {
  constexpr float markSize = 38.0F;
  constexpr float wordmarkSize = 38.0F;
  const float left = body.x;
  const float headerCenter = center(decipherLauncher(body)).y;
  drawSurface(assets.brandMark,
              {left, headerCenter - markSize / 2, markSize, markSize}, white, draw);
  const float titleX = assets.brandMark.id != 0 ? left + markSize + 12 : left;
  const float titleY = assets.title.centeredLineTop(headerCenter - 2, wordmarkSize);
  draw.addText(assets.title, "Enigma", {titleX, titleY}, wordmarkSize, ink);
  const float captionX = titleX + assets.title.measure("Enigma", wordmarkSize).x + 14;
  draw.addText(assets.ui, page,
               {captionX, assets.ui.centeredLineTop(headerCenter + 2, type::body)},
               type::body, secondaryInk);
  draw.addLine({left, 74}, {right(body), 74}, 1, sheetRule);
}

void drawWorkbench(const Session &session, const Layout &layout,
                   const Assets &assets, const InterfaceState &state,
                   Vector2 cursor, DrawList &drawList, int screenWidth,
                   int screenHeight, const AudioEngine *audio) {
  const ControlPointer pointer{cursor, state.pointerPress};
  const auto controls = state.hasOverlay() ? ControlPointer{} : pointer;
  const float left = layout.content.x;
  drawList.addRectangle({0, 0, static_cast<float>(screenWidth),
                         static_cast<float>(screenHeight)}, canvas);
  drawPageHeader(drawList, assets, layout.content, "Workbench");

  drawLightAction(drawList, assets.ui, layout.presetsButton, "Presets",
                  state.presetsOpen ? pointer : controls, LightAction::Quiet,
                  true, state.presetsOpen);
  drawLightAction(drawList, assets.ui, layout.workbenchMenuButton, "Tools",
                  state.workbenchMenuOpen ? pointer : controls, LightAction::Quiet,
                  true, state.workbenchMenuOpen);

  drawMachineDeck(layout, assets, drawList);
  drawLampboard(session, layout, assets, drawList);
  drawKeyboard(layout, assets, state, controls.cursor, drawList);
  drawRotors(session, layout, assets, state, controls, drawList);
  drawPlugboard(session, layout, assets, controls, drawList);
  drawMessage(session, layout, assets, controls, drawList);
  drawSignal(session, layout.signal, assets, drawList);

  if (const auto status = state.status.current(); !status.empty()) {
    const float footer = session.trace() ? bottom(layout.signal) : layout.signal.y + 32;
    drawWrappedText(drawList, assets.ui, {left + 24, footer + 1, layout.content.width - 48, 34},
                    status, type::control, statusInk(state.status.tone));
  }

  if (state.presetsOpen) {
    drawPresetsMenu(layout, assets, pointer, drawList);
  }

  if (state.workbenchMenuOpen) {
    drawWorkbenchMenu(layout, assets, audio, pointer, drawList);
  }

  if (state.modelPicker) {
    drawModelMenu(*state.modelPicker, session, layout, assets, pointer, drawList);
  }

  if (state.photoOpen) {
    drawPhotoViewer(layout, assets, pointer, drawList, screenWidth,
                    screenHeight);
  }
  if (state.helpOpen) {
    drawKeyboardHelp(layout, assets, pointer, drawList, screenWidth,
                     screenHeight);
  }
  if (const auto focused = workbenchFocus(session, layout, state)) {
    if (!state.hasOverlay() && checkCollisionPointRec(center(*focused), layout.machine)) {
      drawList.addFocusOutline(*focused, chassisFocus);
    } else {
      drawList.addFocusOutline(*focused, focus);
    }
  }
}

} // namespace workbench
