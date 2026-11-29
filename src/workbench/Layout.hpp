/**
 * @file Layout.hpp
 * @brief Dynamic layout geometry calculation for Enigma Workbench UI.
 *
 * Computes bounding boxes, widget geometry, button hitboxes, keyboard button locations,
 * and photo preview bounds across responsive window dimensions.
 */

#pragma once

#include "Geometry.hpp"
#include "Session.hpp"

#include <array>

namespace workbench {

inline constexpr int minimumWidth = 1080;   ///< Minimum supported window width.
inline constexpr int minimumHeight = 720;   ///< Minimum supported window height.
inline constexpr int defaultWidth = 1320;   ///< Initial logical window width.
inline constexpr int defaultHeight = 840;   ///< Initial logical window height.

inline constexpr float keyboardKeyRadius(Rectangle key) {
  return key.width * 0.44F;
}

/**
 * @struct Stepper
 * @brief Represents a paired decrement/increment control hitbox.
 */
struct Stepper {
  Rectangle decrease; ///< Decrement button bounds (-).
  Rectangle increase; ///< Increment button bounds (+).
};

/**
 * @struct RotorRow
 * @brief Layout geometry for a single rotor row in the control panel.
 */
struct RotorRow {
  Rectangle bounds;      ///< Total bounding box of the rotor row.
  Rectangle modelButton; ///< Rotor type selector button (e.g. I..VIII, Beta, Gamma).
  Stepper start;         ///< Starting position adjustment stepper.
  Stepper ring;          ///< Ringstellung adjustment stepper.
  Rectangle liveWindow;  ///< Currently visible live letter window.
};

struct ModelMenuLayout {
  Rectangle bounds;

  Rectangle option(std::size_t index) const;
};

/**
 * @struct Layout
 * @brief Comprehensive UI coordinate and bounding box hierarchy.
 */
struct Layout {
  int screenWidth{0};       ///< Logical window width.
  int screenHeight{0};      ///< Logical window height.
  Rectangle content;        ///< Centered main content area.
  Rectangle message;        ///< Tape display card.
  Rectangle signal;         ///< Electrical signal trace card.
  Rectangle lampboard;      ///< Dedicated 26-bulb incandescent lampboard card.
  Rectangle keyboard;       ///< Typewriter keyboard card.
  Rectangle machine;        ///< Bounds of the settings column.
  Rectangle rotors;         ///< Rotor settings panel.
  Rectangle plugboard;      ///< Plugboard panel.
  Rectangle photo;          ///< Museum photo preview box.
  Rectangle openPhoto;      ///< Open photo modal button.
  Rectangle soundToggle;    ///< Audio mute/unmute toggle button.
  Rectangle presetsButton;  ///< WWII Tagesschlüssel presets button.
  Rectangle reflectorButton; ///< Interactive reflector selector button.
  Rectangle photoViewer;    ///< Full photo modal window.
  Rectangle closePhoto;     ///< Close photo modal button.
  Rectangle createChallenge; ///< Opens a challenge from the message.
  Rectangle paste;          ///< Paste clipboard button.
  Rectangle copy;           ///< Copy ciphertext button.
  Rectangle clear;          ///< Clear tape button.
  Rectangle reset;          ///< Reset machine button.
  Rectangle clearPlugboard; ///< Clear all plugboard leads button.
  Rectangle presetsMenu;    ///< Historical presets menu bounds.
  Stepper rotorCountControl; ///< Add or remove the rightmost rotor.

  std::array<RotorRow, maximumRotorCount> rotorRows; ///< Active rotor rows come first.
  std::array<Vector2, 26> lampCenters;        ///< Center coordinates for 26 incandescent lamps.
  float lampRadius{16.0F};                    ///< Radius of each circular lamp.
  std::array<Rectangle, 26> keys;             ///< Bounds for 26 keyboard keys.
  std::array<Vector2, 26> plugCenters;        ///< Center coordinates for 26 plugboard sockets.

  float plugRadius;     ///< Radius for plugboard socket circles.

  Rectangle presetRow(std::size_t index) const;
  ModelMenuLayout modelMenu(Rectangle opener, std::size_t choices) const;
};

Rectangle decipherLauncher(Rectangle content);

/**
 * @brief Computes a complete UI layout given target window dimensions.
 *
 * @param screenWidth Current logical window width.
 * @param screenHeight Current logical window height.
 * @param rotorCount Number of active rotor rows.
 * @return Computed Layout structure.
 */
Layout makeLayout(int screenWidth, int screenHeight, std::size_t rotorCount);

} // namespace workbench
