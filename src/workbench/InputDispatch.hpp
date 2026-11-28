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
  if (!wasOpen) {
    const auto navigation = navigateWorkbench(session, layout, state, event);
    if (navigation.activation) {
      action = {.type = EventType::Activate, .cursor = *navigation.activation};
    } else if (navigation.handled) {
      return true;
    }
  }

  if (!state.photoOpen && !state.presetsOpen) {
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
      return *handled;
    }
  }
  const bool changed = handleEvent(session, layout, state, action, platform, shouldClose, audio);
  clearDisabledWorkbenchFocus(session, layout, state);
  return changed;
}

} // namespace workbench
