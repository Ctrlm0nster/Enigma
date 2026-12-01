#include "Layout.hpp"

#include "Charactermap.hpp"

#include <algorithm>
#include <cmath>
#include <string_view>

namespace workbench {
namespace {

constexpr float toolbarGap = 10;
constexpr float toolbarHeight = 38;
constexpr float presetRowHeight = 66;
constexpr float utilityRowHeight = 40;
constexpr float modelMenuWidth = 256;
constexpr float modelMenuHeader = 42;
constexpr float modelOptionHeight = 34;
constexpr float modelOptionGap = 6;
constexpr float modelMenuInset = 10;
constexpr std::size_t modelColumns = 2;

Stepper makeStepper(float x, float y, float width, float height = 28.0F) {
  constexpr float button = 28;
  return {{x, y, button, height}, {x + width - button, y, button, height}};
}

void placeTypewriter(Layout &layout) {
  constexpr std::array<std::string_view, 3> rows{"QWERTZUIO", "ASDFGHJK",
                                                 "PYXCVBNML"};
  constexpr float header = 34;
  constexpr float footer = 9;
  const float centerX = center(layout.keyboard).x;
  const float stepX = std::min(64.0F, (layout.keyboard.width - 42) / 9);
  const Rectangle lamps = layout.lampboard;
  const Rectangle keys = layout.keyboard;
  const float lampStep = std::min(38.0F, (lamps.height - header - footer) / 3);
  const float keyStep = std::min(52.0F, (keys.height - header - footer) / 3);
  const float lampY = center(lamps).y + (header - footer) / 2;
  const float keyY = center(keys).y + (header - footer) / 2;
  const float keySize = std::min(44.0F, keyStep - 3);
  layout.lampRadius = std::min(15.0F, lampStep * 0.39F);
  for (std::size_t row = 0; row < rows.size(); ++row) {
    const float rowWidth = static_cast<float>(rows[row].size() - 1) * stepX;
    const float rowOffset = static_cast<float>(row) - 1;
    for (std::size_t column = 0; column < rows[row].size(); ++column) {
      const auto letter = idx(charToIndex(rows[row][column]));
      const float x = centerX - rowWidth * 0.5F + static_cast<float>(column) * stepX;
      layout.lampCenters[letter] = {x, lampY + rowOffset * lampStep};
      layout.keys[letter] = {x - keySize * 0.5F,
                             keyY + rowOffset * keyStep - keySize * 0.5F,
                             keySize, keySize};
    }
  }
}

void placeRotorControls(Layout &layout, std::size_t count, float rowHeight) {
  const auto bounds = insetBy(layout.rotors, 12);
  const float headerY = layout.rotors.y + 4;
  layout.reflectorButton = {bounds.x + 69, headerY + 1, 108, 26};
  layout.rotorCountControl = makeStepper(right(bounds) - 82, headerY, 82);

  constexpr float modelWidth = 66;
  constexpr float liveWidth = 34;
  constexpr float stepperWidth = 80;
  const float controlHeight = std::min(26.0F, rowHeight - 2.0F);

  for (std::size_t i = 0; i < count; ++i) {
    const float y = layout.rotors.y + 52 + static_cast<float>(i) * rowHeight;
    const float btnY = y + (rowHeight - controlHeight) * 0.5F;
    layout.rotorRows[i] = {
        .bounds = {bounds.x, y, bounds.width, rowHeight},
        .modelButton = {bounds.x, btnY, modelWidth, controlHeight},
        .start = makeStepper(right(bounds) - 2 * stepperWidth - 12, btnY,
                             stepperWidth, controlHeight),
        .ring = makeStepper(right(bounds) - stepperWidth, btnY,
                            stepperWidth, controlHeight),
        .liveWindow = {bounds.x + modelWidth + 19, btnY, liveWidth, controlHeight}};
  }
}

void placePlugboard(Layout &layout) {
  const auto bounds = insetBy(layout.plugboard, 12);
  const float columnWidth = bounds.width / 9;
  const float buttonY = bottom(bounds) - 26;
  const float firstSocketY = layout.plugboard.y + 40;
  const float lastSocketY = buttonY - 15;
  const float socketRowStep = std::min(38.0F, (lastSocketY - firstSocketY) / 2);
  const float middleRow = (firstSocketY + lastSocketY) / 2;
  layout.plugRadius = std::min(12.0F, socketRowStep * 0.5F - 2.0F);
  for (int i = 0; i < 26; ++i) {
    const int row = i / 9;
    const float column = static_cast<float>(i % 9) + (row == 2 ? 1.0F : 0.5F);
    layout.plugCenters[idx(i)] = {bounds.x + column * columnWidth,
                                  middleRow + static_cast<float>(row - 1) * socketRowStep};
  }

  layout.clearPlugboard = {bounds.x, buttonY, bounds.width, 26};
}

} // namespace

Vector2 UiViewport::toLayout(Vector2 point) const {
  return {point.x * static_cast<float>(width) / static_cast<float>(windowWidth),
          point.y * static_cast<float>(height) / static_cast<float>(windowHeight)};
}

UiViewport makeUiViewport(int windowWidth, int windowHeight) {
  windowWidth = std::max(windowWidth, 1);
  windowHeight = std::max(windowHeight, 1);
  const float width = static_cast<float>(windowWidth);
  const float height = static_cast<float>(windowHeight);
  constexpr float maxScale = 1.5F;
  const float fit = std::min(width / defaultWidth, height / defaultHeight);
  const float scale = std::clamp(fit, 1.0F, maxScale);
  return {windowWidth, windowHeight, static_cast<int>(std::lround(width / scale)),
          static_cast<int>(std::lround(height / scale))};
}

Rectangle Layout::presetRow(std::size_t index) const {
  return {presetsMenu.x + 8, presetsMenu.y + 34 + static_cast<float>(index) * presetRowHeight,
          presetsMenu.width - 16, presetRowHeight - 4};
}

Rectangle Layout::utilityRow(std::size_t index) const {
  return {workbenchMenu.x + 8,
          workbenchMenu.y + 38 + static_cast<float>(index) * utilityRowHeight,
          workbenchMenu.width - 16, utilityRowHeight - 4};
}

Rectangle ModelMenuLayout::option(std::size_t index) const {
  const float column = static_cast<float>(index % modelColumns);
  const float row = static_cast<float>(index / modelColumns);
  const float width = (bounds.width - 2 * modelMenuInset - modelOptionGap) /
                      static_cast<float>(modelColumns);
  return {bounds.x + modelMenuInset + column * (width + modelOptionGap),
          bounds.y + modelMenuHeader + row * (modelOptionHeight + modelOptionGap),
          width, modelOptionHeight};
}

ModelMenuLayout Layout::modelMenu(Rectangle opener, std::size_t choices) const {
  const auto rows = (choices + modelColumns - 1) / modelColumns;
  const float height = modelMenuHeader + static_cast<float>(rows) *
      (modelOptionHeight + modelOptionGap) - modelOptionGap + modelMenuInset;
  const float x = std::min(opener.x, right(content) - modelMenuWidth);
  const float y = std::min(bottom(opener) + 6, bottom(content) - height);
  return {{x, y, modelMenuWidth, height}};
}

Rectangle decipherLauncher(Rectangle content) {
  constexpr float width = 106;
  constexpr float menuWidth = 122;
  return {right(content) - menuWidth - toolbarGap - width, 24, width,
          toolbarHeight};
}

Layout makeLayout(int screenWidth, int screenHeight, std::size_t rotorCount) {
  rotorCount = std::clamp(rotorCount, minimumRotorCount, maximumRotorCount);
  Layout layout{};
  layout.screenWidth = screenWidth;
  layout.screenHeight = screenHeight;
  const float width = static_cast<float>(screenWidth);
  const float height = static_cast<float>(screenHeight);
  const float contentWidth = std::min(width - 48.0F, 1500.0F);
  const float left = (width - contentWidth) / 2;
  constexpr float gap = 12;
  constexpr float top = 88;
  const float availableHeight = height - top - 36;
  const float extraHeight = std::clamp(height - minimumHeight, 0.0F, 240.0F);
  const float machineHeight = std::clamp(365.0F + extraHeight * 0.45F,
                                         365.0F, 470.0F);
  const float messageHeight = std::clamp(116.0F + extraHeight * 0.32F,
                                         116.0F, 180.0F);
  const float signalHeight = std::min(118.0F,
      availableHeight - machineHeight - messageHeight - 2 * gap);

  layout.content = {left, top, contentWidth, machineHeight + messageHeight +
                                            signalHeight + 2 * gap};
  layout.machine = {left, top, contentWidth, machineHeight};
  layout.message = {left, bottom(layout.machine) + gap, contentWidth, messageHeight};
  layout.signal = {left, bottom(layout.message) + gap, contentWidth, signalHeight};

  constexpr float deckPadding = 14;
  constexpr float columnGap = 18;
  constexpr float sectionGap = 8;
  const auto deckBounds = insetBy(layout.machine, deckPadding);
  const float sideWidth = std::clamp(contentWidth * 0.34F, 360.0F, 430.0F);
  const float mainWidth = deckBounds.width - sideWidth - columnGap;
  const float lampboardHeight = std::clamp(deckBounds.height * 0.40F, 126.0F, 174.0F);
  layout.lampboard = {deckBounds.x, deckBounds.y, mainWidth, lampboardHeight};
  layout.keyboard = {deckBounds.x, bottom(layout.lampboard) + sectionGap, mainWidth,
                     deckBounds.height - lampboardHeight - sectionGap};

  const float rightX = right(deckBounds) - sideWidth;
  const float maximumRotorHeight = deckBounds.height - 142.0F - sectionGap;
  const float rotorRowHeight = std::clamp(
      (maximumRotorHeight - 64.0F) / static_cast<float>(rotorCount), 24.0F, 36.0F);
  const float rotorHeight = std::min(maximumRotorHeight,
      64.0F + static_cast<float>(rotorCount) * rotorRowHeight);
  layout.rotors = {rightX, deckBounds.y, sideWidth, rotorHeight};
  layout.plugboard = {rightX, bottom(layout.rotors) + sectionGap, sideWidth,
                      deckBounds.height - rotorHeight - sectionGap};

  const float messageEdge = right(layout.message) - 14;
  const float actionY = layout.message.y + 7;
  layout.copy = {messageEdge - 143.0F, actionY, 143.0F, 30};
  layout.clear = {layout.copy.x - 73, layout.copy.y, 63, layout.copy.height};
  layout.paste = {layout.clear.x - 74, layout.copy.y, 64, layout.copy.height};
  layout.createChallenge = {layout.paste.x - 142, layout.copy.y, 132,
                            layout.copy.height};

  const auto launcher = decipherLauncher(layout.content);
  layout.presetsButton = {launcher.x - toolbarGap - 100, launcher.y, 100, toolbarHeight};
  layout.workbenchMenuButton = {right(layout.content) - 122, launcher.y, 122,
                                toolbarHeight};
  layout.workbenchMenu = {right(layout.workbenchMenuButton) - 238,
                          bottom(layout.workbenchMenuButton) + 8, 238,
                          38 + 4 * utilityRowHeight + 8};
  layout.soundToggle = layout.utilityRow(0);
  layout.openPhoto = layout.utilityRow(1);
  layout.keyboardHelp = layout.utilityRow(2);
  layout.reset = layout.utilityRow(3);
  constexpr float menuWidth = 400;
  const auto presetCount = static_cast<float>(enigma::historicalPresets().size());
  layout.presetsMenu = {right(layout.presetsButton) - menuWidth, bottom(layout.presetsButton) + 8,
                        menuWidth, 42 + presetCount * presetRowHeight};
  const float viewerHeight = height - 48;
  const float viewerWidth = std::min(586.0F, viewerHeight * 0.80F);
  layout.photoViewer = {(width - viewerWidth) / 2, 24, viewerWidth,
                        viewerHeight};
  layout.closePhoto = {layout.photoViewer.x + viewerWidth - 76, 37, 62, 30};
  const float helpWidth = std::min(650.0F, width - 48.0F);
  const float helpHeight = std::min(354.0F, height - 48.0F);
  layout.helpViewer = {(width - helpWidth) / 2, (height - helpHeight) / 2,
                       helpWidth, helpHeight};
  layout.closeHelp = {right(layout.helpViewer) - 76, layout.helpViewer.y + 13,
                      62, 30};

  placeTypewriter(layout);
  placeRotorControls(layout, rotorCount, rotorRowHeight);
  placePlugboard(layout);
  return layout;
}

} // namespace workbench
