#include "Input.hpp"

#include "AudioEngine.hpp"
#include "Charactermap.hpp"
#include "Layout.hpp"
#include "Navigation.hpp"
#include "Session.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <cstdint>

namespace workbench {
namespace {

constexpr int KeyEscape = 256;
constexpr int KeyBackspace = 259;
constexpr int KeyC = 67;
constexpr int KeyV = 86;
constexpr unsigned ModControl = 0x0002U;
constexpr int ActionRelease = 0;
constexpr int ActionPress = 1;
constexpr int ActionRepeat = 2;
constexpr int MouseButtonLeft = 0;

enum Control : int {
  Presets, Decipher, Utilities, Challenge, Paste, Clear, Copy,
  Reflector, FewerRotors, MoreRotors, ClearLeads,
  RotorControls = 20, Sockets = 60, LetterKeys = 90,
  PresetChoices = 120, UtilityChoices = 140, ClosePhoto = 150,
  CloseHelp = 151, ModelChoices = 160
};

enum Group : std::uint8_t {
  Rotors = 1, Plugboard, Keyboard, PresetMenu, UtilityMenu, ModelMenu
};

int rotorModelControl(std::size_t rotor) {
  return RotorControls + static_cast<int>(rotor) * 5;
}

FocusTargets workbenchTargets(const Session &session, const Layout &layout,
                              const InterfaceState &state) {
  if (state.photoOpen) {
    return {{ClosePhoto, layout.closePhoto}};
  }
  if (state.helpOpen) {
    return {{CloseHelp, layout.closeHelp}};
  }
  FocusTargets targets;
  if (state.presetsOpen) {
    const auto count = enigma::historicalPresets().size();
    for (std::size_t i = 0; i < count; ++i) {
      targets.push_back({PresetChoices + static_cast<int>(i), layout.presetRow(i), PresetMenu});
    }
    return targets;
  }
  if (state.modelPicker) {
    const auto menu = state.modelPicker->menu(layout);
    const auto count = state.modelPicker->choices().size();
    for (std::size_t i = 0; i < count; ++i) {
      targets.push_back({ModelChoices + static_cast<int>(i), menu.option(i), ModelMenu});
    }
    return targets;
  }
  if (state.workbenchMenuOpen) {
    for (std::size_t i = 0; i < 4; ++i) {
      targets.push_back({UtilityChoices + static_cast<int>(i),
                         layout.utilityRow(i), UtilityMenu});
    }
    return targets;
  }

  targets.reserve(92);
  const auto add = [&](int id, Rectangle bounds, bool enabled = true) {
    if (enabled) {
      targets.push_back({id, bounds});
    }
  };
  const auto addRotor = [&](int id, Rectangle bounds) {
    targets.push_back({id, bounds, Rotors, true});
  };
  add(Presets, layout.presetsButton);
  add(Decipher, decipherLauncher(layout.content));
  add(Utilities, layout.workbenchMenuButton);
  add(Challenge, layout.createChallenge, session.input().size() >= 2);
  add(Paste, layout.paste, session.input().size() < messageLimit);
  add(Clear, layout.clear, !session.input().empty());
  add(Copy, layout.copy, !session.output().empty());

  addRotor(Reflector, layout.reflectorButton);
  if (session.rotorCount() > minimumRotorCount) {
    addRotor(FewerRotors, layout.rotorCountControl.decrease);
  }
  if (session.rotorCount() < maximumRotorCount) {
    addRotor(MoreRotors, layout.rotorCountControl.increase);
  }
  for (std::size_t i = 0; i < session.rotorCount(); ++i) {
    const auto &row = layout.rotorRows[i];
    const int base = rotorModelControl(i);
    addRotor(base, row.modelButton);
    addRotor(base + 1, row.start.decrease);
    addRotor(base + 2, row.start.increase);
    addRotor(base + 3, row.ring.decrease);
    addRotor(base + 4, row.ring.increase);
  }

  for (std::size_t i = 0; i < layout.plugCenters.size(); ++i) {
    const auto point = layout.plugCenters[i];
    const float radius = layout.plugRadius;
    targets.push_back({Sockets + static_cast<int>(i),
                       {point.x - radius, point.y - radius, 2 * radius, 2 * radius},
                       Plugboard, true});
  }
  add(ClearLeads, layout.clearPlugboard, !session.plugPairs().empty() || session.selectedPlug());
  for (const char letter : std::string_view("QWERTZUIOASDFGHJKPYXCVBNML")) {
    const auto index = charToIndex(letter);
    targets.push_back({LetterKeys + index, layout.keys[idx(index)], Keyboard, true});
  }
  return targets;
}

void closeWorkbenchModal(InterfaceState &state) {
  state.photoOpen = false;
  state.helpOpen = false;
  state.presetsOpen = false;
  state.workbenchMenuOpen = false;
  state.modelPicker.reset();
  state.focusedModal = -1;
}

void openModelPicker(InterfaceState &state, const Session &session,
                     std::optional<std::size_t> rotor = {}) {
  state.modelPicker = ModelPicker{rotor};
  state.focusedControl = rotor ? rotorModelControl(*rotor) : Reflector;
  const int current = state.modelPicker->current(session);
  const bool available = current >= 0 && static_cast<std::size_t>(current) < state.modelPicker->choices().size();
  state.focusedModal = ModelChoices + (available ? current : 0);
}

void selectModel(Session &session, InterfaceState &state, const Layout &layout,
                 Vector2 cursor, AudioEngine *audio) {
  const auto picker = *state.modelPicker;
  const auto menu = picker.menu(layout);
  if (!checkCollisionPointRec(cursor, menu.bounds)) {
    closeWorkbenchModal(state);
    return;
  }
  const auto choices = picker.choices();
  for (std::size_t i = 0; i < choices.size(); ++i) {
    if (!checkCollisionPointRec(cursor, menu.option(i))) {
      continue;
    }
    const auto index = static_cast<int>(i);
    if (index != picker.current(session)) {
      state.steppedRotors.fill(false);
      if (picker.rotor) {
        session.setRotorType(*picker.rotor, index);
        state.status.show("Rotor " + std::to_string(*picker.rotor + 1) +
                          " set to " + choices[i]);
      } else {
        session.setReflectorIndex(index);
        state.status.show(std::string("Using ") + choices[i]);
      }
      if (audio) {
        audio->play(SoundEffect::RotorStep);
      }
    }
    closeWorkbenchModal(state);
    return;
  }
}

void copyOutput(const Session &session, Status &status,
                const PlatformContext &platform) {
  if (!session.output().empty()) {
    const bool copied = platform.setClipboard && platform.setClipboard(session.output());
    status.show(copied ? "Ciphertext copied" : "Could not copy ciphertext",
                copied ? StatusTone::Success : StatusTone::Error);
  }
}

void pasteInput(Session &session, Status &status,
                const PlatformContext &platform, AudioEngine *audio = nullptr,
                InterfaceState *state = nullptr) {
  if (state) {
    state->steppedRotors.fill(false);
  }
  if (session.input().size() >= messageLimit) {
    status.show("Message tape is full", StatusTone::Error);
    return;
  }
  if (!platform.getClipboard) {
    status.show("Clipboard is unavailable", StatusTone::Error);
    return;
  }
  const auto count = session.paste(platform.getClipboard());
  if (count != 0) {
    if (audio) {
      audio->play(SoundEffect::KeyClick);
      audio->play(SoundEffect::RotorStep);
    }
    const std::string detail = "Pasted " + std::to_string(count) +
                               (count == 1 ? " letter" : " letters");
    status.show(detail, StatusTone::Success);
  } else {
    status.show("No A–Z letters in the clipboard", StatusTone::Error);
  }
}

void typeLetter(Session &session, InterfaceState &state, char letter,
                AudioEngine *audio = nullptr) {
  std::array<int, 5> before{};
  for (std::size_t i = 0; i < session.rotorCount(); ++i) {
    before[i] = session.positionAt(i);
  }
  if (audio) {
    audio->play(SoundEffect::KeyClick);
    audio->play(SoundEffect::RotorStep);
  }
  state.steppedRotors.fill(false);
  if (!session.typeLetter(letter)) {
    state.status.show("Message limit reached");
    return;
  }
  for (std::size_t i = 0; i < session.rotorCount(); ++i) {
    state.steppedRotors[i] = before[i] != session.positionAt(i);
  }
}

void handlePlug(Session &session, Status &status, int socket, AudioEngine *audio = nullptr) {
  if (audio) {
    audio->play(SoundEffect::PlugSnap);
  }
  switch (session.selectPlug(socket)) {
  case PlugAction::Selected:
  case PlugAction::Cancelled:
    break;
  case PlugAction::Removed:
    status.show("Plugboard lead removed");
    break;
  case PlugAction::Connected:
    status.show("Plugboard lead connected");
    break;
  case PlugAction::LimitReached:
    status.show("The plugboard supports up to 10 leads");
    break;
  }
}

int stepperDelta(const Stepper &control, Vector2 cursor) {
  if (checkCollisionPointRec(cursor, control.decrease)) {
    return -1;
  }
  return checkCollisionPointRec(cursor, control.increase) ? 1 : 0;
}

void handleClick(Session &session, Layout &layout, InterfaceState &state,
                 Vector2 cursor, const PlatformContext &platform, AudioEngine *audio) {
  auto &status = state.status;
  if (state.photoOpen) {
    if (checkCollisionPointRec(cursor, layout.closePhoto) ||
        !checkCollisionPointRec(cursor, layout.photoViewer)) {
      closeWorkbenchModal(state);
    }
    return;
  }

  if (state.helpOpen) {
    if (checkCollisionPointRec(cursor, layout.closeHelp) ||
        !checkCollisionPointRec(cursor, layout.helpViewer)) {
      closeWorkbenchModal(state);
      state.focusedControl = Utilities;
    }
    return;
  }

  if (state.presetsOpen) {
    const auto presets = enigma::historicalPresets();
    if (checkCollisionPointRec(cursor, layout.presetsMenu)) {
      for (std::size_t i = 0; i < presets.size(); ++i) {
        if (checkCollisionPointRec(cursor, layout.presetRow(i))) {
          session.loadPreset(i);
          state.steppedRotors.fill(false);
          layout = makeLayout(layout.screenWidth, layout.screenHeight, session.rotorCount());
          closeWorkbenchModal(state);
          if (audio) {
            audio->play(SoundEffect::RotorStep);
          }
          status.show(std::string("Preset loaded. ") + std::string(presets[i].name),
                      StatusTone::Success);
          return;
        }
      }
    }
    closeWorkbenchModal(state);
    return;
  }

  if (state.modelPicker) {
    selectModel(session, state, layout, cursor, audio);
    return;
  }

  if (state.workbenchMenuOpen) {
    if (checkCollisionPointRec(cursor, layout.soundToggle)) {
      if (audio) {
        audio->setMuted(!audio->isMuted());
        status.show(audio->isMuted() ? "Sound muted" : "Sound enabled");
      }
      return;
    }
    if (checkCollisionPointRec(cursor, layout.openPhoto)) {
      state.workbenchMenuOpen = false;
      state.photoOpen = true;
      state.focusedControl = Utilities;
      state.focusedModal = ClosePhoto;
      return;
    }
    if (checkCollisionPointRec(cursor, layout.keyboardHelp)) {
      state.workbenchMenuOpen = false;
      state.helpOpen = true;
      state.focusedControl = Utilities;
      state.focusedModal = CloseHelp;
      return;
    }
    if (checkCollisionPointRec(cursor, layout.reset)) {
      session.reset();
      state.steppedRotors.fill(false);
      state.clearSavedSessionRequested = true;
      status.show("Machine reset to defaults");
      layout = makeLayout(layout.screenWidth, layout.screenHeight,
                          session.rotorCount());
      closeWorkbenchModal(state);
      state.focusedControl = Utilities;
      return;
    }
    closeWorkbenchModal(state);
    state.focusedControl = Utilities;
    return;
  }

  if (checkCollisionPointRec(cursor, layout.presetsButton)) {
    state.presetsOpen = true;
    state.focusedControl = Presets;
    state.focusedModal = PresetChoices;
    return;
  }

  if (checkCollisionPointRec(cursor, layout.workbenchMenuButton)) {
    state.workbenchMenuOpen = true;
    state.focusedControl = Utilities;
    state.focusedModal = UtilityChoices;
    return;
  }
  if (checkCollisionPointRec(cursor, layout.paste)) {
    pasteInput(session, status, platform, audio, &state);
    return;
  }
  if (checkCollisionPointRec(cursor, layout.copy)) {
    copyOutput(session, status, platform);
    return;
  }
  if (checkCollisionPointRec(cursor, layout.clear)) {
    if (!session.input().empty()) {
      session.clearMessage();
      state.steppedRotors.fill(false);
      status.show("Message cleared");
    }
    return;
  }
  if (checkCollisionPointRec(cursor, layout.clearPlugboard)) {
    if (!session.plugPairs().empty() || session.selectedPlug()) {
      session.clearPlugboard();
      status.show("Plugboard cleared");
    }
    return;
  }

  if (checkCollisionPointRec(cursor, layout.reflectorButton)) {
    openModelPicker(state, session);
    return;
  }

  if (const int delta = stepperDelta(layout.rotorCountControl, cursor);
      delta != 0) {
    const auto count = static_cast<int>(session.rotorCount()) + delta;
    if (session.setRotorCount(static_cast<std::size_t>(count))) {
      if (audio) {
        audio->play(SoundEffect::RotorStep);
      }
      status.show("Using " + std::to_string(count) + " rotors");
      state.steppedRotors.fill(false);
      layout = makeLayout(layout.screenWidth, layout.screenHeight,
                          session.rotorCount());
    }
    return;
  }

  for (std::size_t i = 0; i < session.rotorCount(); ++i) {
    const auto &row = layout.rotorRows[i];
    if (checkCollisionPointRec(cursor, row.modelButton)) {
      openModelPicker(state, session, i);
      return;
    }
    const int startDelta = stepperDelta(row.start, cursor);
    const int ringDelta = stepperDelta(row.ring, cursor);
    if (startDelta != 0 || ringDelta != 0) {
      session.adjustRotor(i, startDelta, ringDelta);
      state.steppedRotors.fill(false);
      if (audio) {
        audio->play(SoundEffect::RotorStep);
      }
      status.show("Rotor settings updated");
      return;
    }
  }

  for (int i = 0; i < 26; ++i) {
    if (checkCollisionPointCircle(cursor, layout.plugCenters[idx(i)],
                                  layout.plugRadius)) {
      handlePlug(session, status, i, audio);
      return;
    }
    const auto key = layout.keys[idx(i)];
    if (checkCollisionPointCircle(cursor, center(key), keyboardKeyRadius(key))) {
      state.pressedKey = indexToChar(i);
      typeLetter(session, state, indexToChar(i), audio);
      return;
    }
  }
}

} // namespace

std::span<const char *const> ModelPicker::choices() const {
  return rotor ? std::span<const char *const>(enigma::rotorNames)
               : std::span<const char *const>(enigma::reflectorNames);
}

ModelMenuLayout ModelPicker::menu(const Layout &layout) const {
  const auto anchor = rotor ? layout.rotorRows[*rotor].modelButton : layout.reflectorButton;
  return layout.modelMenu(anchor, choices().size());
}

int ModelPicker::current(const Session &session) const {
  return rotor ? session.rotorTypeAt(*rotor) : session.reflectorIndex();
}

Vector2 arrowDirection(int key) {
  switch (key) {
  case GLFW_KEY_LEFT: return {-1, 0};
  case GLFW_KEY_RIGHT: return {1, 0};
  case GLFW_KEY_UP: return {0, -1};
  case GLFW_KEY_DOWN: return {0, 1};
  default: return {};
  }
}

KeyboardNavigation navigateWorkbench(const Session &session, const Layout &layout,
                                      InterfaceState &state, const InputEvent &event) {
  if (event.type != EventType::Key || event.action == ActionRelease) {
    return {};
  }
  const auto direction = arrowDirection(event.key);
  const bool tab = event.key == GLFW_KEY_TAB;
  const bool activate = event.key == GLFW_KEY_ENTER || event.key == GLFW_KEY_KP_ENTER ||
                        event.key == GLFW_KEY_SPACE;
  const bool modal = state.hasOverlay();
  auto &current = modal ? state.focusedModal : state.focusedControl;
  if ((!tab && !activate && direction == Vector2{}) || (!tab && current < 0)) {
    return {};
  }
  const auto targets = workbenchTargets(session, layout, state);
  if (tab) {
    const bool backwards = (static_cast<unsigned>(event.mods) & GLFW_MOD_SHIFT) != 0;
    if (const auto *next = tabFocus(targets, current, backwards)) {
      current = next->id;
    }
  } else if (activate && event.action == ActionPress) {
    if (const auto *target = findFocus(targets, current)) {
      return {true, center(target->bounds)};
    }
  } else if (direction != Vector2{}) {
    if (const auto *next = arrowFocus(targets, current, direction)) {
      current = next->id;
    }
  }
  return {true, {}};
}

std::optional<Rectangle> workbenchFocus(const Session &session, const Layout &layout,
                                       const InterfaceState &state) {
  const int current = state.hasOverlay() ? state.focusedModal : state.focusedControl;
  if (current >= 0) {
    const auto targets = workbenchTargets(session, layout, state);
    if (const auto *target = findFocus(targets, current)) {
      return target->bounds;
    }
  }
  return {};
}

void rememberDecipherOpener(InterfaceState &state, const Layout &layout, Vector2 point) {
  state.focusedControl = checkCollisionPointRec(point, layout.createChallenge) ? Challenge : Decipher;
}

void clearDisabledWorkbenchFocus(const Session &session, const Layout &layout,
                                  InterfaceState &state) {
  if (!state.hasOverlay() && state.focusedControl >= 0 &&
      !workbenchFocus(session, layout, state)) {
    state.focusedControl = -1;
  }
}

void Status::show(std::string_view value, StatusTone nextTone) {
  message = value;
  tone = nextTone;
  expiresAt = std::chrono::steady_clock::now() + std::chrono::milliseconds(3500);
}

std::string_view Status::current() const {
  return !isExpired() ? std::string_view{message} : std::string_view{};
}

bool Status::isExpired() const {
  return std::chrono::steady_clock::now() >= expiresAt;
}

double Status::secondsRemaining() const {
  if (isExpired()) {
    return 0.0;
  }
  const auto diff = expiresAt - std::chrono::steady_clock::now();
  return std::chrono::duration<double>(diff).count();
}

bool handleEvent(Session &session, Layout &layout, InterfaceState &state,
                 const InputEvent &event, const PlatformContext &platform,
                 bool &shouldClose, AudioEngine *audio) {
  switch (event.type) {
  case EventType::Key: {
    if (event.action == ActionRelease) {
      state.pressedKey.reset();
      return true;
    }
    if (event.action == ActionPress || event.action == ActionRepeat) {
      if (event.key == KeyEscape) {
        if (state.hasOverlay()) {
          closeWorkbenchModal(state);
        } else {
          shouldClose = true;
        }
        return true;
      }
      if (state.hasOverlay()) {
        return false;
      }
      if (event.key == KeyBackspace) {
        session.backspace();
        state.steppedRotors.fill(false);
        return true;
      }
      const bool control = (static_cast<unsigned>(event.mods) & ModControl) != 0;
      if (control && (event.key == KeyC || event.key == 'c')) {
        if (session.output().empty()) {
          state.status.show("No ciphertext to copy", StatusTone::Error);
        } else {
          copyOutput(session, state.status, platform);
        }
        return true;
      }
      if (control && (event.key == KeyV || event.key == 'v')) {
        pasteInput(session, state.status, platform, audio, &state);
        return true;
      }
    }
    return false;
  }
  case EventType::Char: {
    const bool control = (static_cast<unsigned>(event.mods) & ModControl) != 0;
    if (control || state.hasOverlay()) {
      return false;
    }
    uint32_t cp = event.codepoint;
    if (cp >= 'a' && cp <= 'z') {
      cp = cp - 'a' + 'A';
    }
    if (cp >= 'A' && cp <= 'Z') {
      state.pressedKey = static_cast<char>(cp);
      typeLetter(session, state, static_cast<char>(cp), audio);
      return true;
    }
    return false;
  }
  case EventType::Activate:
    handleClick(session, layout, state, event.cursor, platform, audio);
    return true;
  case EventType::MouseButton: {
    if (event.button == MouseButtonLeft) {
      if (event.action == ActionPress) {
        if (!state.hasOverlay()) {
          state.focusedControl = -1;
        }
        handleClick(session, layout, state, event.cursor, platform, audio);
        return true;
      }
      if (event.action == ActionRelease) {
        state.pressedKey.reset();
        return true;
      }
    }
    return false;
  }
  case EventType::CursorPos: {
    return true; // Cursor moved, trigger redraw for hover states
  }
  case EventType::Scroll:
    return false;
  case EventType::WindowResize: {
    layout = makeLayout(event.width, event.height, session.rotorCount());
    return true;
  }
  case EventType::WindowClose: {
    shouldClose = true;
    return true;
  }
  }
  return false;
}

} // namespace workbench
