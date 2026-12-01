/**
 * @file Input.hpp
 * @brief Input event handling, hotkey dispatching, and transient status alerts.
 */

#pragma once

#include "EnigmaSettings.hpp"
#include "Geometry.hpp"

#include <array>
#include <chrono>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace workbench {

class Session;
struct Layout;
struct ModelMenuLayout;
class AudioEngine;

/**
 * @struct Status
 * @brief Manages transient on-screen notification messages with expiration timers.
 */
struct Status {
  std::string message;
  std::chrono::steady_clock::time_point expiresAt{};
  StatusTone tone = StatusTone::Info;

  void show(std::string_view value, StatusTone nextTone = StatusTone::Info);
  std::string_view current() const;
  bool isExpired() const;
  double secondsRemaining() const;
};

struct ModelPicker {
  std::optional<std::size_t> rotor; ///< Empty when choosing a reflector.

  std::span<const char *const> choices() const;
  ModelMenuLayout menu(const Layout &layout) const;
  int current(const Session &session) const;
};

/**
 * @struct InterfaceState
 * @brief Holds modal state and status alert system.
 */
struct InterfaceState {
  Status status;
  bool photoOpen = false;
  bool helpOpen = false;
  bool presetsOpen = false;
  bool workbenchMenuOpen = false;
  std::optional<ModelPicker> modelPicker;
  std::optional<char> pressedKey;
  std::array<bool, enigma::maximumRotorCount> steppedRotors{};
  std::optional<Vector2> pointerPress;
  int focusedControl = -1;
  int focusedModal = -1;
  bool clearSavedSessionRequested = false;

  bool hasOverlay() const {
    return photoOpen || helpOpen || presetsOpen || workbenchMenuOpen ||
           modelPicker.has_value();
  }
};

enum class EventType {
  Key,
  Char,
  MouseButton,
  CursorPos,
  Scroll,
  Activate,
  WindowResize,
  WindowClose
};

struct InputEvent {
  EventType type{EventType::Key};
  int key{0};
  int scancode{0};
  int action{0}; // 0 = release, 1 = press, 2 = repeat
  int mods{0};   // 1 = shift, 2 = control, 4 = alt, 8 = super
  uint32_t codepoint{0};
  int button{0}; // 0 = left, 1 = right, 2 = middle
  Vector2 cursor{};
  int width{0};
  int height{0};
  double scrollY{0};
};

struct PlatformContext {
  std::function<bool(std::string_view)> setClipboard;
  std::function<std::string()> getClipboard;
};

struct KeyboardNavigation {
  bool handled = false;
  std::optional<Vector2> activation;
};

Vector2 arrowDirection(int key);
KeyboardNavigation navigateWorkbench(const Session &session, const Layout &layout,
                                      InterfaceState &state, const InputEvent &event);
std::optional<Rectangle> workbenchFocus(const Session &session, const Layout &layout,
                                       const InterfaceState &state);
void rememberDecipherOpener(InterfaceState &state, const Layout &layout, Vector2 point);
void clearDisabledWorkbenchFocus(const Session &session, const Layout &layout,
                                 InterfaceState &state);

/**
 * @brief Handles an ordered event and updates session/state/layout.
 * @return True if a visual change requires redrawing.
 */
bool handleEvent(Session &session, Layout &layout, InterfaceState &state,
                 const InputEvent &event, const PlatformContext &platform,
                 bool &shouldClose, AudioEngine *audio = nullptr);

} // namespace workbench
