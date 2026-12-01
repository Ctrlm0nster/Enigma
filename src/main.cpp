#include "bombe/DecipherPanel.hpp"
#include "workbench/AudioEngine.hpp"
#include "workbench/DrawCommand.hpp"
#include "workbench/Input.hpp"
#include "workbench/InputDispatch.hpp"
#include "workbench/Layout.hpp"
#include "workbench/Session.hpp"
#include "workbench/SessionStorage.hpp"
#include "workbench/View.hpp"
#include "workbench/VulkanRenderer.hpp"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <utility>
#include <vector>

namespace workbench {

struct EventQueue {
  std::vector<InputEvent> events;
  Vector2 lastCursorPos{};
  bool damaged{true};
  int fbWidth{defaultWidth};
  int fbHeight{defaultHeight};
  float dpiScale{1.0F};
  bool dpiChanged{false};
  bool ctrlDown{false};
};

namespace {

SessionWindowSize startupWindowSize(SessionWindowSize requested) {
  SessionWindowSize workArea{0, 0};
  if (auto *monitor = glfwGetPrimaryMonitor()) {
    glfwGetMonitorWorkarea(monitor, nullptr, nullptr, &workArea.width, &workArea.height);
  }
  return fitSessionWindow(requested, workArea);
}

std::string_view sessionNotice(SessionLoadStatus status) {
  switch (status) {
  case SessionLoadStatus::Missing: return {};
  case SessionLoadStatus::Restored: return "Last session restored";
  case SessionLoadStatus::Corrupt: return "Saved session is damaged. Started with defaults.";
  case SessionLoadStatus::Unsupported: return "Saved session version is unsupported. Started with defaults.";
  case SessionLoadStatus::Unavailable: return "Could not read the saved session. Started with defaults.";
  }
  return {};
}

} // namespace

} // namespace workbench

int main(int argc, char **argv) {
  using namespace workbench;

  bool smokeTest = false;
  bool fallbackSmokeTest = false;
  for (int i = 1; i < argc; ++i) {
    const std::string_view argument(argv[i]);
    if (argument == "--smoke-test") {
      smokeTest = true;
    } else if (argument == "--smoke-test-fallback") {
      smokeTest = true;
      fallbackSmokeTest = true;
    }
  }

  glfwSetErrorCallback([](int error, const char *description) {
    std::fprintf(stderr, "GLFW error [%d]: %s\n", error,
                 description ? description : "unknown");
  });

  if (!glfwInit()) {
    std::fputs("Enigma Workbench could not open a graphics window.\n", stderr);
    return EXIT_FAILURE;
  }

  if (!glfwVulkanSupported()) {
    std::fputs("Enigma Workbench could not open a graphics window.\n", stderr);
    glfwTerminate();
    return EXIT_FAILURE;
  }

  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
  glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
  if (fallbackSmokeTest) {
    // Keep the test window out of the window manager so it can resize itself.
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
  }

  const auto sessionPath = smokeTest ? std::filesystem::path{} : savedSessionPath();
  const auto saved = smokeTest ? SessionLoad{SessionLoadStatus::Missing, {}} : loadSavedSession(sessionPath);
  const auto windowSize = startupWindowSize(
      saved.snapshot ? saved.snapshot->window : SessionWindowSize{defaultWidth, defaultHeight});
  GLFWwindow *window = glfwCreateWindow(windowSize.width, windowSize.height,
                                        "Enigma Workbench", nullptr, nullptr);
  if (!window) {
    std::fputs("Enigma Workbench could not open a graphics window.\n", stderr);
    glfwTerminate();
    return EXIT_FAILURE;
  }

  glfwSetWindowSizeLimits(window, minimumWidth, minimumHeight, GLFW_DONT_CARE,
                          GLFW_DONT_CARE);

  EventQueue queue{};
  int windowWidth = 0;
  int windowHeight = 0;
  glfwGetWindowSize(window, &windowWidth, &windowHeight);
  glfwGetFramebufferSize(window, &queue.fbWidth, &queue.fbHeight);
  {
    float xscale = 1.0F;
    float yscale = 1.0F;
    glfwGetWindowContentScale(window, &xscale, &yscale);
    queue.dpiScale = std::max(xscale, yscale);
  }
  glfwSetWindowUserPointer(window, &queue);

  glfwSetKeyCallback(window, [](GLFWwindow *w, int key, int scancode, int action,
                                int mods) {
    auto *q = static_cast<EventQueue *>(glfwGetWindowUserPointer(w));
    if (!q) {
      return;
    }
    q->ctrlDown = (static_cast<unsigned>(mods) &
                   static_cast<unsigned>(GLFW_MOD_CONTROL)) != 0;
    q->events.push_back({EventType::Key, key, scancode, action, mods, 0, 0,
                         q->lastCursorPos, 0, 0});
  });

  glfwSetCharCallback(window, [](GLFWwindow *w, unsigned int codepoint) {
    auto *q = static_cast<EventQueue *>(glfwGetWindowUserPointer(w));
    if (!q) {
      return;
    }
    const int mods = q->ctrlDown ? 2 : 0;
    q->events.push_back({EventType::Char, 0, 0, 0, mods, codepoint, 0,
                         q->lastCursorPos, 0, 0});
  });

  glfwSetMouseButtonCallback(
      window, [](GLFWwindow *w, int button, int action, int mods) {
        auto *q = static_cast<EventQueue *>(glfwGetWindowUserPointer(w));
        if (!q) {
          return;
        }
        double x = 0;
        double y = 0;
        glfwGetCursorPos(w, &x, &y);
        q->lastCursorPos = {static_cast<float>(x), static_cast<float>(y)};
        q->events.push_back({EventType::MouseButton, 0, 0, action, mods, 0,
                             button, q->lastCursorPos, 0, 0});
      });

  glfwSetCursorPosCallback(window, [](GLFWwindow *w, double xpos, double ypos) {
    auto *q = static_cast<EventQueue *>(glfwGetWindowUserPointer(w));
    if (!q) {
      return;
    }
    q->lastCursorPos = {static_cast<float>(xpos), static_cast<float>(ypos)};
    q->events.push_back({EventType::CursorPos, 0, 0, 0, 0, 0, 0,
                         q->lastCursorPos, 0, 0});
  });

  glfwSetScrollCallback(window, [](GLFWwindow *w, double, double yoffset) {
    auto *q = static_cast<EventQueue *>(glfwGetWindowUserPointer(w));
    if (q) {
      q->events.push_back({.type = EventType::Scroll,
                           .cursor = q->lastCursorPos, .scrollY = yoffset});
    }
  });

  glfwSetWindowSizeCallback(window, [](GLFWwindow *w, int width, int height) {
    auto *q = static_cast<EventQueue *>(glfwGetWindowUserPointer(w));
    if (!q) {
      return;
    }
    q->events.push_back({EventType::WindowResize, 0, 0, 0, 0, 0, 0, {},
                         width, height});
  });

  glfwSetFramebufferSizeCallback(window, [](GLFWwindow *w, int width,
                                            int height) {
    auto *q = static_cast<EventQueue *>(glfwGetWindowUserPointer(w));
    if (!q) {
      return;
    }
    q->fbWidth = width;
    q->fbHeight = height;
    q->damaged = true;
  });

  glfwSetWindowContentScaleCallback(
      window, [](GLFWwindow *w, float xscale, float yscale) {
        auto *q = static_cast<EventQueue *>(glfwGetWindowUserPointer(w));
        if (!q) {
          return;
        }
        const float nextScale = std::max(xscale, yscale);
        if (std::abs(nextScale - q->dpiScale) > 0.01F) {
          q->dpiScale = nextScale;
          q->dpiChanged = true;
          q->damaged = true;
        }
      });

  glfwSetWindowRefreshCallback(window, [](GLFWwindow *w) {
    auto *q = static_cast<EventQueue *>(glfwGetWindowUserPointer(w));
    if (q) {
      q->damaged = true;
    }
  });

  glfwSetWindowCloseCallback(window, [](GLFWwindow *w) {
    auto *q = static_cast<EventQueue *>(glfwGetWindowUserPointer(w));
    if (q) {
      q->events.push_back({EventType::WindowClose, 0, 0, 0, 0, 0, 0, {}, 0, 0});
    }
  });

  VulkanRenderer renderer;
  const auto presentFences = fallbackSmokeTest ? VulkanRenderer::PresentFences::Disabled
                                               : VulkanRenderer::PresentFences::Auto;
  if (!renderer.init(window, true, presentFences)) {
    std::fputs("Enigma Workbench could not initialize Vulkan renderer.\n",
               stderr);
    glfwDestroyWindow(window);
    glfwTerminate();
    return EXIT_FAILURE;
  }

  const auto assetDir = resolveAssetDirectory();
  Assets assets = loadAssets(renderer, assetDir, queue.dpiScale);
  const bool missingSmokeTexture = smokeTest &&
      (!assets.fontTexturesReady() || !assets.photoAvailable || assets.brandMark.id == 0 ||
       assets.enamel.id == 0 || assets.keycap.id == 0 || assets.tapePaper.id == 0);
  if (!assets.fontsLoaded || missingSmokeTexture) {
    std::fprintf(stderr, "Enigma Workbench could not load %s from %s.\n",
                 missingSmokeTexture ? "all smoke-test textures" : "the font set",
                 assetDir.c_str());
    unloadAssets(renderer, assets);
    renderer.shutdown();
    glfwDestroyWindow(window);
    glfwTerminate();
    return EXIT_FAILURE;
  }
  if (smokeTest) {
    std::printf("Workbench fonts, logo, surface textures, and museum photograph loaded from %s\n",
                assetDir.c_str());
  }
  Session session;
  if (saved.snapshot) {
    session.restore(saved.snapshot->key, saved.snapshot->plaintext);
  }
  bombe::DecipherPanel decipher;
  InterfaceState state;
  if (const auto notice = sessionNotice(saved.status); !notice.empty()) {
    state.status.show(notice, saved.status == SessionLoadStatus::Restored
                                  ? StatusTone::Success : StatusTone::Error);
  }
  AudioEngine audio;
  audio.init();
  audio.setMuted(saved.snapshot && saved.snapshot->muted);
  DrawList drawList;
  bool shouldClose = false;

  auto view = makeUiViewport(windowWidth, windowHeight);
  Layout layout = makeLayout(view.width, view.height, session.rotorCount());
  const auto captureSession = [&] {
    return SessionSnapshot{session.settings(), session.input(),
                           {view.windowWidth, view.windowHeight}, audio.isMuted()};
  };
  auto baseline = captureSession();

  PlatformContext platform{
      .setClipboard =
          [window](std::string_view text) {
            std::string nullTerminated(text);
            glfwGetError(nullptr);
            glfwSetClipboardString(window, nullTerminated.c_str());
            return glfwGetError(nullptr) == GLFW_NO_ERROR;
          },
      .getClipboard =
          [window]() -> std::string {
            const char *str = glfwGetClipboardString(window);
            return str ? std::string(str) : "";
          }};

  queue.damaged = true;

  int exitCode = EXIT_SUCCESS;
  int smokeInitialFramebufferWidth = 0;
  bool smokePassed = false;
  while (!glfwWindowShouldClose(window) && !shouldClose) {
    if (queue.dpiChanged) {
      queue.dpiChanged = false;
      reloadFontAtlases(renderer, assets, queue.dpiScale, assetDir);
      queue.damaged = true;
    }

    std::vector<InputEvent> currentEvents;
    currentEvents.swap(queue.events);

    bool needRedraw = queue.damaged;
    queue.damaged = false;

    for (auto event : currentEvents) {
      if (event.type == EventType::WindowResize) {
        if (event.width <= 0 || event.height <= 0) {
          continue;
        }
        view = makeUiViewport(event.width, event.height);
        event.width = view.width;
        event.height = view.height;
      }
      event.cursor = view.toLayout(event.cursor);
      needRedraw |= dispatchInput(event, platform, session, layout, state, decipher,
                                  assets.mono, shouldClose, &audio);
      if (std::exchange(state.clearSavedSessionRequested, false) && !smokeTest) {
        const bool cleared = clearSavedSession(sessionPath);
        state.status.show(cleared ? "Session reset. Saved session cleared."
                                  : "Machine reset. Could not clear the saved session.",
                          cleared ? StatusTone::Success : StatusTone::Error);
        baseline = captureSession();
      }
    }

    if (shouldClose) {
      break;
    }

    needRedraw |= decipher.update();

    static bool wasStatusActive = false;
    const bool isStatusActive = !state.status.isExpired();
    if (wasStatusActive && !isStatusActive) {
      needRedraw = true;
    }
    wasStatusActive = isStatusActive;

    if (needRedraw && queue.fbWidth > 0 && queue.fbHeight > 0) {
      if (renderer.beginFrame(queue.fbWidth, queue.fbHeight)) {
        drawList.clear();
        const auto cursor = view.toLayout(queue.lastCursorPos);
        if (!decipher.isOpen()) {
          drawWorkbench(session, layout, assets, state, cursor,
                        drawList, layout.screenWidth, layout.screenHeight, &audio);
        }
        if (!state.photoOpen && !state.helpOpen) {
          const auto decipherCursor = state.hasOverlay() ? Vector2{-1, -1} : cursor;
          decipher.draw(drawList, assets, decipherCursor, layout.screenWidth,
                        layout.screenHeight, state.pointerPress);
        }
        renderer.renderDrawList(drawList, layout.screenWidth, layout.screenHeight);
        if (!renderer.endFrame()) {
          exitCode = EXIT_FAILURE;
          break;
        }
        queue.damaged = renderer.needsRedraw();
        if (smokeTest) {
          const auto presented = renderer.presentedFrames();
          if (presented >= 3) {
            if (!fallbackSmokeTest ||
                (smokeInitialFramebufferWidth != 0 &&
                 queue.fbWidth != smokeInitialFramebufferWidth &&
                 presented > 3 && !queue.damaged)) {
              smokePassed = true;
              break;
            }
            if (smokeInitialFramebufferWidth == 0) {
              smokeInitialFramebufferWidth = queue.fbWidth;
              const int targetWidth = view.windowWidth == minimumWidth ? defaultWidth : minimumWidth;
              glfwSetWindowSize(window, targetWidth, view.windowHeight);
            }
          }
          queue.damaged = true;
        }
      } else if (renderer.hasFailed()) {
        exitCode = EXIT_FAILURE;
        break;
      } else {
        queue.damaged = true;
      }
    }

    if (shouldClose) {
      break;
    }

    if (queue.events.empty()) {
      if (queue.damaged && queue.fbWidth > 0 && queue.fbHeight > 0) {
        glfwWaitEventsTimeout(0.016);
      } else if (decipher.isRunning() && !decipher.isPaused()) {
        glfwWaitEventsTimeout(0.04);
      } else if (!state.status.isExpired()) {
        const double timeout = state.status.secondsRemaining();
        if (timeout > 0.0) {
          glfwWaitEventsTimeout(std::min(timeout, 0.05));
        } else {
          glfwPollEvents();
        }
      } else {
        glfwWaitEvents();
      }
    } else {
      glfwPollEvents();
    }
  }

  if (!smokeTest && exitCode == EXIT_SUCCESS) {
    auto snapshot = captureSession();
    SessionWindowSize finalSize{0, 0};
    glfwGetWindowSize(window, &finalSize.width, &finalSize.height);
    if (finalSize.width > 0 && finalSize.height > 0) {
      snapshot.window = finalSize;
    }
    if (snapshot != baseline && !writeSavedSession(sessionPath, snapshot)) {
      std::fputs("Could not save the Workbench session.\n", stderr);
    }
  }
  if (smokeTest && exitCode == EXIT_SUCCESS) {
    if (smokePassed) {
      std::puts(fallbackSmokeTest
                    ? "Workbench rendered after resize and retired the previous swapchain without present fences."
                    : "Workbench presented 3 frames.");
    } else {
      std::fputs("Workbench exited before completing the smoke test.\n", stderr);
      exitCode = EXIT_FAILURE;
    }
  }
  audio.shutdown();
  unloadAssets(renderer, assets);
  renderer.shutdown();
  glfwDestroyWindow(window);
  glfwTerminate();
  return exitCode;
}
