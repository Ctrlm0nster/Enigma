#include "BombeWalkthrough.hpp"
#include "Charactermap.hpp"
#include "bombe/DecipherPanel.hpp"
#include "bombe/DecipherInput.hpp"
#include "workbench/Controls.hpp"
#include "workbench/FontAtlas.hpp"
#include "workbench/Input.hpp"
#include "workbench/InputDispatch.hpp"
#include "workbench/Layout.hpp"
#include "workbench/Session.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <thread>

namespace {

workbench::Vector2 launcherPoint(int width, int height,
                                 const workbench::Session &session) {
  const auto layout = workbench::makeLayout(width, height, session.rotorCount());
  return center(workbench::decipherLauncher(layout.content));
}

workbench::Vector2 backPoint(int width, int height,
                             const workbench::Session &session) {
  const auto layout = workbench::makeLayout(width, height, session.rotorCount());
  const auto launcher = workbench::decipherLauncher(layout.content);
  return {right(layout.content) - 82.0F, center(launcher).y};
}

const workbench::FontAtlas &editorFont() {
  static const auto font = [] {
    workbench::FontAtlas atlas;
    REQUIRE(atlas.load(std::string("assets/") + workbench::type::monoFace, 44));
    return atlas;
  }();
  return font;
}

struct PanelInput {
  bombe::DecipherPanel panel;
  workbench::Session session;
  std::string clipboard;
  bool clipboardWritable = true;
  int width = workbench::minimumWidth;
  int height = workbench::minimumHeight;
  const workbench::PlatformContext platform{
      .setClipboard = [this](std::string_view text) {
        if (!clipboardWritable) {
          return false;
        }
        clipboard = text;
        return true;
      },
      .getClipboard = [this] { return clipboard; }};

  void send(const workbench::InputEvent &event) {
    REQUIRE(panel.handle(event, platform, session, editorFont(), width, height).has_value());
  }

  void resize(int newWidth, int newHeight) {
    width = newWidth;
    height = newHeight;
    const workbench::InputEvent event{.type = workbench::EventType::WindowResize,
                                      .width = width, .height = height};
    CHECK_FALSE(panel.handle(event, platform, session, editorFont(), width, height).has_value());
  }

  void click(float x, float y, int action = GLFW_PRESS) {
    send({.type = workbench::EventType::MouseButton, .action = action,
          .button = GLFW_MOUSE_BUTTON_LEFT, .cursor = {x, y}});
  }

  void clickLauncher() {
    const auto point = launcherPoint(width, height, session);
    click(point.x, point.y);
  }

  void clickBack() {
    const auto point = backPoint(width, height, session);
    click(point.x, point.y);
  }

  void key(int code, int mods = 0) {
    send({.type = workbench::EventType::Key, .key = code,
          .action = GLFW_PRESS, .mods = mods});
  }

  void waitFor(const auto &condition) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!condition() && std::chrono::steady_clock::now() < deadline) {
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
      panel.update();
    }
    REQUIRE(condition());
  }
};

struct KeyboardApp {
  workbench::Session session;
  workbench::Layout layout = workbench::makeLayout(
      workbench::minimumWidth, workbench::minimumHeight, session.rotorCount());
  workbench::InterfaceState state;
  bombe::DecipherPanel panel;
  bool shouldClose = false;
  std::string clipboard;
  const workbench::PlatformContext platform{
      .setClipboard = [this](std::string_view text) {
        clipboard = text;
        return true;
      },
      .getClipboard = [this] { return clipboard; }};

  void send(const workbench::InputEvent &event) {
    workbench::dispatchInput(event, platform, session, layout, state, panel,
                             editorFont(), shouldClose);
  }

  void key(int code, int mods = 0) {
    send({.type = workbench::EventType::Key, .key = code,
          .action = GLFW_PRESS, .mods = mods});
  }

  void click(workbench::Vector2 point) {
    send({.type = workbench::EventType::MouseButton, .action = GLFW_PRESS,
          .button = GLFW_MOUSE_BUTTON_LEFT, .cursor = point});
  }

  void tab(int count = 1, int mods = 0) {
    for (int i = 0; i < count; ++i) {
      key(GLFW_KEY_TAB, mods);
    }
  }

  void type(std::string_view value) {
    for (const unsigned char c : value) {
      if (c == ' ') {
        key(GLFW_KEY_SPACE);
      }
      send({.type = workbench::EventType::Char, .codepoint = c});
    }
  }

  std::optional<workbench::Rectangle> focus() const {
    return workbench::workbenchFocus(session, layout, state);
  }

  void tabTo(workbench::Rectangle target) {
    for (int i = 0; i < 20 && focus() != target; ++i) {
      tab();
    }
    REQUIRE(focus() == target);
  }
};

} // namespace

TEST_CASE("Pointer feedback follows controls across resize and modal transitions",
          "[workbench][input]") {
  using namespace workbench;
  KeyboardApp app;
  app.click(center(app.layout.workbenchMenuButton));
  REQUIRE(app.state.workbenchMenuOpen);
  const auto sound = center(app.layout.soundToggle);
  app.click(sound);
  CHECK(app.state.pointerPress == sound);
  CHECK((controlColors(app.layout.soundToggle, {sound, app.state.pointerPress},
                       true, LightAction::Quiet).fill == theme::controlPressed));
  const auto photo = center(app.layout.openPhoto);
  app.send({.type = EventType::CursorPos, .cursor = photo});
  CHECK((controlColors(app.layout.openPhoto, {photo, app.state.pointerPress},
                       true, LightAction::Quiet).fill == theme::controlHover));
  app.send({.type = EventType::MouseButton, .action = GLFW_RELEASE,
            .button = GLFW_MOUSE_BUTTON_LEFT, .cursor = photo});
  CHECK_FALSE(app.state.pointerPress);

  app.send({.type = EventType::WindowResize, .width = 1320, .height = 840});
  CHECK_FALSE(app.state.pointerPress);
  app.key(GLFW_KEY_ESCAPE);
  CHECK_FALSE(app.state.workbenchMenuOpen);

  app.click(center(app.layout.presetsButton));
  REQUIRE(app.state.presetsOpen);
  CHECK_FALSE(app.state.pointerPress);
  const auto row = app.layout.presetRow(1);
  app.click({right(row) - 2, center(row).y});
  CHECK_FALSE(app.state.presetsOpen);
  CHECK_FALSE(app.state.pointerPress);
  CHECK(app.state.status.current().starts_with("Preset loaded. "));

  app.click(center(decipherLauncher(app.layout.content)));
  REQUIRE(app.panel.isOpen());
  CHECK_FALSE(app.state.pointerPress);
  app.click({220, 104});
  app.click({396, 104});
  app.click({550, 104});
  REQUIRE(app.panel.isSharing());
  CHECK_FALSE(app.state.pointerPress);
  const Vector2 copy{859, 597};
  app.click(copy);
  CHECK(app.state.pointerPress == copy);
  CHECK(app.clipboard.starts_with("ENIGMA-CHALLENGE/1\n"));
  CHECK(dispatchInput({.type = EventType::MouseButton, .action = GLFW_RELEASE,
                       .button = GLFW_MOUSE_BUTTON_LEFT, .cursor = copy},
                      app.platform, app.session, app.layout, app.state,
                      app.panel, editorFont(), app.shouldClose));
  CHECK_FALSE(app.state.pointerPress);
}

TEST_CASE(
    "Decipher panel copies plaintext and applies a recovered key explicitly",
    "[bombe][workbench]") {
  using namespace workbench;
  bombe::DecipherPanel panel;
  Session session;
  REQUIRE(session.setRotorCount(5));
  session.adjustRotor(4, 1, 2);
  REQUIRE(session.paste("ENIGMA") == 6);
  const auto originalOutput = session.output();

  std::string clipboard = "BDZ GO";
  PlatformContext platform{
      .setClipboard = [&](std::string_view text) { clipboard = text; return true; },
      .getClipboard = [&] { return clipboard; }};
  const auto send = [&](const InputEvent &event) {
    const auto consumed =
        panel.handle(event, platform, session, editorFont(), minimumWidth, minimumHeight);
    REQUIRE(consumed.has_value());
  };
  const auto click = [&](float x, float y) {
    send({.type = EventType::MouseButton,
          .action = GLFW_PRESS,
          .button = GLFW_MOUSE_BUTTON_LEFT,
          .cursor = {x, y}});
  };
  const auto key = [&](int pressed, int mods = 0) {
    send({.type = EventType::Key,
          .key = pressed,
          .action = GLFW_PRESS,
          .mods = mods});
  };

  const auto launcher = launcherPoint(minimumWidth, minimumHeight, session);
  click(launcher.x, launcher.y);
  REQUIRE(panel.isOpen());
  key(GLFW_KEY_V, GLFW_MOD_CONTROL);
  key(GLFW_KEY_ENTER);
  key(GLFW_KEY_C, GLFW_MOD_CONTROL);
  CHECK(clipboard == "AAAAA");
  CHECK(session.output() == originalOutput);

  click(220, 105);
  click(110, 350);
  key(GLFW_KEY_V, GLFW_MOD_CONTROL);
  click(410, 505);
  key(GLFW_KEY_F7);
  auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
  while (panel.isRunning() && !panel.isPaused() &&
         std::chrono::steady_clock::now() < deadline) {
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    panel.update();
  }
  REQUIRE(panel.isPaused());
  REQUIRE(panel.isRunning());
  clipboard.clear();
  key(GLFW_KEY_C, GLFW_MOD_CONTROL);
  REQUIRE(clipboard == "AAAAA");

  key(GLFW_KEY_F6);
  deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
  while (panel.isRunning() && std::chrono::steady_clock::now() < deadline) {
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    panel.update();
  }
  REQUIRE_FALSE(panel.isRunning());
  clipboard.clear();
  key(GLFW_KEY_C, GLFW_MOD_CONTROL);
  REQUIRE(clipboard == "AAAAA");
  CHECK(session.rotorCount() == 5);
  CHECK(session.output() == originalOutput);

  click(735, 635);
  CHECK(session.rotorCount() == 3);
  CHECK(session.input() == "ENIGMA");
  CHECK(session.output() == enigma::makeMachine({}).processString("ENIGMA"));
  key(GLFW_KEY_ESCAPE);
  CHECK_FALSE(panel.isOpen());
  REQUIRE(session.setRotorCount(5));
  CHECK(session.startAt(4) == 1);
  CHECK(session.ringAt(4) == 2);

  session.loadPreset(1);
  REQUIRE(session.rotorCount() == 4);
  session.clearMessage();
  REQUIRE(session.paste("NORTHATLANTIC") == 13);
  const auto m4Ciphertext = session.output();
  clipboard = m4Ciphertext;
  click(launcher.x, launcher.y);
  click(90, 105);
  key(GLFW_KEY_A, GLFW_MOD_CONTROL);
  key(GLFW_KEY_V, GLFW_MOD_CONTROL);
  click(400, 161);
  key(GLFW_KEY_ENTER);
  clipboard.clear();
  key(GLFW_KEY_C, GLFW_MOD_CONTROL);
  CHECK(clipboard == "NORTHATLANTIC");
  CHECK(session.output() == m4Ciphertext);
}

TEST_CASE("Bombe challenges can be stepped, cancelled, and solved",
          "[bombe][workbench]") {
  using namespace workbench;
  bombe::DecipherPanel panel;
  Session session;
  std::string clipboard;
  const PlatformContext platform{
      .setClipboard = [&](std::string_view text) { clipboard = text; return true; },
      .getClipboard = [&] { return clipboard; }};
  const auto send = [&](const InputEvent &event) {
    REQUIRE(panel.handle(event, platform, session, editorFont(), minimumWidth, minimumHeight));
  };
  const auto click = [&](float x, float y) {
    send({.type = EventType::MouseButton, .action = GLFW_PRESS,
          .button = GLFW_MOUSE_BUTTON_LEFT, .cursor = {x, y}});
  };
  const auto press = [&](int key, int mods = 0) {
    send({.type = EventType::Key, .key = key, .action = GLFW_PRESS, .mods = mods});
  };
  const auto waitFor = [&](const auto &condition) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (!condition() && std::chrono::steady_clock::now() < deadline) {
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
      panel.update();
    }
    REQUIRE(condition());
  };

  const auto launcher = launcherPoint(minimumWidth, minimumHeight, session);
  click(launcher.x, launcher.y);
  click(220, 104);
  SECTION("Clicking the pairs field in Unknown mode fixes the entered pair") {
    session.clearPlugboard();
    const std::string message = "MEETATTHEWEATHERSTATIONATDAWNBRINGEXTRASUPPLIES";
    enigma::MachineSettings settings;
    settings.plugPairs = {{0, 25}};
    clipboard = enigma::makeMachine(settings).processString(message);
    press(GLFW_KEY_V, GLFW_MOD_CONTROL);
    click(110, 350);
    clipboard = message;
    press(GLFW_KEY_V, GLFW_MOD_CONTROL);
    click(110, 565);
    clipboard = "AZ";
    press(GLFW_KEY_V, GLFW_MOD_CONTROL);
    press(GLFW_KEY_F7);
    waitFor([&] { return panel.isPaused(); });
    click(735, 635);
    const auto key = session.settings();
    CHECK(std::ranges::find(key.plugPairs, enigma::PlugPair{0, 25}) !=
          key.plugPairs.end());
  }
  SECTION("Generated challenge") {
    click(400, 104);
    press(GLFW_KEY_F7);
    waitFor([&] { return panel.isPaused(); });
    REQUIRE(panel.isRunning());
    press(GLFW_KEY_F7);
    CHECK_FALSE(panel.isPaused());
    waitFor([&] { return panel.isPaused(); });
    click(420, 635);
    waitFor([&] { return !panel.isRunning(); });

    press(GLFW_KEY_F7);
    waitFor([&] { return panel.isPaused(); });
    press(GLFW_KEY_F6);
    waitFor([&] { return !panel.isRunning(); });
    press(GLFW_KEY_C, GLFW_MOD_CONTROL);
    CHECK(clipboard == "MEETATTHEWEATHERSTATIONATDAWNBRINGEXTRASUPPLIESFORTHETEAM"
                       "THENWAITFORTHERADIOOPERATORINTHELOOKOUTTOWER");
    click(735, 635);
    CHECK(session.plugPairs().size() == 3);
  }
}

TEST_CASE("Workbench challenges preview, copy and import without changing either session",
          "[bombe][workbench]") {
  using namespace workbench;
  const auto message = bombe_walkthrough::plaintext;
  const auto key = bombe::parseSettings(bombe_walkthrough::starts, bombe_walkthrough::rings,
                                        bombe_walkthrough::pairs);
  Session sender;
  sender.applySettings(key);
  bombe::DecipherPanel author;
  Session receiver;
  REQUIRE(receiver.setRotorCount(4));
  REQUIRE(receiver.paste("OTHERMESSAGE") == 12);
  const auto receiverOutput = receiver.output();
  bombe::DecipherPanel reader;

  std::string clipboard;
  bool copyAvailable = true;
  const PlatformContext platform{
      .setClipboard = [&](std::string_view text) {
        if (copyAvailable) {
          clipboard = text;
        }
        return copyAvailable;
      },
      .getClipboard = [&] { return clipboard; }};
  const auto send = [&](auto &panel, auto &session, const InputEvent &event) {
    return panel.handle(event, platform, session, editorFont(), minimumWidth, minimumHeight);
  };
  const auto clickEvent = [](Vector2 cursor) {
    return InputEvent{.type = EventType::MouseButton, .action = GLFW_PRESS,
                      .button = GLFW_MOUSE_BUTTON_LEFT, .cursor = cursor};
  };
  const auto click = [&](auto &panel, auto &session, Vector2 cursor) {
    REQUIRE(send(panel, session, clickEvent(cursor)).value_or(false));
  };
  const auto press = [&](auto &panel, auto &session, int code, int mods = 0) {
    REQUIRE(send(panel, session, {.type = EventType::Key, .key = code,
                                  .action = GLFW_PRESS, .mods = mods}).value_or(false));
  };

  const auto layout = makeLayout(minimumWidth, minimumHeight, sender.rotorCount());
  const auto create = center(layout.createChallenge);
  CHECK_FALSE(send(author, sender, clickEvent(create)).has_value());
  REQUIRE(sender.paste(message) == message.size());
  const auto ciphertext = sender.output();
  CHECK(ciphertext == bombe_walkthrough::ciphertext);
  click(author, sender, create);
  REQUIRE(author.isOpen());
  click(author, sender, {555, 105});
  clipboard = "empty crib";
  press(author, sender, GLFW_KEY_C, GLFW_MOD_CONTROL);
  CHECK(clipboard == "empty crib");

  const auto crib = bombe_walkthrough::longCrib;
  clipboard = crib;
  press(author, sender, GLFW_KEY_V, GLFW_MOD_CONTROL);
  click(author, sender, {110, 565});
  clipboard = "ZA";
  press(author, sender, GLFW_KEY_V, GLFW_MOD_CONTROL);
  click(author, sender, {555, 105});
  copyAvailable = false;
  press(author, sender, GLFW_KEY_C, GLFW_MOD_CONTROL);
  CHECK(clipboard == "ZA");
  copyAvailable = true;
  press(author, sender, GLFW_KEY_C, GLFW_MOD_CONTROL);
  const auto partial = bombe::decodeChallenge(clipboard);
  CHECK(partial.ciphertext == ciphertext);
  CHECK(partial.crib == crib);
  CHECK_FALSE(partial.cribOffset.has_value());
  CHECK(partial.rotors == bombe::RotorScope::FirstFive);
  CHECK(partial.reflectors == bombe::ReflectorScope::Both);
  CHECK(partial.plugboard == bombe::PlugboardMode::Partial);
  CHECK(bombe::formatLeads(partial.knownLeads) == "ZA");
  CHECK(clipboard.ends_with("\nPairs=ZA"));

  press(author, sender, GLFW_KEY_ESCAPE);
  REQUIRE(author.isOpen());
  click(author, sender, {400, 161});
  click(author, sender, {85, 468});
  click(author, sender, {425, 468});
  click(author, sender, {385, 430});
  clipboard = "1";
  press(author, sender, GLFW_KEY_V, GLFW_MOD_CONTROL);
  click(author, sender, {555, 105});
  press(author, sender, GLFW_KEY_C, GLFW_MOD_CONTROL);
  const auto payload = clipboard;
  const auto shared = bombe::decodeChallenge(payload);
  CHECK(shared.plugboard == bombe::PlugboardMode::Known);
  CHECK(shared.rotors == bombe::RotorScope::Fixed);
  CHECK(shared.reflectors == bombe::ReflectorScope::B);
  CHECK(shared.cribOffset == 0);
  CHECK(payload.find(message) == std::string::npos);
  CHECK(payload.find("Start=") == std::string::npos);
  CHECK(sender.output() == ciphertext);
  CHECK(bombe::formatStarts(sender.settings()) == "MCK");

  const auto readerLauncher = launcherPoint(minimumWidth, minimumHeight, receiver);
  click(reader, receiver, readerLauncher);
  click(reader, receiver, {220, 104});
  click(reader, receiver, {707, 104});
  clipboard = payload + "\nCrib=WRONG";
  click(reader, receiver, {707, 104});
  press(reader, receiver, GLFW_KEY_ENTER);
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
  while (reader.isRunning() && std::chrono::steady_clock::now() < deadline) {
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    reader.update();
  }
  REQUIRE_FALSE(reader.isRunning());
  press(reader, receiver, GLFW_KEY_C, GLFW_MOD_CONTROL);
  CHECK(clipboard == message);
  CHECK(receiver.rotorCount() == 4);
  CHECK(receiver.output() == receiverOutput);
}

TEST_CASE("The Bombe walkthrough solves and replays its puzzle in Workbench",
          "[bombe][workbench]") {
  using namespace bombe_walkthrough;
  PanelInput input;
  input.clickLauncher();
  input.click(220, 104);
  input.click(90, 468);
  input.click(410, 505);
  const auto put = [&](float x, float y, std::string_view text) {
    input.click(x, y);
    input.key(GLFW_KEY_A, GLFW_MOD_CONTROL);
    input.clipboard = text;
    input.key(GLFW_KEY_V, GLFW_MOD_CONTROL);
  };
  const auto solve = [&] {
    input.click(100, 635);
    REQUIRE(input.panel.isRunning());
    input.waitFor([&] { return !input.panel.isRunning(); });
  };
  const auto checkStart = [&](std::string_view expected) {
    input.click(866, 635);
    CHECK(input.clipboard.find("\nStart " + std::string(expected) + " ") != std::string::npos);
  };

  put(110, 225, ciphertext);
  put(110, 350, shortCrib);
  put(110, 430, rings);
  put(385, 430, "1");
  put(110, 565, pairs);
  solve();
  checkStart("BEY");
  input.click(992, 326);
  checkStart("CFY");
  input.click(992, 326);
  checkStart(starts);
  input.click(992, 326);
  checkStart(starts);

  put(110, 350, longCrib);
  solve();
  checkStart(starts);
  input.click(992, 326);
  checkStart(starts);

  input.click(245, 505);
  put(110, 565, "AZ");
  solve();
  checkStart(starts);
  CHECK(input.clipboard.find("Supplied leads AZ\nInferred leads BY CR\n") != std::string::npos);

  input.click(735, 635);
  input.clickBack();
  REQUIRE_FALSE(input.panel.isOpen());
  REQUIRE(input.session.paste(ciphertext) == ciphertext.size());
  CHECK(input.session.output() == plaintext);
}

TEST_CASE("Selecting and copying a Bombe key survives more matches arriving",
          "[bombe][workbench]") {
  PanelInput input;
  const auto request = bombe::parseSearch("BDZGO", "A", "01 01 01", "1",
                                          bombe::PlugboardMode::Known, "");
  REQUIRE(input.session.paste(request.ciphertext) == 5);
  const auto originalOutput = input.session.output();
  input.clickLauncher();
  input.click(220, 104);
  input.clipboard = bombe::encodeChallenge(request);
  input.click(707, 104);
  input.key(GLFW_KEY_F7);
  input.waitFor([&] { return input.panel.isPaused(); });
  CHECK(input.panel.searchStatus() == "Paused at checkpoint");

  input.click(866, 635);
  CHECK(input.panel.actionStatus() == "Recovered key copied");
  const auto firstKey = input.clipboard;
  input.key(GLFW_KEY_C, GLFW_MOD_CONTROL);
  const auto firstPlaintext = input.clipboard;
  REQUIRE(firstPlaintext == "AAAAA");
  input.click(992, 326);
  input.click(866, 635);
  const auto secondKey = input.clipboard;
  CHECK(secondKey != firstKey);
  CHECK(secondKey.starts_with("Rotors I II III"));
  CHECK(secondKey.find("Crib position 1") != std::string::npos);
  input.click(612, 635);
  CHECK(input.panel.actionStatus() == "Plaintext copied");
  CHECK(input.panel.searchStatus() == "Paused at checkpoint");
  const auto secondPlaintext = input.clipboard;
  CHECK(secondPlaintext != firstPlaintext);
  CHECK(input.session.output() == originalOutput);

  input.key(GLFW_KEY_F6);
  input.waitFor([&] { return !input.panel.isRunning(); });
  const std::string outcome(input.panel.searchStatus());
  CHECK(outcome.starts_with("Result limit reached"));
  CHECK(input.panel.actionStatus() == "Plaintext copied");
  input.clipboardWritable = false;
  input.click(866, 635);
  CHECK(input.panel.actionStatus() == "Could not copy the recovered key");
  CHECK(input.panel.searchStatus() == outcome);
  CHECK(input.clipboard == secondPlaintext);
  input.clipboardWritable = true;
  input.click(866, 635);
  CHECK(input.clipboard == secondKey);
  input.click(735, 635);
  CHECK(input.panel.actionStatus() == "Match 2 loaded in Workbench");
  CHECK(input.panel.searchStatus() == outcome);
  CHECK(input.session.input() == request.ciphertext);
  CHECK(input.session.output() == secondPlaintext);
  input.click(595, 326);
  input.click(866, 635);
  CHECK(input.clipboard == firstKey);
}

TEST_CASE("Decipher edits normalized text and selects through wrapped tape positions",
          "[bombe][workbench]") {
  using namespace workbench;
  PanelInput input;
  input.clickLauncher();
  input.clipboard = "aB c.dEf";
  input.key(GLFW_KEY_C, GLFW_MOD_CONTROL);
  CHECK(input.clipboard == "aB c.dEf");
  input.key(GLFW_KEY_V, GLFW_MOD_CONTROL);
  input.key(GLFW_KEY_HOME);
  input.key(GLFW_KEY_DELETE);
  input.key(GLFW_KEY_RIGHT);
  input.key(GLFW_KEY_RIGHT, GLFW_MOD_SHIFT);
  input.key(GLFW_KEY_C, GLFW_MOD_CONTROL);
  CHECK(input.clipboard == "C");
  input.send({.type = EventType::Char, .codepoint = 'x'});
  input.key(GLFW_KEY_END);
  input.key(GLFW_KEY_BACKSPACE);
  input.key(GLFW_KEY_A, GLFW_MOD_CONTROL);
  input.clipboard = "-- 123";
  input.key(GLFW_KEY_V, GLFW_MOD_CONTROL);
  input.key(GLFW_KEY_X, GLFW_MOD_CONTROL);
  CHECK(input.clipboard == "BXDE");

  std::string tape;
  for (std::size_t i = 0; i < enigma::messageLimit; ++i) {
    tape += "ABCDEFGHIJKLMNOPQRSTUVWXYZ"[i % 26];
  }
  input.clipboard = tape + "ABC";
  input.key(GLFW_KEY_V, GLFW_MOD_CONTROL);
  input.key(GLFW_KEY_A, GLFW_MOD_CONTROL);
  input.key(GLFW_KEY_C, GLFW_MOD_CONTROL);
  CHECK(input.clipboard == tape);

  input.key(GLFW_KEY_HOME);
  const auto advance = editorFont().measure("M", 15).x;
  input.click(50 + 4 * advance, 205);
  input.send({.type = EventType::CursorPos, .cursor = {50 + 7 * advance, 205}});
  input.click(50 + 7 * advance, 205, GLFW_RELEASE);
  input.key(GLFW_KEY_C, GLFW_MOD_CONTROL);
  CHECK(input.clipboard == "EF");

  input.key(GLFW_KEY_HOME);
  input.key(GLFW_KEY_DOWN);
  input.key(GLFW_KEY_RIGHT, GLFW_MOD_SHIFT);
  input.key(GLFW_KEY_C, GLFW_MOD_CONTROL);
  const auto secondRow = input.clipboard;
  CHECK(secondRow.size() == 1);
  REQUIRE(secondRow != "A");
  input.key(GLFW_KEY_HOME);
  input.key(GLFW_KEY_PAGE_DOWN);
  input.key(GLFW_KEY_PAGE_UP);
  for (int i = 0; i < 2; ++i) {
    input.send({.type = EventType::Scroll, .cursor = {60, 205}, .scrollY = -0.5});
  }
  input.click(50, 205);
  input.key(GLFW_KEY_RIGHT, GLFW_MOD_SHIFT);
  input.key(GLFW_KEY_C, GLFW_MOD_CONTROL);
  CHECK(input.clipboard == secondRow);

  input.key(GLFW_KEY_END);
  input.key(GLFW_KEY_LEFT, GLFW_MOD_SHIFT);
  input.key(GLFW_KEY_C, GLFW_MOD_CONTROL);
  CHECK(input.clipboard == tape.substr(tape.size() - 1));
  input.resize(defaultWidth, defaultHeight);
  input.key(GLFW_KEY_C, GLFW_MOD_CONTROL);
  CHECK(input.clipboard == tape.substr(tape.size() - 1));
  input.resize(3440, 1080);
  input.key(GLFW_KEY_C, GLFW_MOD_CONTROL);
  CHECK(input.clipboard == tape.substr(tape.size() - 1));
  input.resize(minimumWidth, minimumHeight);
  input.key(GLFW_KEY_ENTER);
  input.click(545, 243);
  input.key(GLFW_KEY_HOME);
  input.key(GLFW_KEY_RIGHT, GLFW_MOD_SHIFT);
  input.key(GLFW_KEY_C, GLFW_MOD_CONTROL);
  const auto decoded = bombe::decipher(tape, {});
  CHECK(input.clipboard == decoded.substr(0, 1));
  input.send({.type = EventType::Char, .codepoint = 'x'});
  input.key(GLFW_KEY_C, GLFW_MOD_CONTROL);
  CHECK(input.clipboard == decoded.substr(0, 1));
  input.click(608, 635);
  CHECK(input.clipboard == decoded);
}

TEST_CASE("Workbench keyboard focus reaches controls and returns from dialogs",
          "[bombe][workbench][keyboard]") {
  using namespace workbench;
  KeyboardApp app;
  app.type("abc");
  REQUIRE(app.session.input() == "ABC");
  app.tab();
  REQUIRE(app.focus() == app.layout.presetsButton);
  app.key(GLFW_KEY_ENTER);
  REQUIRE(app.state.presetsOpen);
  CHECK(app.focus() == app.layout.presetRow(0));
  app.tab(1, GLFW_MOD_SHIFT);
  CHECK(app.focus() == app.layout.presetRow(enigma::historicalPresets().size() - 1));
  app.tab();
  app.key(GLFW_KEY_DOWN);
  CHECK(app.focus() == app.layout.presetRow(1));
  app.key(GLFW_KEY_SPACE);
  CHECK_FALSE(app.state.presetsOpen);
  CHECK(app.focus() == app.layout.presetsButton);
  REQUIRE(app.session.rotorCount() == 4);
  CHECK(app.session.input() == "ABC");

  app.tab(2);
  REQUIRE((app.focus() == app.layout.workbenchMenuButton));
  app.key(GLFW_KEY_SPACE);
  REQUIRE(app.state.workbenchMenuOpen);
  app.tab();
  REQUIRE(app.focus() == app.layout.openPhoto);
  app.key(GLFW_KEY_SPACE);
  REQUIRE(app.state.photoOpen);
  app.tab(2);
  CHECK(app.focus() == app.layout.closePhoto);
  app.send({.type = EventType::WindowResize, .width = defaultWidth, .height = defaultHeight});
  CHECK(app.focus() == app.layout.closePhoto);
  app.key(GLFW_KEY_ESCAPE);
  CHECK_FALSE(app.state.photoOpen);
  CHECK_FALSE(app.shouldClose);
  CHECK((app.focus() == app.layout.workbenchMenuButton));

  app.key(GLFW_KEY_SPACE);
  REQUIRE(app.state.workbenchMenuOpen);
  app.tab(2);
  REQUIRE((app.focus() == app.layout.keyboardHelp));
  app.key(GLFW_KEY_ENTER);
  REQUIRE(app.state.helpOpen);
  CHECK((app.focus() == app.layout.closeHelp));
  app.key(GLFW_KEY_ESCAPE);
  CHECK_FALSE(app.state.helpOpen);
  CHECK((app.focus() == app.layout.workbenchMenuButton));

  app.tabTo(app.layout.reflectorButton);
  app.key(GLFW_KEY_RIGHT);
  REQUIRE(app.focus() == app.layout.rotorCountControl.decrease);
  app.key(GLFW_KEY_ENTER);
  REQUIRE(app.session.rotorCount() == 3);
  CHECK_FALSE(app.focus().has_value());
  app.tabTo(app.layout.reflectorButton);
  app.key(GLFW_KEY_RIGHT);
  REQUIRE(app.focus() == app.layout.rotorCountControl.increase);
  app.key(GLFW_KEY_ENTER);
  REQUIRE(app.session.rotorCount() == 4);
  app.tabTo(app.layout.reflectorButton);
  app.key(GLFW_KEY_DOWN);
  REQUIRE(app.focus() == app.layout.rotorRows[0].modelButton);
  app.key(GLFW_KEY_RIGHT);
  REQUIRE(app.focus() == app.layout.rotorRows[0].start.decrease);
  const auto start = app.session.startAt(0);
  app.key(GLFW_KEY_SPACE);
  CHECK(app.session.startAt(0) == (start + 25) % 26);
  app.key(GLFW_KEY_LEFT);
  REQUIRE((app.focus() == app.layout.rotorRows[0].modelButton));
  const auto model = app.session.rotorTypeAt(0);
  app.key(GLFW_KEY_ENTER);
  REQUIRE(app.state.modelPicker);
  CHECK(app.session.rotorTypeAt(0) == model);
  const auto menu = app.state.modelPicker->menu(app.layout);
  CHECK(app.focus() == menu.option(static_cast<std::size_t>(model)));
  app.key(GLFW_KEY_RIGHT);
  CHECK(app.focus() == menu.option(9));
  app.key(GLFW_KEY_SPACE);
  CHECK_FALSE(app.state.modelPicker);
  CHECK(app.session.rotorTypeAt(0) == 9);
  CHECK(app.focus() == app.layout.rotorRows[0].modelButton);

  app.tabTo(app.layout.clearPlugboard);
  app.key(GLFW_KEY_ENTER);
  CHECK(app.session.plugPairs().empty());
  app.tabTo(app.layout.reflectorButton);
  app.tab();
  app.key(GLFW_KEY_SPACE);
  REQUIRE(app.session.selectedPlug() == 0);
  app.key(GLFW_KEY_RIGHT);
  app.key(GLFW_KEY_ENTER);
  REQUIRE(app.session.plugPairs().size() == 1);
  CHECK(app.session.plugPairs().front() == enigma::PlugPair{0, 1});

  app.tabTo(app.layout.keys[idx(charToIndex('Q'))]);
  app.key(GLFW_KEY_RIGHT);
  app.key(GLFW_KEY_ENTER);
  CHECK(app.session.input() == "ABCW");
}

TEST_CASE("Machine model pickers preserve settings and replay the complete signal path",
          "[workbench][models]") {
  using namespace workbench;
  auto expected = bombe::parseSettings("MCK", "03 02 05", "AZ BY CR");
  std::size_t rotor = 1;
  std::size_t rotorModel = 6;
  std::size_t reflector = 2;
  SECTION("Three rotors") {}
  SECTION("M4 Triton Shark") {
    expected = enigma::historicalPresets()[1].settings;
    rotor = 0;
    rotorModel = 9;
    reflector = 4;
  }
  SECTION("M4 Atlantic Wolfpack") {
    expected = enigma::historicalPresets()[2].settings;
    rotor = 0;
    rotorModel = 9;
    reflector = 4;
  }
  SECTION("Five rotors") {
    expected = bombe::parseSettings("MQKZS", "03 02 05 22 15", "AZ BY CR");
    rotor = 4;
    reflector = 0;
  }

  KeyboardApp app;
  app.session.applySettings(expected);
  app.layout = makeLayout(minimumWidth, minimumHeight, app.session.rotorCount());
  constexpr std::string_view tape = "TIDECHANGETONIGHT";
  app.type(tape);
  REQUIRE(app.session.input() == tape);
  const auto before = app.session.output();

  const auto assertReplay = [&] {
    auto machine = enigma::makeMachine(expected);
    SignalTrace last;
    std::string replay;
    for (char letter : tape) {
      last = machine.processCharWithTrace(letter);
      replay += last.output;
    }
    const auto settings = app.session.settings();
    CHECK(settings.rotorCount == expected.rotorCount);
    CHECK(settings.rotorTypes == expected.rotorTypes);
    CHECK(settings.reflectorIndex == expected.reflectorIndex);
    CHECK(settings.starts == expected.starts);
    CHECK(settings.rings == expected.rings);
    CHECK(settings.plugPairs == expected.plugPairs);
    CHECK(app.session.input() == tape);
    CHECK(app.session.output() == replay);
    REQUIRE(app.session.trace());
    const auto &trace = *app.session.trace();
    CHECK(trace.input == last.input);
    CHECK(trace.plugboardForward == last.plugboardForward);
    CHECK(trace.rotorForward == last.rotorForward);
    CHECK(trace.reflected == last.reflected);
    CHECK(trace.rotorBackward == last.rotorBackward);
    CHECK(trace.output == last.output);
    for (std::size_t i = 0; i < expected.rotorCount; ++i) {
      CHECK(app.session.positionAt(i) == machine.getRotors()[i].getPosition());
    }
  };

  const auto rotorButton = app.layout.rotorRows[rotor].modelButton;
  app.click(center(rotorButton));
  REQUIRE(app.state.modelPicker);
  CHECK(app.state.modelPicker->rotor == rotor);
  CHECK(app.state.modelPicker->choices().size() == enigma::rotorNames.size());
  CHECK(app.state.modelPicker->current(app.session) == expected.rotorTypes[rotor]);
  app.type("B");
  app.click(center(decipherLauncher(app.layout.content)));
  CHECK_FALSE(app.panel.isOpen());
  CHECK_FALSE(app.state.modelPicker);
  CHECK(app.focus() == rotorButton);
  CHECK(app.session.input() == tape);
  CHECK(app.session.output() == before);

  app.key(GLFW_KEY_ENTER);
  REQUIRE(app.state.modelPicker);
  app.send({.type = EventType::WindowResize, .width = defaultWidth, .height = defaultHeight});
  const auto rotorMenu = app.state.modelPicker->menu(app.layout);
  CHECK(app.focus() == rotorMenu.option(static_cast<std::size_t>(expected.rotorTypes[rotor])));
  app.click(center(rotorMenu.option(rotorModel)));
  CHECK_FALSE(app.state.modelPicker);
  CHECK(app.focus() == app.layout.rotorRows[rotor].modelButton);
  expected.rotorTypes[rotor] = static_cast<int>(rotorModel);
  assertReplay();

  app.click(center(app.layout.reflectorButton));
  REQUIRE(app.state.modelPicker);
  CHECK_FALSE(app.state.modelPicker->rotor);
  CHECK(app.state.modelPicker->choices().size() == enigma::reflectorNames.size());
  const auto reflectorMenu = app.state.modelPicker->menu(app.layout);
  CHECK(app.focus() == reflectorMenu.option(static_cast<std::size_t>(expected.reflectorIndex)));
  app.key(GLFW_KEY_ESCAPE);
  CHECK_FALSE(app.state.modelPicker);
  CHECK(app.focus() == app.layout.reflectorButton);
  CHECK_FALSE(app.shouldClose);

  app.key(GLFW_KEY_SPACE);
  REQUIRE(app.state.modelPicker);
  app.click(center(reflectorMenu.option(reflector)));
  CHECK_FALSE(app.state.modelPicker);
  CHECK(app.focus() == app.layout.reflectorButton);
  expected.reflectorIndex = static_cast<int>(reflector);
  assertReplay();
}

TEST_CASE("Keyboard-only Bombe search browses matches and restores the Workbench opener",
          "[bombe][workbench][keyboard]") {
  using namespace bombe_walkthrough;
  KeyboardApp app;
  app.clipboard = ciphertext;
  app.key(GLFW_KEY_V, GLFW_MOD_CONTROL);
  REQUIRE(app.session.input() == ciphertext);
  const auto encrypted = app.session.output();
  app.tab(2);
  app.key(GLFW_KEY_ENTER);
  REQUIRE(app.panel.isOpen());
  app.tab(2, GLFW_MOD_SHIFT);
  app.key(GLFW_KEY_ENTER);

  SECTION("Search, browse and load the key") {
    app.tab(5);
    app.type(ciphertext);
    app.tab();
    app.type(shortCrib);
    app.tab();
    app.key(GLFW_KEY_A, GLFW_MOD_CONTROL);
    app.type(rings);
    app.tab();
    app.type("1");
    app.tab();
    app.key(GLFW_KEY_SPACE);
    app.key(GLFW_KEY_RIGHT);
    app.key(GLFW_KEY_RIGHT);
    app.key(GLFW_KEY_RIGHT);
    app.tab();
    app.key(GLFW_KEY_RIGHT);
    app.key(GLFW_KEY_RIGHT);
    app.key(GLFW_KEY_ENTER);
    app.tab();
    app.type(pairs);
    app.tab();
    app.key(GLFW_KEY_ENTER);
    REQUIRE(app.panel.isRunning());
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (app.panel.isRunning() && std::chrono::steady_clock::now() < deadline) {
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
      app.panel.update();
    }
    REQUIRE_FALSE(app.panel.isRunning());
    CHECK(app.session.output() == encrypted);
    app.key(GLFW_KEY_C, GLFW_MOD_CONTROL);
    REQUIRE(app.clipboard.starts_with("CHECHFM"));
    app.tab(2);
    app.key(GLFW_KEY_ENTER);
    app.key(GLFW_KEY_SPACE);
    app.key(GLFW_KEY_C, GLFW_MOD_CONTROL);
    REQUIRE(app.clipboard == plaintext);
    app.tab(2);
    app.key(GLFW_KEY_RIGHT);
    app.key(GLFW_KEY_ENTER);
    CHECK(app.session.output() == plaintext);
  }

  SECTION("Challenge dialog traps focus and returns to Preview share") {
    app.tab(3);
    app.clipboard = bombe::encodeChallenge(bombe::parseSearch(
        std::string(ciphertext), std::string(longCrib), rings, "1", bombe::PlugboardMode::Known, pairs));
    const auto payload = app.clipboard;
    app.key(GLFW_KEY_ENTER);
    app.tab(1, GLFW_MOD_SHIFT);
    app.key(GLFW_KEY_ENTER);
    app.tab(2, GLFW_MOD_SHIFT);
    app.clipboard.clear();
    app.key(GLFW_KEY_SPACE);
    REQUIRE(app.clipboard == payload);
    app.tab();
    app.key(GLFW_KEY_SPACE);
    REQUIRE(app.panel.isOpen());
    app.key(GLFW_KEY_ENTER);
    app.clipboard.clear();
    app.key(GLFW_KEY_SPACE);
    REQUIRE(app.clipboard == payload);
    app.key(GLFW_KEY_ESCAPE);
    REQUIRE(app.panel.isOpen());
  }

  app.key(GLFW_KEY_ESCAPE);
  CHECK_FALSE(app.panel.isOpen());
  CHECK_FALSE(app.shouldClose);
  CHECK(app.focus() == workbench::decipherLauncher(app.layout.content));
}
