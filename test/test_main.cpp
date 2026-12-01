#include "Charactermap.hpp"
#include "EnigmaMachine.hpp"
#include "EnigmaSettings.hpp"
#include "workbench/Session.hpp"
#ifndef ENIGMA_CORE_ONLY
#include "workbench/AudioEngine.hpp"
#include "workbench/DrawCommand.hpp"
#include "workbench/FontAtlas.hpp"
#include "workbench/Geometry.hpp"
#include "workbench/ImageDecoder.hpp"
#include "workbench/Input.hpp"
#include "workbench/Layout.hpp"
#include "workbench/Typography.hpp"
#include "workbench/View.hpp"
#include "workbench/VulkanRenderer.hpp"
#endif
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <stdexcept>

#if defined(__has_feature)
#if __has_feature(address_sanitizer)
extern "C" const char *__lsan_default_suppressions() {
  return "leak:libasound\nleak:libpipewire\nleak:libasound_module_pcm_pipewire\n";
}
#endif
#endif

#if !defined(__has_feature) && defined(__SANITIZE_ADDRESS__)
extern "C" const char *__lsan_default_suppressions() {
  return "leak:libasound\nleak:libpipewire\nleak:libasound_module_pcm_pipewire\n";
}
#endif

TEST_CASE("Enigma Reversibility", "[enigma]") {
  Rotor rotor1("EKMFLGDQVZNTOWYHXUSPAIBRCJ", 'Q');
  Rotor rotor2("AJDKSIRUXBLHWTMCQGZNPYFVOE", 'E');
  Rotor rotor3("BDFHJLCPRTXVZNYEIWGAKMUSQO", 'V');
  rotor1.setPosition(charToIndex('A'));
  rotor2.setPosition(charToIndex('B'));
  rotor3.setPosition(charToIndex('C'));

  std::vector<Rotor> rotors;
  rotors.push_back(rotor1);
  rotors.push_back(rotor2);
  rotors.push_back(rotor3);

  Reflector reflector("YRUHQSLDPXNGOKMIEBFZCWVJAT");
  Plugboard plugboard;
  plugboard.addWire(charToIndex('A'), charToIndex('Z'));
  plugboard.addWire(charToIndex('B'), charToIndex('Y'));

  EnigmaMachine enigma(plugboard, rotors, reflector);

  std::string plaintext = "HELLOWORLDTHISISATEST";
  std::string ciphertext = enigma.processString(plaintext);

  // Reset
  rotor1.setPosition(charToIndex('A'));
  rotor2.setPosition(charToIndex('B'));
  rotor3.setPosition(charToIndex('C'));

  std::vector<Rotor> resetRotors;
  resetRotors.push_back(rotor1);
  resetRotors.push_back(rotor2);
  resetRotors.push_back(rotor3);

  EnigmaMachine enigmaDecrypt(plugboard, resetRotors, reflector);
  std::string decrypted = enigmaDecrypt.processString(ciphertext);

  REQUIRE(plaintext == decrypted);
}

TEST_CASE("Signal traces expose each encryption stage", "[enigma][trace]") {
  Rotor rotor1("EKMFLGDQVZNTOWYHXUSPAIBRCJ", 'Q');
  Rotor rotor2("AJDKSIRUXBLHWTMCQGZNPYFVOE", 'E');
  Rotor rotor3("BDFHJLCPRTXVZNYEIWGAKMUSQO", 'V');
  std::vector<Rotor> rotors{rotor1, rotor2, rotor3};

  Plugboard plugboard;
  plugboard.addWire(charToIndex('A'), charToIndex('Z'));
  Reflector reflector("YRUHQSLDPXNGOKMIEBFZCWVJAT");

  EnigmaMachine tracedMachine(plugboard, rotors, reflector);
  EnigmaMachine referenceMachine(plugboard, rotors, reflector);
  const SignalTrace trace = tracedMachine.processCharWithTrace('A');

  REQUIRE(trace.input == 'A');
  REQUIRE(trace.plugboardForward == 'Z');
  REQUIRE(trace.rotorForward.size() == 3);
  REQUIRE(trace.rotorBackward.size() == 3);
  REQUIRE(trace.output == referenceMachine.processChar('A'));
}

TEST_CASE("Invalid wiring cannot create a broken rotor or reflector",
          "[enigma]") {
  CHECK_THROWS_AS(Rotor("AAAAAAAAAAAAAAAAAAAAAAAAAA", 'Q'),
                  std::invalid_argument);
  CHECK_THROWS_AS(Reflector("BCDEFGHIJKLMNOPQRSTUVWXYZA"),
                  std::invalid_argument);
}

TEST_CASE("Workbench edits replay the message from its configured start",
          "[workbench]") {
  workbench::Session edited;
  for (char letter : std::string("ENIGMA")) {
    REQUIRE(edited.typeLetter(letter));
  }
  edited.backspace();
  edited.adjustRotor(2, -1, 1);
  REQUIRE(edited.selectPlug(charToIndex('C')) ==
          workbench::PlugAction::Selected);
  REQUIRE(edited.selectPlug(charToIndex('A')) ==
          workbench::PlugAction::Connected);
  REQUIRE_FALSE(edited.isPlugConnected(charToIndex('Z')));

  workbench::Session fresh;
  fresh.adjustRotor(2, -1, 1);
  REQUIRE(fresh.selectPlug(charToIndex('A')) == workbench::PlugAction::Removed);
  REQUIRE(fresh.selectPlug(charToIndex('A')) ==
          workbench::PlugAction::Selected);
  REQUIRE(fresh.selectPlug(charToIndex('C')) ==
          workbench::PlugAction::Connected);
  for (char letter : std::string("ENIGM")) {
    REQUIRE(fresh.typeLetter(letter));
  }
  REQUIRE(edited.input() == fresh.input());
  REQUIRE(edited.output() == fresh.output());
  REQUIRE(edited.positionAt(2) == fresh.positionAt(2));
  if (const auto &trace = edited.trace()) {
    REQUIRE(trace->input == 'M');
  } else {
    FAIL("The edited message should have a signal trace");
  }
}

TEST_CASE("Pasting formats letters without altering how the machine steps",
          "[workbench]") {
  workbench::Session pasted;
  workbench::Session typed;
  REQUIRE(pasted.paste("Enig-ma! 123") == 6);
  for (const char letter : std::string("ENIGMA")) {
    REQUIRE(typed.typeLetter(letter));
  }
  CHECK(pasted.input() == typed.input());
  CHECK(pasted.output() == typed.output());
  CHECK(pasted.positionAt(2) == typed.positionAt(2));

  CHECK(pasted.paste(std::string(workbench::messageLimit, 'z')) ==
        workbench::messageLimit - 6);
  CHECK(pasted.input().size() == workbench::messageLimit);
  CHECK(pasted.paste("MORE") == 0);
}

TEST_CASE("Pasting can reuse the session's own tape", "[workbench]") {
  const std::string message = "THEQUICKBROWNFOXJUMPSOVERTHELAZYDOG";
  workbench::Session session;
  REQUIRE(session.paste(message) == message.size());

  SECTION("Plaintext") {
    REQUIRE(session.paste(session.input()) == message.size());
    CHECK(session.input() == message + message);
  }

  SECTION("Ciphertext") {
    const std::string ciphertext = session.output();
    REQUIRE(session.paste(session.output()) == ciphertext.size());
    CHECK(session.input() == message + ciphertext);
  }
}

TEST_CASE("Changing the rotor count rebuilds the entire tape and trace",
          "[workbench]") {
  workbench::Session session;
  REQUIRE(session.rotorCount() == 3);
  REQUIRE(session.paste("The signal follows every rotor") == 26);
  const auto plaintext = session.input();
  const auto threeRotorOutput = session.output();

  REQUIRE(session.setRotorCount(4));
  if (const auto &trace = session.trace()) {
    CHECK(trace->rotorForward.size() == 4);
    CHECK(trace->rotorBackward.size() == 4);
  } else {
    FAIL("The four-rotor machine should have a signal trace");
  }
  const auto fourRotorOutput = session.output();
  CHECK(fourRotorOutput != threeRotorOutput);

  REQUIRE(session.setRotorCount(5));
  if (const auto &trace = session.trace()) {
    CHECK(trace->rotorForward.size() == 5);
    CHECK(trace->rotorBackward.size() == 5);
  } else {
    FAIL("The five-rotor machine should have a signal trace");
  }
  CHECK(session.output() != fourRotorOutput);
  session.adjustRotor(4, 1, 2);
  const auto adjustedOutput = session.output();
  CHECK_FALSE(session.setRotorCount(6));
  CHECK_FALSE(session.setRotorCount(2));
  CHECK(session.rotorCount() == 5);
  CHECK(session.output() == adjustedOutput);

  REQUIRE(session.setRotorCount(3));
  CHECK(session.output() == threeRotorOutput);
  REQUIRE(session.setRotorCount(5));
  CHECK(session.startAt(4) == 1);
  CHECK(session.ringAt(4) == 2);
  CHECK(session.output() == adjustedOutput);
  CHECK(session.input() == plaintext);

  session.reset();
  CHECK(session.rotorCount() == 3);
  CHECK(session.input().empty());
}

TEST_CASE("Four and five rotor configurations can decipher their output",
          "[workbench]") {
  const std::string message = "EVERYROTORSTEPCOUNTSWHENDECIPHERINGMESSAGES";
  for (std::size_t count = 4; count <= workbench::maximumRotorCount; ++count) {
    CAPTURE(count);
    workbench::Session sender;
    workbench::Session receiver;
    REQUIRE(sender.setRotorCount(count));
    REQUIRE(receiver.setRotorCount(count));
    sender.adjustRotor(count - 1, -1, 2);
    receiver.adjustRotor(count - 1, -1, 2);
    REQUIRE(sender.paste(message) == message.size());
    REQUIRE(receiver.paste(sender.output()) == message.size());
    CHECK(receiver.output() == message);
  }
}

#ifndef ENIGMA_CORE_ONLY

TEST_CASE("Geometry math and collision hit tests", "[workbench][geometry]") {
  using namespace workbench;

  const Rectangle box{10.0F, 20.0F, 100.0F, 50.0F};
  CHECK(right(box) == 110.0F);
  CHECK(bottom(box) == 70.0F);
  CHECK(center(box).x == 60.0F);
  CHECK(center(box).y == 45.0F);

  const Rectangle inset = insetBy(box, 5.0F);
  CHECK(inset.x == 15.0F);
  CHECK(inset.y == 25.0F);
  CHECK(inset.width == 90.0F);
  CHECK(inset.height == 40.0F);

  CHECK(checkCollisionPointRec({50.0F, 40.0F}, box));
  CHECK(checkCollisionPointRec({10.0F, 20.0F}, box));   // boundary
  CHECK(checkCollisionPointRec({110.0F, 70.0F}, box));  // boundary
  CHECK_FALSE(checkCollisionPointRec({9.9F, 40.0F}, box));
  CHECK_FALSE(checkCollisionPointRec({110.1F, 40.0F}, box));

  const Vector2 circleCenter{100.0F, 100.0F};
  constexpr float radius = 25.0F;
  CHECK(checkCollisionPointCircle({100.0F, 100.0F}, circleCenter, radius));
  CHECK(checkCollisionPointCircle({125.0F, 100.0F}, circleCenter, radius)); // on edge
  CHECK_FALSE(checkCollisionPointCircle({126.0F, 100.0F}, circleCenter, radius));

  CHECK(srgbToLinearChannel(0.0F) == 0.0F);
  CHECK(srgbToLinearChannel(1.0F) == 1.0F);
  const auto bgLin = colorToLinear(theme::canvas);
  CHECK(bgLin[3] == 1.0F);
  CHECK(bgLin[0] > 0.0F);
}

TEST_CASE("Responsive layout preserves minimum bounds and rotor counts",
          "[workbench][layout]") {
  using namespace workbench;

  SECTION("Minimum window size") {
    const Layout minLayout = makeLayout(minimumWidth, minimumHeight, 3);
    CHECK(minLayout.content.width > 0.0F);
    CHECK(minLayout.content.height > 0.0F);
    CHECK(minLayout.keyboard.width > 0.0F);
    CHECK(minLayout.machine.width > 0.0F);
    CHECK(minLayout.keys.size() == 26);
    CHECK(minLayout.plugCenters.size() == 26);
    CHECK(minLayout.plugRadius > 0.0F);
  }

  SECTION("Rotor counts 3, 4, and 5 adjust row bounds") {
    for (std::size_t count = 3; count <= 5; ++count) {
      const Layout layout = makeLayout(1320, 840, count);
      for (std::size_t i = 0; i < count; ++i) {
        CHECK(layout.rotorRows[i].bounds.width > 0.0F);
        CHECK(layout.rotorRows[i].bounds.height > 0.0F);
        if (i > 0) {
          CHECK(layout.rotorRows[i].bounds.y >
                layout.rotorRows[i - 1].bounds.y);
        }
      }
    }
  }

  SECTION("Rotor count is clamped to supported range") {
    const Layout clampedMin = makeLayout(1320, 840, 1);
    const Layout clampedMax = makeLayout(1320, 840, 10);
    const Layout three = makeLayout(1320, 840, 3);
    const Layout five = makeLayout(1320, 840, 5);
    CHECK(clampedMin.rotorRows[0].bounds == three.rotorRows[0].bounds);
    CHECK(clampedMax.rotorRows[4].bounds == five.rotorRows[4].bounds);
  }

  SECTION("Tapes grow while keys, sockets and overlays fit the window") {
    const auto contains = [](Rectangle outer, Rectangle inner) {
      return checkCollisionPointRec({inner.x, inner.y}, outer) &&
             checkCollisionPointRec({right(inner), bottom(inner)}, outer);
    };
    constexpr std::array sizes{std::pair{minimumWidth, minimumHeight},
                               std::pair{defaultWidth, defaultHeight},
                               std::pair{1080, 1160},
                               std::pair{3440, 1080}};
    for (const auto &[width, height] : sizes) {
      const Rectangle window{0, 0, static_cast<float>(width), static_cast<float>(height)};
      for (const auto count : {minimumRotorCount, maximumRotorCount}) {
        const auto layout = makeLayout(width, height, count);
        CHECK(contains(window, layout.content));
        CHECK(center(layout.content).x == center(window).x);
        CHECK(contains(window, layout.presetsMenu));
        CHECK(contains(layout.photoViewer, layout.closePhoto));
        CHECK(contains(layout.message, layout.createChallenge));
        CHECK(contains(layout.machine, layout.lampboard));
        CHECK(contains(layout.machine, layout.keyboard));
        CHECK(contains(layout.machine, layout.rotors));
        CHECK(contains(layout.machine, layout.plugboard));
        CHECK(bottom(layout.lampboard) < layout.keyboard.y);
        CHECK(bottom(layout.rotors) < layout.plugboard.y);
        CHECK((bottom(layout.machine) < layout.message.y));
        CHECK((bottom(layout.message) < layout.signal.y));
        CHECK((layout.signal.height <= 118.0F));
        CHECK(contains(layout.rotors, layout.rotorRows[count - 1].bounds));
        const auto menu = layout.modelMenu(layout.rotorRows[count - 1].modelButton,
                                           enigma::rotorNames.size());
        CHECK(contains(layout.content, menu.bounds));
        for (std::size_t i = 0; i < enigma::rotorNames.size(); ++i) {
          CHECK(contains(menu.bounds, menu.option(i)));
        }
        for (const auto key : layout.keys) {
          CHECK(contains(layout.keyboard, key));
        }
        for (std::size_t i = 0; i < layout.plugCenters.size(); ++i) {
          const auto point = layout.plugCenters[i];
          const float radius = layout.plugRadius + 1.5F;
          CHECK(contains(layout.plugboard, {point.x - radius, point.y - radius,
                                           2 * radius, 2 * radius}));
          CHECK(point.y + radius < layout.clearPlugboard.y);
          for (std::size_t j = 0; j < i; ++j) {
            CHECK_FALSE(checkCollisionPointCircle(point, layout.plugCenters[j],
                                                 2 * radius));
          }
        }
      }
    }
    const auto compact = makeLayout(minimumWidth, minimumHeight, maximumRotorCount);
    const auto roomy = makeLayout(defaultWidth, defaultHeight, maximumRotorCount);
    CHECK(roomy.message.height > compact.message.height);
  }

  SECTION("Desktop scaling keeps pointer input aligned with rendered keys") {
    const auto compact = makeUiViewport(minimumWidth, minimumHeight);
    CHECK((compact.toLayout({500, 450}) == Vector2{500, 450}));

    const auto view = makeUiViewport(1880, 1160);
    CHECK((view.width >= defaultWidth));
    CHECK((view.height == defaultHeight));
    CHECK((1880.0F / static_cast<float>(view.width) > 1.3F));
    const auto layout = makeLayout(view.width, view.height, minimumRotorCount);
    const auto key = layout.keys[idx(charToIndex('Q'))];
    const auto target = center(key);
    const Vector2 cursor{target.x * 1880.0F / static_cast<float>(view.width),
                         target.y * 1160.0F / static_cast<float>(view.height)};
    CHECK(checkCollisionPointCircle(view.toLayout(cursor), target,
                                    keyboardKeyRadius(key)));
  }
}

TEST_CASE("Input event pipeline processes keyboard, mouse, and modal priority",
          "[workbench][input]") {
  using namespace workbench;

  Session session;
  Layout layout = makeLayout(1320, 840, session.rotorCount());
  InterfaceState state;
  bool shouldClose = false;
  std::string clipboardStorage;

  PlatformContext platform{
      .setClipboard = [&](std::string_view text) { clipboardStorage = text; return true; },
      .getClipboard = [&]() -> std::string { return clipboardStorage; }};

  SECTION("Typing converts lowercase to uppercase and steps cipher") {
    InputEvent e{};
    e.type = EventType::Char;
    e.codepoint = 'e';
    CHECK(handleEvent(session, layout, state, e, platform, shouldClose));
    CHECK(session.input() == "E");
    CHECK(state.steppedRotors[session.rotorCount() - 1]);

    e.codepoint = 'n';
    CHECK(handleEvent(session, layout, state, e, platform, shouldClose));
    CHECK(session.input() == "EN");

    // Non-letters ignored
    e.codepoint = '1';
    CHECK_FALSE(handleEvent(session, layout, state, e, platform, shouldClose));
    CHECK(session.input() == "EN");

    // Backspace
    InputEvent backspaceEvent{};
    backspaceEvent.type = EventType::Key;
    backspaceEvent.key = 259; // KeyBackspace
    backspaceEvent.action = 1;
    CHECK(handleEvent(session, layout, state, backspaceEvent, platform, shouldClose));
    CHECK(session.input() == "E");
    CHECK_FALSE(state.steppedRotors[session.rotorCount() - 1]);
  }

  SECTION("Shortcuts Ctrl+C and Ctrl+V") {
    session.typeLetter('A');
    session.typeLetter('B');
    const std::string out = session.output();

    // Ctrl+C
    InputEvent ctrlC{};
    ctrlC.type = EventType::Key;
    ctrlC.key = 67; // KeyC
    ctrlC.mods = 2; // ModControl
    ctrlC.action = 1;
    CHECK(handleEvent(session, layout, state, ctrlC, platform, shouldClose));
    CHECK(clipboardStorage == out);
    CHECK(state.status.current() == "Ciphertext copied");
    CHECK(state.status.tone == StatusTone::Success);

    // Clear button via click
    InputEvent clickClear{};
    clickClear.type = EventType::MouseButton;
    clickClear.button = 0;
    clickClear.action = 1;
    clickClear.cursor = center(layout.clear);
    CHECK(handleEvent(session, layout, state, clickClear, platform, shouldClose));
    CHECK(session.input().empty());
    CHECK(state.status.current() == "Message cleared");

    // Ctrl+V
    InputEvent ctrlV{};
    ctrlV.type = EventType::Key;
    ctrlV.key = 86; // KeyV
    ctrlV.mods = 2; // ModControl
    ctrlV.action = 1;
    CHECK(handleEvent(session, layout, state, ctrlV, platform, shouldClose));
    CHECK(session.input() == out);
    CHECK_FALSE(state.steppedRotors[session.rotorCount() - 1]);
    CHECK(state.status.current() == "Pasted 2 letters");

    session.clearMessage();
    clipboardStorage.assign(messageLimit, 'A');
    CHECK(handleEvent(session, layout, state, ctrlV, platform, shouldClose));
    REQUIRE((session.output().size() == messageLimit));
    const auto completeCiphertext = session.output();
    CHECK(handleEvent(session, layout, state, ctrlC, platform, shouldClose));
    CHECK((clipboardStorage == completeCiphertext));

    platform.setClipboard = [](std::string_view) { return false; };
    CHECK(handleEvent(session, layout, state, ctrlC, platform, shouldClose));
    CHECK(state.status.current() == "Could not copy ciphertext");
    CHECK(state.status.tone == StatusTone::Error);
  }

  SECTION("Workbench utility menu resets the session and saved-session request") {
    REQUIRE(session.typeLetter('A'));
    InputEvent click{.type = EventType::MouseButton, .action = 1,
                     .cursor = center(layout.workbenchMenuButton)};
    CHECK(handleEvent(session, layout, state, click, platform, shouldClose));
    REQUIRE(state.workbenchMenuOpen);
    click.cursor = center(layout.reset);
    CHECK(handleEvent(session, layout, state, click, platform, shouldClose));
    CHECK(session.input().empty());
    CHECK(state.clearSavedSessionRequested);
    CHECK_FALSE(state.workbenchMenuOpen);
    CHECK((state.status.current() == "Machine reset to defaults"));
  }

  SECTION("A resized round key responds on its face") {
    CHECK(handleEvent(session, layout, state, {.type = EventType::WindowResize,
                                              .width = 3440, .height = 1080},
                      platform, shouldClose));
    const auto key = layout.keys[idx(charToIndex('Q'))];
    InputEvent click{.type = EventType::MouseButton, .action = 1,
                     .cursor = {key.x + 1, key.y + 1}};
    CHECK(handleEvent(session, layout, state, click, platform, shouldClose));
    CHECK(session.input().empty());
    click.cursor = center(key);
    CHECK(handleEvent(session, layout, state, click, platform, shouldClose));
    CHECK(session.input() == "Q");
  }

  SECTION("Modal priority: Escape closes photo modal first, then exits") {
    // Open the utility menu, then its photo modal.
    InputEvent clickPhoto{.type = EventType::MouseButton, .action = 1,
                          .cursor = center(layout.workbenchMenuButton)};
    CHECK(handleEvent(session, layout, state, clickPhoto, platform, shouldClose));
    REQUIRE(state.workbenchMenuOpen);
    clickPhoto.cursor = center(layout.openPhoto);
    CHECK(handleEvent(session, layout, state, clickPhoto, platform, shouldClose));
    CHECK(state.photoOpen);
    CHECK_FALSE(shouldClose);

    // Escape while photo is open
    InputEvent esc{};
    esc.type = EventType::Key;
    esc.key = 256; // KeyEscape
    esc.action = 1;
    CHECK(handleEvent(session, layout, state, esc, platform, shouldClose));
    CHECK_FALSE(state.photoOpen);
    CHECK_FALSE(shouldClose);

    // Escape while photo is closed exits window
    CHECK(handleEvent(session, layout, state, esc, platform, shouldClose));
    CHECK(shouldClose);
  }

  SECTION("Rotor count stepper click recomputes layout") {
    InputEvent clickInc{};
    clickInc.type = EventType::MouseButton;
    clickInc.button = 0;
    clickInc.action = 1;
    clickInc.cursor = center(layout.rotorCountControl.increase);
    CHECK(handleEvent(session, layout, state, clickInc, platform, shouldClose));
    CHECK(session.rotorCount() == 4);
  }

  SECTION("Preset rows handle clicks across their visible width") {
    layout = makeLayout(minimumWidth, minimumHeight, session.rotorCount());
    const auto presets = enigma::historicalPresets();
    REQUIRE(presets.size() > 1);

    InputEvent click{};
    click.type = EventType::MouseButton;
    click.button = 0;
    click.action = 1;
    click.cursor = center(layout.presetsButton);
    CHECK(handleEvent(session, layout, state, click, platform, shouldClose));
    REQUIRE(state.presetsOpen);
    handleEvent(session, layout, state, {.type = EventType::Char, .codepoint = 'A'},
                platform, shouldClose);
    CHECK(session.input().empty());

    const auto row = layout.presetRow(1);
    click.cursor = {right(row) - 2, center(row).y};
    CHECK(handleEvent(session, layout, state, click, platform, shouldClose));
    CHECK_FALSE(state.presetsOpen);
    CHECK(session.rotorCount() == presets[1].settings.rotorCount);
    CHECK(session.reflectorIndex() == presets[1].settings.reflectorIndex);
  }
}

TEST_CASE("Font atlas loads TTF and measures text accurately",
          "[workbench][font]") {
  using namespace workbench;

  FontAtlas atlas;
  const std::string fontPath = std::string("assets/") + type::uiFace;
  REQUIRE(atlas.load(fontPath, 48, controlGlyphs));
  CHECK(atlas.baseSize() == 48);
  CHECK(atlas.ascent() > 0.0F);
  CHECK(atlas.lineHeight() > 0.0F);
  CHECK(atlas.atlasWidth() == 1024);
  CHECK(atlas.atlasHeight() == 1024);

  const auto *glyphM = atlas.findGlyph('M');
  REQUIRE(glyphM != nullptr);
  CHECK(glyphM->advanceX > 0.0F);

  const auto *glyphArrow = atlas.findGlyph(0x2192); // Arrow glyph
  REQUIRE(glyphArrow != nullptr);

  const auto extent = atlas.measure("Enigma Workbench", 24.0F);
  CHECK(extent.x > 0.0F);
  CHECK(extent.y == 24.0F);

  const float advance = atlas.lineAdvance(24.0F);
  CHECK(advance > extent.y);
  CHECK(atlas.measure("M\nM", 24.0F).y == extent.y + advance);

  DrawList lines;
  lines.addText(atlas, "M\nM", {0, 0}, 24.0F);
  REQUIRE(lines.vertices().size() == 8);
  CHECK_THAT(lines.vertices()[4].pos[1] - lines.vertices()[0].pos[1],
             Catch::Matchers::WithinAbs(advance, 0.001));

  const auto emptyExtent = atlas.measure("", 24.0F);
  CHECK(emptyExtent.x == 0.0F);
  CHECK(emptyExtent.y == 0.0F);
}

TEST_CASE("ImageDecoder decodes museum JPEG and handles corrupted files",
          "[workbench][image]") {
  using namespace workbench;

  const auto valid = decodeJpeg("assets/Enigma-Imperial-War-Museum.jpg");
  REQUIRE(valid.valid);
  CHECK(valid.width == 1414);
  CHECK(valid.height == 1886);
  CHECK(valid.rgba.size() == std::size_t{1414} * 1886 * 4);

  const auto missing = decodeJpeg("assets/non_existent_file.jpg");
  CHECK_FALSE(missing.valid);
}

TEST_CASE("2D DrawList batches primitives and preserves order",
          "[workbench][draw]") {
  using namespace workbench;

  DrawList dl;
  dl.addRectangle({0.0F, 0.0F, 100.0F, 50.0F}, theme::sheet);
  dl.addBox({10.0F, 10.0F, 40.0F, 30.0F}, theme::chassisWell, theme::chassisRule);
  dl.addLine({0.0F, 0.0F}, {50.0F, 50.0F}, 2.0F, theme::amberEdge);
  dl.addCircle({25.0F, 25.0F}, 10.0F, theme::amberFill);

  CHECK(dl.vertices().size() > 0);
  CHECK(dl.indices().size() > 0);
  // All solid primitives should merge into 1 batch
  REQUIRE(dl.batches().size() == 1);
  CHECK(dl.batches()[0].pipeline == PipelineType::Solid);

  // Adding sampled primitive splits the batch
  dl.addTexturedQuad(42, {0.0F, 0.0F, 50.0F, 50.0F},
                     {0.0F, 0.0F, 50.0F, 50.0F}, white, {100.0F, 100.0F});
  REQUIRE(dl.batches().size() == 2);
  CHECK(dl.batches()[1].pipeline == PipelineType::Sampled);
  CHECK(dl.batches()[1].textureId == 42);

  // Full workbench scene generation
  Session session;
  InterfaceState state;
  Assets assets;
  const auto root = resolveAssetDirectory() + "/";
  assets.ui.load(root + type::uiFace, 48, controlGlyphs);
  assets.uiEmphasis.load(root + type::emphasisFace, 48, controlGlyphs);
  assets.mono.load(root + type::monoFace, 44, controlGlyphs);
  assets.title.load(root + type::titleFace, 64);
  Layout layout = makeLayout(1320, 840, 3);

  dl.clear();
  drawWorkbench(session, layout, assets, state, {0.0F, 0.0F}, dl, 1320, 840);
  CHECK(dl.batches().size() > 0);
  CHECK(dl.vertices().size() > 100);

  // With photo modal open
  state.photoOpen = true;
  dl.clear();
  drawWorkbench(session, layout, assets, state, {0.0F, 0.0F}, dl, 1320, 840);
  CHECK(dl.batches().size() > 0);
}

TEST_CASE("VulkanRenderer cleanly fails initialization without a window",
          "[workbench][vulkan]") {
  using namespace workbench;

  VulkanRenderer renderer;
  CHECK_FALSE(renderer.init(nullptr));
  CHECK_FALSE(renderer.isInitialized());
  renderer.shutdown(); // Idempotent shutdown
}

TEST_CASE("Font fallback loads alternate face when primary is missing",
          "[workbench][font]") {
  using namespace workbench;

  FontAtlas atlas;
  const std::string root = resolveAssetDirectory() + "/";
  // A missing face falls back to the bundled interface font.
  const bool loaded =
      loadFontWithFallback(atlas, root, "NonExistentFont.ttf", 32);
  REQUIRE(loaded);
  CHECK(atlas.baseSize() == 32);
  CHECK(atlas.findGlyph('A') != nullptr);

  // If no faces exist in invalid directory, it should fail cleanly
  FontAtlas missingAtlas;
  const bool missingLoaded =
      loadFontWithFallback(missingAtlas, "invalid_non_existent_dir/",
                           "NoSuchFont.ttf", 32);
  CHECK_FALSE(missingLoaded);
}

TEST_CASE(
    "Asset loading initializes fonts and photo with graceful error handling",
    "[workbench][assets]") {
  using namespace workbench;

  VulkanRenderer uninitializedRenderer;
  // Should successfully rasterize fonts on CPU even if GPU renderer is not initialized
  Assets assets = loadAssets(uninitializedRenderer);
  CHECK(assets.fontsLoaded);
  CHECK(assets.title.baseSize() == 64);
  CHECK(assets.ui.baseSize() == 48);
  CHECK((assets.uiEmphasis.baseSize() == 48));
  CHECK((assets.uiEmphasis.bitmap() != assets.ui.bitmap()));
  CHECK(assets.mono.baseSize() == 44);
  // Without GPU device, textures remain 0
  CHECK(assets.title.textureId() == 0);
  CHECK(assets.ui.textureId() == 0);
  CHECK_FALSE(assets.fontTexturesReady());
  CHECK(assets.mono.textureId() == 0);

  CHECK((assets.brandMark.size == Vector2{144, 144}));
  CHECK((assets.enamel.size.x > 0));
  CHECK((assets.tapePaper.size.x > 0));
  const auto keycap = decodeTgaSprite(resolveAssetDirectory() + "/workbench-keycap.tga");
  REQUIRE(keycap.valid);
  REQUIRE((keycap.width == 128));
  REQUIRE((keycap.height == 128));
  CHECK((keycap.rgba[3] == 0));
  CHECK((keycap.rgba[4 * (64 * keycap.width + 64) + 3] >= 250));
  CHECK_FALSE(decodeTgaSprite(resolveAssetDirectory() + "/workbench-paper.jpg").valid);

  const float logicalWidth = assets.ui.measure("ENIGMA", 24.0F).x;
  const float groupWidth = assets.mono.measure("MMMMM ", 15.0F).x;
  const float lineAdvance = assets.mono.lineAdvance(15.0F);
  const float baseline = assets.mono.baselineOffset(15.0F);
  for (const float scale : {1.25F, 2.0F, 4.0F}) {
    CAPTURE(scale);
    REQUIRE(reloadFontAtlases(uninitializedRenderer, assets, scale));
    CHECK(assets.title.baseSize() == static_cast<int>(64 * scale));
    CHECK(assets.ui.baseSize() == static_cast<int>(48 * scale));
    CHECK((assets.uiEmphasis.baseSize() == static_cast<int>(48 * scale)));
    CHECK(assets.mono.baseSize() == static_cast<int>(44 * scale));
    CHECK(std::abs(assets.ui.measure("ENIGMA", 24.0F).x - logicalWidth) < 0.01F);
    CHECK(std::abs(assets.mono.measure("MMMMM ", 15.0F).x - groupWidth) < 0.01F);
    CHECK(std::abs(assets.mono.lineAdvance(15.0F) - lineAdvance) < 0.01F);
    CHECK(std::abs(assets.mono.baselineOffset(15.0F) - baseline) < 0.01F);
    CHECK(assets.title.findGlyph('~'));
    CHECK(assets.ui.findGlyph('~'));
    CHECK(assets.mono.findGlyph('~'));
  }
  CHECK_FALSE(reloadFontAtlases(uninitializedRenderer, assets, 1.5F,
                                "invalid_non_existent_dir"));
  CHECK(assets.ui.baseSize() == 192);
}

TEST_CASE("Kriegsmarine Enigma M4 and Greek Rotors stationary operation",
          "[enigma][m4]") {
  // Kriegsmarine Enigma M4: Thin Reflector Bruno, Greek Beta (stationary), Rotor II, Rotor IV, Rotor I
  // Beta wiring: LEYJVCNIXWPBQMDRTAKZGFUHOS (steppable = false)
  Rotor beta("LEYJVCNIXWPBQMDRTAKZGFUHOS", '\0', '\0', 0, false);
  CHECK_FALSE(beta.isSteppable());

  Rotor rotor2("AJDKSIRUXBLHWTMCQGZNPYFVOE", 'E');
  Rotor rotor4("ESOVPZJAYQUIRHXLNFTGKDCMWB", 'J');
  Rotor rotor1("EKMFLGDQVZNTOWYHXUSPAIBRCJ", 'Q');

  Reflector thinB("ENKQAUYWJICOPBLMDXZVFTHRGS");
  Plugboard plugboard;
  plugboard.addWire(charToIndex('A'), charToIndex('T'));
  plugboard.addWire(charToIndex('B'), charToIndex('L'));

  std::vector<Rotor> rotors{rotor1, rotor4, rotor2, beta};
  EnigmaMachine m4(plugboard, rotors, thinB);

  const int betaStartPos = beta.getPosition();
  const std::string secret = "UBOOTTORPEDOANGRIFF";
  const std::string cipher = m4.processString(secret);

  // Greek rotor (index 3) should have remained stationary throughout 19 keystrokes!
  CHECK(m4.getRotors()[3].getPosition() == betaStartPos);

  // Verify full decryption reversibility on a fresh M4
  std::vector<Rotor> resetRotors{rotor1, rotor4, rotor2, beta};
  EnigmaMachine m4Decrypt(plugboard, resetRotors, thinB);
  CHECK(m4Decrypt.processString(cipher) == secret);
}

TEST_CASE("Dual-notch turnover on Rotors VI, VII, VIII", "[enigma][notch]") {
  // Rotor VI turnover at both 'Z' and 'M'
  Rotor rotor6("JPGVOUMFYQBENHZRDKASXLICTW", 'Z', 'M');
  rotor6.setPosition(charToIndex('Z'));
  CHECK(rotor6.atNotch());
  rotor6.setPosition(charToIndex('M'));
  CHECK(rotor6.atNotch());
  rotor6.setPosition(charToIndex('A'));
  CHECK_FALSE(rotor6.atNotch());
  rotor6.setPosition(charToIndex('Q'));
  CHECK_FALSE(rotor6.atNotch());

  // Rotor VII turnover at 'Z' and 'M'
  Rotor rotor7("NZJHGRCXMYSWBOUFAIVLPEKQDT", 'Z', 'M');
  rotor7.setPosition(charToIndex('Z'));
  CHECK(rotor7.atNotch());
  rotor7.setPosition(charToIndex('M'));
  CHECK(rotor7.atNotch());

  // Rotor VIII turnover at 'Z' and 'M'
  Rotor rotor8("FKQHTLXOCBJSPDZRAMEWNIUYGV", 'Z', 'M');
  rotor8.setPosition(charToIndex('Z'));
  CHECK(rotor8.atNotch());
  rotor8.setPosition(charToIndex('M'));
  CHECK(rotor8.atNotch());
}

TEST_CASE("WWII key presets load and support round-trip encryption",
          "[enigma][presets]") {
  const auto presets = enigma::historicalPresets();
  REQUIRE(presets.size() == 5);

  for (std::size_t i = 0; i < presets.size(); ++i) {
    const auto &preset = presets[i];
    CHECK_FALSE(preset.name.empty());
    CHECK_FALSE(preset.date.empty());
    CHECK_FALSE(preset.description.empty());

    // Create machine from settings
    auto machine = enigma::makeMachine(preset.settings);
    const std::string message = "WETTERBERICHTDEUTSCHLAND";
    const std::string cipher = machine.processString(message);
    CHECK_FALSE(cipher.empty());
    CHECK(cipher != message);

    // Replay decipher
    auto decryptor = enigma::makeMachine(preset.settings);
    CHECK(decryptor.processString(cipher) == message);
  }

  // Session preset loading
  workbench::Session session;
  session.loadPreset(1); // U-552 Triton Shark (M4)
  CHECK(session.rotorCount() == 4);
  CHECK(session.typeLetter('A'));
  CHECK_FALSE(session.output().empty());
}

TEST_CASE("AudioEngine operates safely without throwing in headless environments",
          "[workbench][audio]") {
  using namespace workbench;

  AudioEngine audio;
  // In CI or headless test environment without ALSA card, init returns gracefully
  audio.init();

  // Playing sound effects should never throw or hang
  audio.play(SoundEffect::KeyClick);
  audio.play(SoundEffect::RotorStep);
  audio.play(SoundEffect::PlugSnap);

  // Mute control
  CHECK_FALSE(audio.isMuted());
  audio.setMuted(true);
  CHECK(audio.isMuted());
  audio.setMuted(false);
  CHECK_FALSE(audio.isMuted());

  // Shutdown is idempotent
  audio.shutdown();
}

TEST_CASE("DrawList batches bloom discs and cubic Bezier patch cords",
          "[workbench][draw]") {
  using namespace workbench;

  DrawList dl;

  // Add an optical incandescent lamp bloom disc
  dl.addBloomDisc({100.0F, 100.0F}, 12.0F, 36.0F,
                  Color{255, 170, 51, 160}, Color{255, 120, 20, 0}, 24);
  CHECK(dl.vertices().size() > 0);
  CHECK(dl.indices().size() > 0);
  const std::size_t bloomVertCount = dl.vertices().size();

  // Add a catenary draped cubic Bezier cord
  dl.addCubicBezier({50.0F, 50.0F}, {50.0F, 90.0F}, {150.0F, 90.0F},
                    {150.0F, 50.0F}, 3.5F, Color{185, 145, 80, 240}, 20);
  CHECK(dl.vertices().size() > bloomVertCount);
}

TEST_CASE("Layout generates a continuous machine deck, tape, and toolbar controls",
          "[workbench][layout]") {
  using namespace workbench;

  const auto layout = makeLayout(1320, 840, 4);

  // Lampboard & keyboard cards exist with positive area
  CHECK(layout.lampboard.width > 200.0F);
  CHECK(layout.lampboard.height > 100.0F);
  CHECK(layout.keyboard.width > 200.0F);
  CHECK(layout.keyboard.height > 100.0F);

  // 26 lamp centers and 26 keys positioned within bounds
  for (int i = 0; i < 26; ++i) {
    CHECK(checkCollisionPointRec(layout.lampCenters[i], layout.lampboard));
    CHECK(layout.keys[i].width > 20.0F);
    CHECK(layout.keys[i].height > 20.0F);
  }

  // Presets, Decipher, and Workbench utilities remain visible in the header.
  CHECK(layout.soundToggle.width > 50.0F);
  CHECK(layout.presetsButton.width > 50.0F);
  CHECK(layout.presetsButton.y < 80.0F);
  CHECK((layout.workbenchMenuButton.y < 80.0F));
  CHECK((layout.soundToggle == layout.utilityRow(0)));
  CHECK((layout.openPhoto == layout.utilityRow(1)));
  CHECK((layout.keyboardHelp == layout.utilityRow(2)));
  CHECK((layout.reset == layout.utilityRow(3)));

  const auto compact = makeLayout(minimumWidth, minimumHeight, maximumRotorCount);
  CHECK(right(compact.presetsButton) < decipherLauncher(compact.content).x);
  CHECK((right(decipherLauncher(compact.content)) < compact.workbenchMenuButton.x));
  CHECK(bottom(compact.rotorRows.back().bounds) < bottom(compact.rotors));
  CHECK(bottom(compact.clearPlugboard) < bottom(compact.plugboard));
  CHECK((bottom(compact.machine) < compact.message.y));
  CHECK((bottom(compact.message) < compact.signal.y));
  CHECK(bottom(compact.signal) <= bottom(compact.content));
  for (std::size_t i = 0; i < compact.keys.size(); ++i) {
    const auto &key = compact.keys[i];
    const auto lamp = compact.lampCenters[i];
    CHECK(key.y > compact.keyboard.y + 36);
    CHECK(bottom(key) < bottom(compact.keyboard));
    CHECK(lamp.y + compact.lampRadius < bottom(compact.lampboard));
    CHECK(center(key).x == lamp.x);
  }
}

#endif // ENIGMA_CORE_ONLY
