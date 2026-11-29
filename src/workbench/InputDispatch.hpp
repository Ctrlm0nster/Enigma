#pragma once

#include "Input.hpp"
#include "Layout.hpp"
#include "bombe/DecipherPanel.hpp"

namespace workbench {

inline bool dispatchInput(const InputEvent &event, const PlatformContext &platform,
                          Session &session, Layout &layout, InterfaceState &state,
                          bombe::DecipherPanel &decipher, const FontAtlas &mono,
                          bool &shouldClose, AudioEngine *audio = nullptr) {
  auto action = event;
  const bool wasOpen = decipher.isOpen();
  const bool wasSharing = decipher.isSharing();
  const bool hadOverlay = state.hasOverlay();
  const auto previousPress = state.pointerPress;
  if (event.type == EventType::MouseButton && event.button == 0) {
    state.pointerPress = event.action == 1 ? std::optional(event.cursor) : std::nullopt;
  } else if (event.type == EventType::WindowResize || event.type == EventType::WindowClose) {
    state.pointerPress.reset();
  }
  const auto clearPressOnViewChange = [&] {
    if (wasOpen != decipher.isOpen() || wasSharing != decipher.isSharing() ||
        hadOverlay != state.hasOverlay()) {
      state.pointerPress.reset();
    }
  };
  if (!wasOpen) {
    const auto navigation = navigateWorkbench(session, layout, state, event);
    if (navigation.activation) {
      action = {.type = EventType::Activate, .cursor = *navigation.activation};
    } else if (navigation.handled) {
      return true;
    }
  }

  if (!state.hasOverlay()) {
    const auto rotorCount = session.rotorCount();
    const bool resizing = action.type == EventType::WindowResize;
    const int width = resizing ? action.width : layout.screenWidth;
    const int height = resizing ? action.height : layout.screenHeight;
    if (const auto handled = decipher.handle(action, platform, session, mono, width, height)) {
      if (!wasOpen && decipher.isOpen()) {
        rememberDecipherOpener(state, layout, action.cursor);
      }
      if (session.rotorCount() != rotorCount) {
        layout = makeLayout(width, height, session.rotorCount());
      }
      if (!decipher.isOpen()) {
        clearDisabledWorkbenchFocus(session, layout, state);
      }
      clearPressOnViewChange();
      return *handled || previousPress != state.pointerPress;
    }
  }
  const bool changed = handleEvent(session, layout, state, action, platform, shouldClose, audio);
  clearDisabledWorkbenchFocus(session, layout, state);
  clearPressOnViewChange();
  return changed || previousPress != state.pointerPress;
}

} // namespace workbench
