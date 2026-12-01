#include "bombe/DecipherPanel.hpp"

#include "Charactermap.hpp"
#include "bombe/DecipherInput.hpp"
#include "workbench/Controls.hpp"
#include "workbench/Input.hpp"
#include "workbench/Layout.hpp"
#include "workbench/Session.hpp"
#include "workbench/Typography.hpp"
#include "workbench/View.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <random>
#include <stdexcept>

namespace bombe {
namespace {

using namespace workbench;
using namespace workbench::theme;

struct PanelLayout {
  Rectangle body;
  Rectangle launcher;
  Rectangle form;
  Rectangle results;
  float cipherGrowth;
  float cribGrowth;
  float belowCrib() const { return cipherGrowth + cribGrowth; }
  Rectangle field(float y, float height) const {
    return {form.x + 16, y, form.width - 32, height};
  }
  Rectangle back() const { return {right(body) - 164, launcher.y, 164, launcher.height}; }
  Rectangle knownTab() const { return {body.x, 86, 143, 36}; }
  Rectangle searchTab() const { return {body.x + 151, 86, 143, 36}; }
  Rectangle useSettings() const { return {right(form) - 174, 148, 158, 28}; }
  Rectangle challenge() const { return {right(searchTab()) + 12, 86, 143, 36}; }
  Rectangle share() const { return {right(challenge()) + 12, 86, 143, 36}; }
  Rectangle import() const { return {right(share()) + 8, 86, 143, 36}; }
  Rectangle shareDialog() const {
    const float width = std::min(body.width - 32, 756.0F);
    constexpr float height = 420;
    return {center(body).x - width * 0.5F, (body.height - height) * 0.5F,
            width, height};
  }
  Rectangle shareCopy() const {
    const auto dialog = shareDialog();
    return {right(dialog) - 250, bottom(dialog) - 51, 144, 35};
  }
  Rectangle shareClose() const {
    return {right(shareCopy()) + 8, shareCopy().y, 82, shareCopy().height};
  }
  Rectangle ciphertext() const { return field(188, 109 + cipherGrowth); }
  Rectangle crib() const { return field(326 + cipherGrowth, 64 + cribGrowth); }
  Rectangle start() const { return field(326 + cipherGrowth, 34); }
  Rectangle rings(bool search) const {
    auto box = field(search ? 413 + belowCrib() : 391 + cipherGrowth, 34);
    if (search) {
      box.width *= 0.62F;
    }
    return box;
  }
  Rectangle offset() const {
    const auto ringBox = rings(true);
    return {right(ringBox) + 10, ringBox.y, right(form) - right(ringBox) - 26,
            ringBox.height};
  }
  Rectangle scope(int i) const {
    const auto row = field(454 + belowCrib(), 28);
    const float width = (row.width - 18) / 4;
    return {row.x + static_cast<float>(i) * (width + 6), row.y, width, row.height};
  }
  Rectangle boardMode(int i) const {
    const auto row = field(489 + belowCrib(), 31);
    const float width = (row.width - 16) / 3;
    return {row.x + static_cast<float>(i) * (width + 8), row.y, width,
            row.height};
  }
  Rectangle leads(bool search) const {
    return field(search ? 550 + belowCrib() : 459 + cipherGrowth, 34);
  }
  Rectangle run() const { return {form.x + 16, bottom(form) - 53, 122, 35}; }
  Rectangle pause() const { return {right(run()) + 8, run().y, 94, run().height}; }
  Rectangle step() const { return {right(pause()) + 8, run().y, 82, run().height}; }
  Rectangle cancel() const { return {right(step()) + 8, run().y, 90, run().height}; }
  Rectangle previous() const { return {results.x + 16, 312, 98, 30}; }
  Rectangle next() const { return {right(results) - 110, 312, 94, 30}; }
  Rectangle preview(bool search) const {
    const float y = search ? 467.0F : 225.0F;
    return {results.x + 16, y, results.width - 32, bottom(results) - y - 62};
  }
  Rectangle copy() const { return {results.x + 16, run().y, 146, 35}; }
  Rectangle loadKey() const { return {right(copy()) + 10, run().y, 118, 35}; }
  Rectangle copyKey() const { return {right(loadKey()) + 10, run().y, 104, 35}; }
};

PanelLayout panelLayout(int width, int height) {
  const float available = std::min(static_cast<float>(width) - 48, 1500.0F);
  const float left = (static_cast<float>(width) - available) / 2;
  const float formWidth = available * 0.46F;
  const float bodyHeight = static_cast<float>(height) - 182;
  const float extraHeight = static_cast<float>(std::max(0, height - minimumHeight));
  const Rectangle body{left, 0, available, static_cast<float>(height)};
  return {body, decipherLauncher(body),
          {left, 136, formWidth, bodyHeight},
          {left + formWidth + 16, 136, available - formWidth - 16, bodyHeight},
          std::min(62.0F, extraHeight * 0.40F), std::min(74.0F, extraHeight * 0.34F)};
}

constexpr std::array boardModes{PlugboardMode::Unknown, PlugboardMode::Partial,
                                PlugboardMode::Known};
constexpr std::array boardLabels{"Unknown", "Known leads", "Known board"};
constexpr std::array boardHelp{
    "Bombe infers plugboard pairs from the crib.",
    "Entered pairs stay fixed. Bombe tests other pairs.",
    "Only entered pairs are used. Leave empty for no leads."};
constexpr std::array rotorScopes{RotorScope::Fixed, RotorScope::FirstThree,
                                  RotorScope::FirstFive};
constexpr std::array rotorLabels{"I–III fixed", "I–III orders", "I–V orders"};
constexpr std::array reflectorLabels{"Refl. B", "Refl. C", "B or C"};

std::string formatPosition(const SearchRequest &request) {
  return request.cribOffset ? std::to_string(*request.cribOffset + 1) : "";
}

std::size_t boardIndex(PlugboardMode mode) {
  return static_cast<std::size_t>(std::ranges::find(boardModes, mode) -
                                  boardModes.begin());
}

std::array<std::string, 2> describeSearch(const SearchRequest &request) {
  const auto rotor = std::ranges::find(rotorScopes, request.rotors) - rotorScopes.begin();
  auto board = std::string(boardLabels[boardIndex(request.plugboard)]);
  auto leads = formatLeads(request.knownLeads);
  if (request.plugboard != PlugboardMode::Unknown) {
    if (leads.empty()) {
      leads = request.plugboard == PlugboardMode::Known ? "Unplugged" : "No pairs supplied";
    }
    board += "  ·  " + leads;
  }
  return {
      std::string(rotorLabels[rotor]) + "  ·  " +
          reflectorLabels[static_cast<std::size_t>(request.reflectors)] +
          "  ·  Rings " + formatRings(request.rings) + "  ·  Crib " +
          (request.cribOffset ? formatPosition(request) : "auto"),
      std::move(board)};
}

std::string_view searchOutcome(const SearchResult &result) {
  switch (result.status) {
  case SearchStatus::Complete:
    if (result.progress.viableAlignments == 0) {
      return "No viable positions. Check the crib and its position.";
    }
    if (result.progress.matches == 0) {
      return "No matches. Check the rings, reflector, rotor scope and plugboard.";
    }
    return "Search complete";
  case SearchStatus::Cancelled:
    return result.progress.matches == 0
               ? "Search cancelled. Run search to start again."
               : "Search cancelled. Matches found so far are available.";
  case SearchStatus::WorkLimit:
    return "Work limit reached. Narrow the rotor scope or pin the crib.";
  case SearchStatus::ResultLimit:
    return "Result limit reached. Try a longer crib or pin its position.";
  }
  return {};
}

struct TextLayout {
  Rectangle area;
  float size;
  float advance;
  float lineAdvance;
  std::size_t columns;
  std::size_t rows;
  bool grouped;

  std::size_t axis(std::size_t offset) const {
    return grouped ? offset / columns : offset;
  }

  std::size_t capacity() const { return grouped ? rows : columns; }

  std::size_t lastScroll(std::size_t length) const {
    const auto cells = axis(length) + 1;
    return cells > capacity() ? cells - capacity() : 0;
  }

  double reveal(double current, std::size_t offset) const {
    const auto target = axis(offset);
    const auto first = static_cast<std::size_t>(current);
    if (target < first) {
      return static_cast<double>(target);
    }
    if (target >= first + capacity()) {
      return static_cast<double>(target - capacity() + 1);
    }
    return current;
  }

  double scrollPosition(std::optional<double> scroll, std::size_t length,
                        std::size_t caret, std::optional<std::size_t> crib) const {
    const double initial = crib ? static_cast<double>(axis(*crib)) : reveal(0, caret);
    return std::clamp(scroll.value_or(initial), 0.0, static_cast<double>(lastScroll(length)));
  }

  Vector2 position(std::size_t offset, std::size_t first) const {
    const auto column = grouped ? offset % columns : offset - first;
    const auto cell = grouped ? column + column / 5 : column;
    const auto row = grouped ? axis(offset) - first : 0;
    return {area.x + static_cast<float>(cell) * advance,
            area.y + static_cast<float>(row) * lineAdvance};
  }

  std::size_t hit(Vector2 point, std::size_t length, std::size_t first) const {
    const auto maxCells = grouped ? columns + columns / 5 : columns;
    const auto cell = static_cast<std::size_t>(std::clamp(
        std::round((point.x - area.x) / advance), 0.0F, static_cast<float>(maxCells)));
    if (!grouped) {
      return std::min(first + cell, length);
    }
    const auto row = static_cast<std::size_t>(std::clamp(
        std::floor((point.y - area.y) / lineAdvance), 0.0F, static_cast<float>(rows - 1)));
    return std::min((first + row) * columns + cell - cell / 6, length);
  }
};

TextLayout textLayout(const FontAtlas &mono, Rectangle bounds, bool grouped) {
  const float size = grouped ? 15.0F : type::body;
  const float advance = std::max(mono.measure("M", size).x, 1.0F);
  const float lineAdvance = std::max(mono.lineAdvance(size), size);
  auto area = insetBy(bounds, 10);
  if (grouped) {
    area.width -= 4;
    const auto groups = static_cast<std::size_t>(
        std::max(1.0F, (area.width + advance) / (6 * advance)));
    const auto rows = 1 + static_cast<std::size_t>(
        std::max(0.0F, (area.height - size) / lineAdvance));
    return {area, size, advance, lineAdvance, groups * 5, rows, true};
  }
  area.y = mono.centeredLineTop(center(bounds).y, size);
  const auto columns = static_cast<std::size_t>(std::max(1.0F, area.width / advance));
  return {area, size, advance, lineAdvance, columns, 1, false};
}

void drawTextBox(DrawList &draw, const FontAtlas &mono, Rectangle bounds,
                 const TextLayout &view, std::string_view text, std::size_t first,
                 std::optional<std::size_t> caret, std::size_t anchor,
                 std::optional<std::size_t> crib, std::size_t cribLength, Color textInk) {
  const auto start = view.grouped ? first * view.columns : first;
  const auto end = start + view.columns * view.rows;
  const auto cursor = caret.value_or(anchor);
  const auto [selectionStart, selectionEnd] = std::minmax(cursor, anchor);
  draw.setScissor(insetBy(bounds, 2));
  for (auto i = std::max(start, selectionStart); i < std::min(end, selectionEnd); ++i) {
    const auto point = view.position(i, first);
    draw.addRectangle({point.x, point.y, view.advance, view.lineAdvance},
                      selectionFill);
  }
  for (std::size_t i = start; i < std::min(end, text.size()); ++i) {
    const auto point = view.position(i, first);
    const bool inCrib = crib && i >= *crib && i - *crib < cribLength;
    if (inCrib && (i < selectionStart || i >= selectionEnd)) {
      draw.addRectangle({point.x, point.y, view.advance, view.lineAdvance}, cribFill);
    }
    draw.addText(mono, text.substr(i, 1), point, view.size, inCrib ? amberInk : textInk);
  }
  if (caret && *caret >= start && *caret < end) {
    const auto point = view.position(*caret, first);
    draw.addRectangle({point.x - 1, point.y + 1, 1.5F, view.lineAdvance - 2}, theme::focus);
  }
  draw.resetScissor();
  const auto last = view.lastScroll(text.size());
  if (view.grouped && last > 0) {
    const float track = bounds.height - 12;
    const float fraction = static_cast<float>(view.rows) /
                           static_cast<float>(last + view.rows);
    const float thumb = std::max(10.0F, track * fraction);
    const float y = bounds.y + 6 + (track - thumb) * static_cast<float>(first) /
                                       static_cast<float>(last);
    draw.addRectangle({right(bounds) - 6, bounds.y + 6, 2, track}, sheetRule);
    draw.addRectangle({right(bounds) - 6, y, 2, thumb}, secondaryInk);
  }
}

void drawChallengePreview(DrawList &draw, const Assets &assets,
                          const PanelLayout &layout, ControlPointer pointer,
                          std::string_view payload, std::string_view status, StatusTone tone) {
  const auto dialog = layout.shareDialog();
  draw.addRectangle({0, 0, right(layout.body) + layout.body.x, layout.body.height},
                    scrim);
  drawPopupFrame(draw, dialog, 0.06F);
  const float x = dialog.x + 20;
  draw.addText(assets.uiEmphasis, "Share challenge", {x, dialog.y + 18}, type::section, ink);
  draw.addText(assets.ui, "The ciphertext, crib, rings and selected hints are shared.",
               {x, dialog.y + 49}, type::control, secondaryInk);
  const Rectangle box{x, dialog.y + 77, dialog.width - 40, dialog.height - 144};
  draw.addBox(box, field, sheetRule, 0.07F);
  const auto &mono = assets.mono;
  const float advance = mono.measure("W", type::caption).x;
  if (advance > 0) {
    const auto columns = std::max(std::size_t{1},
        static_cast<std::size_t>((box.width - 24) / advance));
    const auto lineAdvance = mono.lineAdvance(type::caption);
    float y = box.y + 12;
    while (!payload.empty()) {
      const auto newline = payload.find('\n');
      const auto count = std::min(newline, columns);
      const auto line = payload.substr(0, count);
      draw.addText(mono, line, {box.x + 12, y}, type::caption, ink);
      payload.remove_prefix(line.size() + (count == newline ? 1 : 0));
      y += lineAdvance;
    }
  }
  const auto copy = layout.shareCopy();
  drawWrappedText(draw, assets.ui, {x, copy.y, copy.x - x - 10, copy.height},
                  status, type::control, statusInk(tone));
  drawLightAction(draw, assets.uiEmphasis, copy, "Copy challenge", pointer, LightAction::Primary);
  drawLightAction(draw, assets.ui, layout.shareClose(), "Close", pointer, LightAction::Outline);
}

} // namespace

void DecipherPanel::copySettings(enigma::MachineSettings settings) {
  clearPreview();
  if (!searchMode_) {
    setText(Start, formatStarts(settings));
    setText(Rings, formatRings(settings));
    setText(Leads, formatLeads(settings.plugPairs));
    knownRotors_ = settings.rotorTypes;
    knownReflector_ = settings.reflectorIndex;
    showStatus("Workbench key copied", StatusTone::Success);
  } else {
    settings.rotorCount = rotorCount;
    setText(SearchRings, formatRings(settings));
    setText(SearchLeads, formatLeads(settings.plugPairs));
    boardMode_ = PlugboardMode::Known;
    showStatus("First three rings and plugboard copied", StatusTone::Success);
  }
}

void DecipherPanel::loadChallenge() {
  constexpr std::string_view message =
      "MEETATTHEWEATHERSTATIONATDAWNBRINGEXTRASUPPLIESFORTHETEAM"
      "THENWAITFORTHERADIOOPERATORINTHELOOKOUTTOWER";
  auto key = parseSettings("AAA", "03 02 05", "AZ BY CR");
  std::mt19937 random(std::random_device{}());
  std::shuffle(key.rotorTypes.begin(), key.rotorTypes.begin() + rotorCount,
               random);
  std::uniform_int_distribution<int> window(0, 25);
  for (std::size_t i = 0; i < rotorCount; ++i) {
    key.starts[i] = window(random);
  }
  key.reflectorIndex = std::uniform_int_distribution<int>(1, 2)(random);

  auto request = parseSearch(
      enigma::makeMachine(key).processString(std::string(message)),
      std::string(message.substr(0, 53)), formatRings(key), "1",
      PlugboardMode::Known, formatLeads(key.plugPairs));
  request.rotors = RotorScope::FirstThree;
  request.reflectors = ReflectorScope::Both;
  loadSearch(std::move(request));
  showStatus("Challenge ready. Run or step to find its key.");
}

void DecipherPanel::createChallenge(const Session &session) {
  auto key = session.settings();
  auto models = std::span(key.rotorTypes).first<rotorCount>();
  auto sorted = std::array{models[0], models[1], models[2]};
  std::ranges::sort(sorted);
  if (key.rotorCount != rotorCount || key.reflectorIndex < 1 || key.reflectorIndex > 2 ||
      sorted.front() < 0 || sorted.back() >= 5 ||
      std::ranges::adjacent_find(sorted) != sorted.end()) {
    throw std::invalid_argument("Use three distinct rotors I–V and reflector B or C");
  }

  auto request = parseSearch(session.output(), "", formatRings(key), "",
                             PlugboardMode::Unknown, "");
  request.rotors = RotorScope::FirstFive;
  request.reflectors = ReflectorScope::Both;
  loadSearch(std::move(request));
  challengeSource_.emplace(ChallengeSource{session.input(), std::move(key)});
  showStatus("Choose a crib and hints, then select Preview share.");
}

void DecipherPanel::loadSearch(SearchRequest request) {
  auto rings = formatRings(request.rings);
  auto pairs = formatLeads(request.knownLeads);
  auto position = formatPosition(request);
  clearPreview(true);
  challengeSource_.reset();
  setText(Ciphertext, std::move(request.ciphertext));
  setText(Crib, std::move(request.crib));
  setText(SearchRings, std::move(rings));
  setText(SearchLeads, std::move(pairs));
  setText(Offset, std::move(position));
  rotorScope_ = request.rotors;
  reflectorScope_ = request.reflectors;
  boardMode_ = request.plugboard;
  focus(Crib);
}

SearchRequest DecipherPanel::searchInputs() const {
  auto request = parseSearch(
      fields_[Ciphertext], fields_[Crib], fields_[SearchRings], fields_[Offset],
      boardMode_, boardMode_ == PlugboardMode::Unknown ? "" : fields_[SearchLeads]);
  request.rotors = rotorScope_;
  request.reflectors = reflectorScope_;
  return request;
}

void DecipherPanel::previewChallenge() {
  const auto request = searchInputs();
  auto payload = encodeChallenge(request);
  if (challengeSource_) {
    const auto &[plaintext, key] = *challengeSource_;
    const auto offset = request.cribOffset;
    if ((offset && !std::string_view(plaintext).substr(*offset).starts_with(request.crib)) ||
        (!offset && plaintext.find(request.crib) == std::string::npos)) {
      throw std::invalid_argument("The crib must match your plaintext at that position");
    }
    if (!std::ranges::equal(request.rings, std::span(key.rings).first<rotorCount>())) {
      throw std::invalid_argument("The challenge rings must match your message key");
    }
    constexpr std::array fixed{0, 1, 2};
    const auto models = std::span(key.rotorTypes).first<rotorCount>();
    if ((request.rotors == RotorScope::Fixed && !std::ranges::equal(models, fixed)) ||
        (request.rotors == RotorScope::FirstThree && std::ranges::max(models) >= 3)) {
      throw std::invalid_argument("Choose a rotor scope that includes your message key");
    }
    if (request.reflectors != ReflectorScope::Both &&
        request.reflectors != (key.reflectorIndex == 1 ? ReflectorScope::B : ReflectorScope::C)) {
      throw std::invalid_argument("Choose a reflector scope that includes your message key");
    }
    if (!std::ranges::all_of(request.knownLeads, [&](enigma::PlugPair lead) {
          return containsLead(key.plugPairs, lead);
        }) || (request.plugboard == PlugboardMode::Known &&
               request.knownLeads.size() != key.plugPairs.size())) {
      throw std::invalid_argument("Match the message pairs, or use Known leads to share a subset");
    }
  }
  sharePreview_ = std::move(payload);
  shareStatus_.clear();
  focusedButton_ = PreviewShare;
  focusedShare_ = ShareCopy;
}

void DecipherPanel::clearPreview(bool both) {
  actionStatus_.clear();
  textStates_[Plaintext] = {};
  if (!searchMode_ || both) {
    knownPlaintext_.clear();
  }
  if (searchMode_ || both) {
    candidates_.clear();
    progress_ = {};
    selected_ = 0;
    submittedSetup_ = {};
    submittedLeads_.clear();
    searchStatus_.clear();
  }
}

void DecipherPanel::showStatus(std::string_view text, StatusTone tone) {
  actionStatus_ = text;
  actionTone_ = tone;
}

void DecipherPanel::clearForEdit() {
  const bool editingCiphertext = focus_ == Ciphertext;
  clearPreview(editingCiphertext);
  if (editingCiphertext) {
    challengeSource_.reset();
  }
}

void DecipherPanel::focus(Field field) {
  if (focus_ != field) {
    auto &previous = textStates_[focus_];
    previous.anchor = previous.caret;
    focus_ = field;
  }
  selecting_ = false;
}

void DecipherPanel::setText(Field field, std::string value) {
  const auto length = value.size();
  fields_[field] = std::move(value);
  textStates_[field] = {.caret = length, .anchor = length, .scroll = {}};
}

void DecipherPanel::replaceSelection(std::string_view replacement) {
  auto &state = textStates_[focus_];
  const auto [first, last] = std::minmax(state.caret, state.anchor);
  auto &value = fields_[focus_];
  const auto cursor = first + replacement.size();
  if (std::string_view(value).substr(first, last - first) != replacement) {
    value.replace(first, last - first, replacement);
    clearForEdit();
  }
  state.caret = cursor;
  state.anchor = cursor;
}

std::size_t DecipherPanel::edit(std::string_view text) {
  const bool message = focus_ == Ciphertext || focus_ == Crib;
  const bool letters = message || focus_ == Start;
  const bool leads = focus_ == Leads || focus_ == SearchLeads;
  const auto limit = message           ? enigma::messageLimit
                     : focus_ == Start ? enigma::maximumRotorCount
                                       : 48;
  const auto &state = textStates_[focus_];
  const auto [first, last] = std::minmax(state.caret, state.anchor);
  const auto available = limit - (fields_[focus_].size() - (last - first));
  std::string replacement;
  bool full = false;
  for (const char character : text) {
    const char letter = enigma::normalizeLetter(character);
    const bool separator = character == ' ' || character == ',';
    const bool digit = character >= '0' && character <= '9';
    char accepted = 0;
    if (letters) {
      accepted = letter;
    } else if (leads) {
      accepted = separator ? character : letter;
    } else if (digit || (focus_ != Offset && separator)) {
      accepted = character;
    }
    if (accepted != 0) {
      if (replacement.size() == available) {
        full = true;
        break;
      }
      replacement.push_back(accepted);
    }
  }
  if (!replacement.empty()) {
    replaceSelection(replacement);
  }
  if (full) {
    showStatus(message ? "The message accepts up to 240 letters" : "This field is full",
               StatusTone::Error);
  }
  return replacement.size();
}

void DecipherPanel::run(bool step) {
  if (running_) {
    return;
  }
  clearPreview();
  try {
    if (!searchMode_) {
      auto settings =
          parseSettings(fields_[Start], fields_[Rings], fields_[Leads]);
      settings.rotorTypes = knownRotors_;
      settings.reflectorIndex = knownReflector_;
      knownPlaintext_ = decipher(fields_[Ciphertext], settings);
      showStatus("Plaintext ready", StatusTone::Success);
      return;
    }

    auto request = searchInputs();
    submittedSetup_ = describeSearch(request);
    submittedLeads_ = request.knownLeads;
    cribLength_ = fields_[Crib].size();
    pausedAtCheckpoint_ = false;
    {
      std::scoped_lock lock(mailboxMutex_);
      paused_ = step;
      stepRequested_ = step;
      waiting_ = false;
    }
    searchStatus_ = step ? "Stepping to the next checkpoint" : "Preparing search";
    worker_ = std::jthread([this, request = std::move(request)](
                               const std::stop_token &stop) {
      try {
        auto result = search(
            request, {.work = expandedSearchWork}, stop,
            [this, &stop](const SearchProgress &progress) {
              std::unique_lock lock(mailboxMutex_);
              pendingProgress_ = progress;
              if (progress.phase != SearchPhase::Finished) {
                waiting_ = paused_ && !stepRequested_;
                searchGate_.wait(lock, stop, [this] {
                  return !paused_ || stepRequested_;
                });
                waiting_ = false;
                stepRequested_ = false;
              }
            },
            [this](const Candidate &candidate) {
              std::scoped_lock lock(mailboxMutex_);
              pendingCandidates_.push_back(candidate);
            });
        std::scoped_lock lock(mailboxMutex_);
        pendingResult_ = std::move(result);
      } catch (const std::exception &error) {
        std::scoped_lock lock(mailboxMutex_);
        pendingError_ = error.what();
      }
    });
    running_ = true;
    if (focusedButton_ >= 0 && focusedButton_ != Back) {
      focusedButton_ = Pause;
    }
  } catch (const std::exception &error) {
    if (searchMode_) {
      searchStatus_.clear();
    }
    showStatus(error.what(), StatusTone::Error);
  }
}

void DecipherPanel::togglePause() {
  std::scoped_lock lock(mailboxMutex_);
  paused_ = !paused_;
  pausedAtCheckpoint_ = false;
  stepRequested_ = false;
  searchStatus_ = paused_ ? "Pausing at the next checkpoint" : "Resuming search";
  searchGate_.notify_all();
}

void DecipherPanel::stepSearch() {
  if (!running_) {
    run(true);
    return;
  }
  std::scoped_lock lock(mailboxMutex_);
  if (paused_ && waiting_) {
    pausedAtCheckpoint_ = false;
    stepRequested_ = true;
    searchStatus_ = "Stepping to the next checkpoint";
    searchGate_.notify_all();
  }
}

bool DecipherPanel::update() {
  if (!running_) {
    return false;
  }
  std::scoped_lock lock(mailboxMutex_);
  bool changed = false;
  if (pendingProgress_) {
    progress_ = *pendingProgress_;
    pendingProgress_.reset();
    if (!worker_.get_stop_token().stop_requested()) {
      if (waiting_ && !stepRequested_) {
        pausedAtCheckpoint_ = true;
        searchStatus_ = "Paused at checkpoint";
      } else if (!paused_) {
        searchStatus_ = progress_.phase == SearchPhase::Preparing
                      ? "Preparing scramblers"
                      : "Checking settings against crib";
      }
    }
    changed = true;
  }
  if (!pendingCandidates_.empty()) {
    const bool firstMatch = candidates_.empty();
    candidates_.insert(candidates_.end(),
                       std::make_move_iterator(pendingCandidates_.begin()),
                       std::make_move_iterator(pendingCandidates_.end()));
    pendingCandidates_.clear();
    if (firstMatch) {
      selectMatch(0);
    }
    changed = true;
  }
  if (pendingResult_) {
    auto result = std::move(*pendingResult_);
    pendingResult_.reset();
    progress_ = result.progress;
    candidates_ = std::move(result.candidates);
    running_ = false;
    pausedAtCheckpoint_ = false;
    searchStatus_ = searchOutcome(result);
    changed = true;
  } else if (!pendingError_.empty()) {
    running_ = false;
    pausedAtCheckpoint_ = false;
    searchStatus_ = std::exchange(pendingError_, {});
    changed = true;
  }
  if (!running_ && (focusedButton_ == Pause || focusedButton_ == Cancel)) {
    focusedButton_ = Run;
  }
  return changed && open_;
}

const Candidate *DecipherPanel::selectedMatch() const {
  return searchMode_ && !candidates_.empty() ? &candidates_[selected_] : nullptr;
}

void DecipherPanel::selectMatch(std::size_t index) {
  selected_ = index;
  textStates_[Ciphertext].scroll.reset();
  textStates_[Plaintext] = {};
}

std::string_view DecipherPanel::text(Field field) const {
  if (field != Plaintext) {
    return fields_[field];
  }
  const auto *match = selectedMatch();
  return match ? std::string_view(match->plaintext)
               : searchMode_ ? std::string_view{} : knownPlaintext_;
}

std::optional<std::size_t> DecipherPanel::cribHighlight(Field field) const {
  if (const auto *match = selectedMatch(); match && (field == Ciphertext || field == Plaintext)) {
    return match->cribOffset;
  }
  return {};
}

FocusTargets DecipherPanel::focusTargets(int width, int height) const {
  const auto layout = panelLayout(width, height);
  enum Group { Tabs = 1, Scopes, Board, SearchActions, Matches, Output, ShareDialog };
  if (!sharePreview_.empty()) {
    return {{ShareCopy, layout.shareCopy(), ShareDialog},
            {ShareClose, layout.shareClose(), ShareDialog}};
  }
  FocusTargets targets{{Back, layout.back()}};
  if (!running_) {
    targets.push_back({KnownTab, layout.knownTab(), Tabs});
    targets.push_back({SearchTab, layout.searchTab(), Tabs});
    if (searchMode_) {
      targets.push_back({TryChallenge, layout.challenge()});
      targets.push_back({PreviewShare, layout.share()});
      targets.push_back({ImportChallenge, layout.import()});
    }
    targets.push_back({UseSettings, layout.useSettings()});
    targets.push_back({Ciphertext, layout.ciphertext()});
    if (searchMode_) {
      targets.push_back({Crib, layout.crib()});
      targets.push_back({SearchRings, layout.rings(true)});
      targets.push_back({Offset, layout.offset()});
      for (int i = 0; i < 4; ++i) {
        targets.push_back({RotorFixed + i, layout.scope(i), Scopes});
      }
      for (int i = 0; i < 3; ++i) {
        targets.push_back({BoardUnknown + i, layout.boardMode(i), Board});
      }
      if (boardMode_ != PlugboardMode::Unknown) {
        targets.push_back({SearchLeads, layout.leads(true)});
      }
    } else {
      targets.push_back({Start, layout.start()});
      targets.push_back({Rings, layout.rings(false)});
      targets.push_back({Leads, layout.leads(false)});
    }
    targets.push_back({Run, layout.run(), SearchActions});
  }
  if (searchMode_) {
    if (running_) {
      targets.push_back({Pause, layout.pause(), SearchActions});
    }
    if (!running_ || isPaused()) {
      targets.push_back({Step, layout.step(), SearchActions});
    }
    if (running_) {
      targets.push_back({Cancel, layout.cancel(), SearchActions});
    }
    if (selected_ > 0) {
      targets.push_back({PreviousMatch, layout.previous(), Matches});
    }
    if (selected_ + 1 < candidates_.size()) {
      targets.push_back({NextMatch, layout.next(), Matches});
    }
  }
  if (!text(Plaintext).empty()) {
    targets.push_back({Plaintext, layout.preview(searchMode_)});
    targets.push_back({CopyPlaintext, layout.copy(), Output});
  }
  if (selectedMatch()) {
    targets.push_back({LoadKey, layout.loadKey(), Output});
    targets.push_back({CopyKey, layout.copyKey(), Output});
  }
  return targets;
}

std::optional<bool> DecipherPanel::handle(const InputEvent &input,
                                          const PlatformContext &platform,
                                          Session &session, const FontAtlas &mono,
                                          int width, int height) {
  const auto layout = panelLayout(width, height);
  auto event = input;
  const bool sharing = !sharePreview_.empty();
  if (open_ && input.type == EventType::Key && input.action != GLFW_RELEASE) {
    const auto direction = arrowDirection(input.key);
    const bool tab = input.key == GLFW_KEY_TAB;
    const bool button = sharing || focusedButton_ >= 0;
    const bool activate = input.key == GLFW_KEY_ENTER || input.key == GLFW_KEY_KP_ENTER ||
                          input.key == GLFW_KEY_SPACE;
    if (tab || (button && (activate || direction != Vector2{}))) {
      const auto targets = focusTargets(width, height);
      const int current = sharing ? focusedShare_ : button ? focusedButton_ : static_cast<int>(focus_);
      if (activate && !tab) {
        if (input.action != GLFW_PRESS) {
          return false;
        }
        const auto *target = findFocus(targets, current);
        if (!target) {
          return false;
        }
        event = {.type = EventType::Activate, .cursor = center(target->bounds)};
      } else {
        const bool backwards = (static_cast<unsigned>(input.mods) & GLFW_MOD_SHIFT) != 0;
        const auto *target = tab ? tabFocus(targets, current, backwards)
                                 : arrowFocus(targets, current, direction);
        if (target) {
          if (sharing) {
            focusedShare_ = target->id;
          } else if (target->id < FieldCount) {
            focusedButton_ = -1;
            const auto field = static_cast<Field>(target->id);
            focus(field);
            textStates_[field].scroll.reset();
          } else {
            focusedButton_ = target->id;
            selecting_ = false;
          }
        }
        return true;
      }
    }
  }
  const bool mouseLeft = event.type == EventType::MouseButton &&
                         event.button == GLFW_MOUSE_BUTTON_LEFT;
  const bool click = event.type == EventType::Activate || (mouseLeft && event.action == GLFW_PRESS);
  if (mouseLeft && click && !sharing) {
    focusedButton_ = -1;
  }
  const auto hit = [&](Rectangle bounds) {
    return checkCollisionPointRec(event.cursor, bounds);
  };
  if (!open_) {
    if (click && hit(layout.launcher)) {
      open_ = true;
      focusedButton_ = -1;
      if (event.type == EventType::Activate) {
        focus(Ciphertext);
      }
      return true;
    }
    if (click && session.input().size() >= 2 &&
        hit(makeLayout(width, height, session.rotorCount()).createChallenge)) {
      open_ = true;
      focusedButton_ = -1;
      if (running_) {
        worker_.request_stop();
        worker_.join();
        update();
      }
      searchMode_ = true;
      try {
        createChallenge(session);
      } catch (const std::exception &error) {
        showStatus(error.what(), StatusTone::Error);
      }
      return true;
    }
    return std::nullopt;
  }
  if (event.type == EventType::WindowClose) {
    return std::nullopt;
  }

  const bool key = event.type == EventType::Key && event.action != GLFW_RELEASE;
  const bool press = key && event.action == GLFW_PRESS;
  const bool control = (static_cast<unsigned>(event.mods) &
                        static_cast<unsigned>(GLFW_MOD_CONTROL)) != 0;
  const bool shift = (static_cast<unsigned>(event.mods) &
                      static_cast<unsigned>(GLFW_MOD_SHIFT)) != 0;
  if (sharing) {
    if (event.type == EventType::WindowResize) {
      return std::nullopt;
    }
    if ((click && hit(layout.shareClose())) || (press && event.key == GLFW_KEY_ESCAPE)) {
      sharePreview_.clear();
      return true;
    }
    if ((click && hit(layout.shareCopy())) || (press && control && event.key == GLFW_KEY_C)) {
      const bool copied = platform.setClipboard && platform.setClipboard(sharePreview_);
      shareStatus_ = copied ? "Challenge copied" : "Could not copy the challenge. Try again.";
      shareTone_ = copied ? StatusTone::Success : StatusTone::Error;
      return true;
    }
    return event.type == EventType::CursorPos;
  }
  if ((click && hit(layout.back())) ||
      (press && event.key == GLFW_KEY_ESCAPE)) {
    worker_.request_stop();
    pausedAtCheckpoint_ = false;
    selecting_ = false;
    open_ = false;
    return true;
  }

  const std::array bounds{layout.ciphertext(), layout.crib(), layout.start(),
                          layout.rings(false), layout.rings(true), layout.offset(),
                          layout.leads(false), layout.leads(true), layout.preview(searchMode_)};
  const auto viewFor = [&](Field field) {
    return textLayout(mono, bounds[field], field == Ciphertext || field == Crib || field == Plaintext);
  };
  const auto currentScroll = [&](Field field, const TextLayout &view) {
    const auto &state = textStates_[field];
    return view.scrollPosition(state.scroll, text(field).size(), state.caret,
                               cribHighlight(field));
  };
  const auto revealCaret = [&] {
    const auto view = viewFor(focus_);
    auto &state = textStates_[focus_];
    state.scroll = view.reveal(currentScroll(focus_, view), state.caret);
  };
  const auto hitOffset = [&](Field field) {
    const auto view = viewFor(field);
    const auto first = static_cast<std::size_t>(currentScroll(field, view));
    return view.hit(event.cursor, text(field).size(), first);
  };
  const auto scrollBy = [&](Field field, double amount) {
    const auto view = viewFor(field);
    textStates_[field].scroll = std::clamp(currentScroll(field, view) + amount, 0.0,
        static_cast<double>(view.lastScroll(text(field).size())));
  };
  const auto startSelection = [&](Field field) {
    const auto offset = hitOffset(field);
    const bool extend = shift && focus_ == field;
    focus(field);
    auto &state = textStates_[field];
    state.caret = offset;
    if (!extend) {
      state.anchor = offset;
    }
    revealCaret();
    selecting_ = true;
  };

  if (event.type == EventType::WindowResize) {
    if (!running_ && (textStates_[focus_].scroll || !cribHighlight(focus_))) {
      revealCaret();
    }
    return std::nullopt;
  }
  if (event.type == EventType::Scroll) {
    if (std::isfinite(event.scrollY)) {
      for (const auto field : {Ciphertext, Crib, Plaintext}) {
        if ((field != Crib || searchMode_) && hit(bounds[field])) {
          scrollBy(field, -event.scrollY);
          return true;
        }
      }
    }
    return false;
  }
  if (mouseLeft) {
    selecting_ = false;
  }
  if (selecting_ && event.type == EventType::CursorPos) {
    const auto view = viewFor(focus_);
    if (view.grouped && event.cursor.y < bounds[focus_].y) {
      scrollBy(focus_, -1);
    } else if (view.grouped && event.cursor.y > bottom(bounds[focus_])) {
      scrollBy(focus_, 1);
    }
    textStates_[focus_].caret = hitOffset(focus_);
    revealCaret();
    return true;
  }
  if (click && hit(bounds[Plaintext]) && !text(Plaintext).empty()) {
    startSelection(Plaintext);
    return true;
  }

  auto &state = textStates_[focus_];
  const auto length = text(focus_).size();
  const bool textFocused = focusedButton_ < 0;
  const bool editable = textFocused && !running_ && focus_ != Plaintext;
  const bool copyAll = click && hit(layout.copy());
  const bool cut = press && control && event.key == GLFW_KEY_X;
  if (copyAll || cut || (press && control && event.key == GLFW_KEY_C)) {
    const auto [first, last] = std::minmax(state.anchor, state.caret);
    const bool copySelection = !copyAll && first != last &&
                               (editable || (textFocused && focus_ == Plaintext));
    if (cut && (!editable || !copySelection)) {
      return false;
    }
    const auto toCopy = copySelection ? text(focus_).substr(first, last - first) : text(Plaintext);
    if (!toCopy.empty()) {
      const bool copied = platform.setClipboard && platform.setClipboard(toCopy);
      if (cut && copied) {
        replaceSelection({});
        revealCaret();
        showStatus("Selection cut", StatusTone::Success);
      } else if (copySelection) {
        showStatus(copied ? "Selection copied" : "Could not copy selection",
                   copied ? StatusTone::Success : StatusTone::Error);
      } else {
        showStatus(copied ? "Plaintext copied" : "Could not copy plaintext",
                   copied ? StatusTone::Success : StatusTone::Error);
      }
    } else if (!copyAll) {
      showStatus("No plaintext to copy", StatusTone::Error);
    }
    return true;
  }

  if (searchMode_) {
    if (running_ && click && hit(layout.cancel())) {
      worker_.request_stop();
      pausedAtCheckpoint_ = false;
      searchStatus_ = "Cancelling search";
      return true;
    }
    if (running_ && ((click && hit(layout.pause())) ||
                     (press && event.key == GLFW_KEY_F6))) {
      togglePause();
      return true;
    }
    if ((click && hit(layout.step())) || (press && event.key == GLFW_KEY_F7)) {
      stepSearch();
      return true;
    }
    const auto *match = selectedMatch();
    if (click && match && hit(layout.copyKey())) {
      std::string keyText;
      for (const auto &line : describeKey(*match, submittedLeads_)) {
        if (!keyText.empty()) {
          keyText += '\n';
        }
        keyText += line;
      }
      const bool copied = platform.setClipboard && platform.setClipboard(keyText);
      showStatus(copied ? "Recovered key copied" : "Could not copy the recovered key",
                 copied ? StatusTone::Success : StatusTone::Error);
      return true;
    }
    if (click && match && hit(layout.loadKey())) {
      try {
        session.applySettings(match->settings);
        showStatus("Match " + std::to_string(selected_ + 1) + " loaded in Workbench",
                   StatusTone::Success);
      } catch (const std::exception &error) {
        showStatus(error.what(), StatusTone::Error);
      }
      return true;
    }
    if (click && hit(layout.previous()) && selected_ > 0) {
      selectMatch(selected_ - 1);
      actionStatus_.clear();
      if (focusedButton_ == PreviousMatch && selected_ == 0) {
        focusedButton_ = NextMatch;
      }
      return true;
    }
    if (click && hit(layout.next()) && selected_ + 1 < candidates_.size()) {
      selectMatch(selected_ + 1);
      actionStatus_.clear();
      if (focusedButton_ == NextMatch && selected_ + 1 == candidates_.size()) {
        focusedButton_ = PreviousMatch;
      }
      return true;
    }
  }
  if (key && (editable || (textFocused && focus_ == Plaintext))) {
    const auto view = viewFor(focus_);
    if (view.grouped && (event.key == GLFW_KEY_PAGE_UP || event.key == GLFW_KEY_PAGE_DOWN)) {
      const auto page = static_cast<double>(std::max(std::size_t{1}, view.rows - 1));
      scrollBy(focus_, event.key == GLFW_KEY_PAGE_UP ? -page : page);
      return true;
    }
    const auto [first, last] = std::minmax(state.anchor, state.caret);
    auto target = state.caret;
    bool navigation = true;
    switch (event.key) {
    case GLFW_KEY_LEFT:
      target = !shift && first != last ? first : target - (target > 0 ? 1 : 0);
      break;
    case GLFW_KEY_RIGHT:
      target = !shift && first != last ? last : std::min(target + 1, length);
      break;
    case GLFW_KEY_UP:
      target = view.grouped && target >= view.columns ? target - view.columns : 0;
      break;
    case GLFW_KEY_DOWN:
      target = view.grouped ? std::min(target + view.columns, length) : length;
      break;
    case GLFW_KEY_HOME:
      target = 0;
      break;
    case GLFW_KEY_END:
      target = length;
      break;
    default:
      navigation = false;
      if (press && control && event.key == GLFW_KEY_A) {
        state.anchor = 0;
        state.caret = length;
        revealCaret();
        return true;
      }
      if (editable && press && control && event.key == GLFW_KEY_V) {
        if (!platform.getClipboard) {
          showStatus("Clipboard is unavailable", StatusTone::Error);
          return true;
        }
        actionStatus_.clear();
        const auto count = edit(platform.getClipboard());
        if (actionStatus_.empty()) {
          if (count > 0) {
            showStatus("Pasted " + std::to_string(count) + (count == 1 ? " character" : " characters"),
                       StatusTone::Success);
          } else {
            showStatus("No valid characters to paste", StatusTone::Error);
          }
        }
        revealCaret();
        return true;
      }
      if (editable && (event.key == GLFW_KEY_BACKSPACE || event.key == GLFW_KEY_DELETE)) {
        if (first == last) {
          state.anchor = event.key == GLFW_KEY_BACKSPACE
                             ? target - (target > 0 ? 1 : 0) : std::min(target + 1, length);
        }
        replaceSelection({});
        revealCaret();
        return true;
      }
      break;
    }
    if (navigation) {
      state.caret = target;
      if (!shift) {
        state.anchor = target;
      }
      revealCaret();
      return true;
    }
  }
  if (running_) {
    return event.type == EventType::CursorPos;
  }
  if (editable && event.type == EventType::Char && !control && event.codepoint < 128) {
    const char character = static_cast<char>(event.codepoint);
    edit(std::string_view(&character, 1));
    revealCaret();
    return true;
  }
  if ((click && hit(layout.run())) ||
      (press && textFocused && (event.key == GLFW_KEY_ENTER || event.key == GLFW_KEY_KP_ENTER))) {
    run();
    return true;
  }
  if (!click) {
    return event.type == EventType::CursorPos;
  }

  if (hit(layout.knownTab()) || hit(layout.searchTab())) {
    searchMode_ = hit(layout.searchTab());
    focus(Ciphertext);
    textStates_[Plaintext] = {};
    actionStatus_.clear();
  } else if (searchMode_ && hit(layout.challenge())) {
    try {
      loadChallenge();
    } catch (const std::exception &error) {
      showStatus(error.what(), StatusTone::Error);
    }
  } else if (searchMode_ && hit(layout.share())) {
    try {
      previewChallenge();
    } catch (const std::exception &error) {
      showStatus(error.what(), StatusTone::Error);
    }
  } else if (searchMode_ && hit(layout.import())) {
    try {
      if (!platform.getClipboard) {
        throw std::invalid_argument("Clipboard is unavailable");
      }
      loadSearch(decodeChallenge(platform.getClipboard()));
      showStatus("Challenge imported. Run or step to find its key.", StatusTone::Success);
    } catch (const std::exception &error) {
      showStatus(error.what(), StatusTone::Error);
    }
  } else if (hit(layout.useSettings())) {
    copySettings(session.settings());
  } else {
    const auto select = [&](Field field) {
      if (hit(bounds[field])) {
        startSelection(field);
      }
    };
    select(Ciphertext);
    select(searchMode_ ? SearchRings : Rings);
    if (searchMode_) {
      select(Crib);
      select(Offset);
      for (std::size_t i = 0; i < rotorScopes.size(); ++i) {
        if (hit(layout.scope(static_cast<int>(i))) && rotorScope_ != rotorScopes[i]) {
          rotorScope_ = rotorScopes[i];
          clearPreview();
        }
      }
      if (hit(layout.scope(3))) {
        const auto next = (static_cast<std::size_t>(reflectorScope_) + 1) %
                          reflectorLabels.size();
        reflectorScope_ = static_cast<ReflectorScope>(next);
        clearPreview();
      }
      for (std::size_t i = 0; i < boardModes.size(); ++i) {
        if (hit(layout.boardMode(static_cast<int>(i))) && boardMode_ != boardModes[i]) {
          boardMode_ = boardModes[i];
          clearPreview();
          if (boardMode_ == PlugboardMode::Unknown && focus_ == SearchLeads) {
            focus(Crib);
          }
        }
      }
      if (hit(layout.leads(true))) {
        if (boardMode_ == PlugboardMode::Unknown) {
          boardMode_ = PlugboardMode::Partial;
          clearPreview();
        }
        select(SearchLeads);
      }
    } else {
      select(Start);
      select(Leads);
    }
  }
  return true;
}

void DecipherPanel::draw(DrawList &draw, const Assets &assets, Vector2 cursor,
                         int width, int height,
                         std::optional<Vector2> pointerPress) const {
  const auto layout = panelLayout(width, height);
  const auto &ui = assets.ui;
  const auto &emphasis = assets.uiEmphasis;
  const auto &mono = assets.mono;
  const ControlPointer modalPointer{cursor, pointerPress};
  const ControlPointer controls =
      sharePreview_.empty() ? modalPointer : ControlPointer{};
  if (!open_) {
    drawLightAction(draw, ui, layout.launcher, "Decipher", modalPointer,
                    LightAction::Outline);
    return;
  }

  draw.addRectangle(
      {0, 0, static_cast<float>(width), static_cast<float>(height)},
      canvas);
  drawPageHeader(draw, assets, layout.body, "Decipher");
  drawLightAction(draw, ui, layout.back(), "Back to Workbench", controls,
                  LightAction::Outline);
  drawLightAction(draw, searchMode_ ? ui : emphasis, layout.knownTab(), "Known settings", controls,
                  LightAction::Quiet, !running_, !searchMode_);
  drawLightAction(draw, searchMode_ ? emphasis : ui, layout.searchTab(), "Bombe search", controls,
                  LightAction::Quiet, !running_, searchMode_);
  if (searchMode_) {
    drawLightAction(draw, ui, layout.challenge(), "Try challenge", controls,
                    LightAction::Quiet, !running_);
    drawLightAction(draw, ui, layout.share(), "Preview share", controls,
                    LightAction::Quiet, !running_);
    drawLightAction(draw, ui, layout.import(), "Import challenge", controls,
                    LightAction::Quiet, !running_);
  }
  draw.addBox(layout.form, sheet, sheetRule, 0.05F);
  draw.addBox(layout.results, sheet, sheetRule, 0.05F);
  drawLightAction(draw, ui, layout.useSettings(),
                  searchMode_ ? "Copy rings & leads" : "Use Workbench key", controls,
                  LightAction::Outline, !running_);

  const auto *match = selectedMatch();

  const auto drawInput = [&](Field id, Rectangle bounds, std::string_view placeholder = {},
                             bool showPlaceholder = false) {
    const bool fieldEnabled = !running_ || id == Plaintext;
    const bool focused = focusedButton_ < 0 && focus_ == id && fieldEnabled;
    const bool grouped = id == Ciphertext || id == Crib || id == Plaintext;
    const auto view = textLayout(mono, bounds, grouped);
    const auto value = showPlaceholder ? std::string_view{} : text(id);
    const auto &state = textStates_[id];
    const auto crib = cribHighlight(id);
    const auto first = static_cast<std::size_t>(
        view.scrollPosition(state.scroll, value.size(), state.caret, crib));
    const bool over = fieldEnabled && controls.over(bounds);
    const float roundness = grouped ? 0.08F : 0.36F;
    draw.addBox(bounds, id == Plaintext ? paper : theme::field,
                over ? controlEdge : sheetRule, roundness);
    if (value.empty()) {
      draw.addText(grouped ? ui : mono, placeholder, {view.area.x, view.area.y},
                   grouped ? type::control : view.size, secondaryInk);
    }
    const auto caret = focused && !showPlaceholder
                           ? std::optional<std::size_t>(state.caret) : std::nullopt;
    drawTextBox(draw, mono, bounds, view, value, first, caret, state.anchor,
                crib, cribLength_, fieldEnabled ? ink : disabledInk);
    if (focused) {
      draw.addFocusOutline(bounds, theme::focus);
    }
  };

  const auto field = [&](Field id, Rectangle bounds, std::string_view label,
                         std::string_view placeholder = {},
                         bool showPlaceholder = false) {
    draw.addText(ui, label, {bounds.x, bounds.y - 22}, type::control, ink);
    drawInput(id, bounds, placeholder, showPlaceholder);
  };
  field(Ciphertext, layout.ciphertext(), "Ciphertext", "Type or paste ciphertext");
  if (searchMode_) {
    field(Crib, layout.crib(), "Crib (expected plaintext)");
    field(SearchRings, layout.rings(true), "Rings (01-26, left to right)");
    field(Offset, layout.offset(), "Crib position", "Auto");
    for (std::size_t i = 0; i < rotorScopes.size(); ++i) {
      drawLightAction(draw, ui, layout.scope(static_cast<int>(i)), rotorLabels[i],
                      controls, LightAction::Outline, !running_, rotorScope_ == rotorScopes[i]);
    }
    drawLightAction(draw, ui, layout.scope(3),
                    reflectorLabels[static_cast<std::size_t>(reflectorScope_)],
                    controls, LightAction::Outline, !running_);
    for (std::size_t i = 0; i < boardModes.size(); ++i) {
      drawLightAction(draw, ui, layout.boardMode(static_cast<int>(i)), boardLabels[i],
                      controls, LightAction::Outline, !running_, boardMode_ == boardModes[i]);
    }
    field(SearchLeads, layout.leads(true), "Plugboard pairs (AZ BY)",
          boardMode_ == PlugboardMode::Unknown ? "Enter known pairs" : "",
          boardMode_ == PlugboardMode::Unknown);
    draw.addText(ui, boardHelp[boardIndex(boardMode_)],
                 {layout.form.x + 16, bottom(layout.leads(true)) + 7},
                 type::control, secondaryInk);
  } else {
    field(Start, layout.start(), "Starting windows (3-5 letters)");
    field(Rings, layout.rings(false), "Rings (01-26, left to right)");
    field(Leads, layout.leads(false), "Plugboard pairs (AZ BY)");
    enigma::MachineSettings key;
    key.rotorCount = std::min(knownRotors_.size(), fields_[Start].size());
    key.rotorTypes = knownRotors_;
    key.reflectorIndex = knownReflector_;
    draw.addText(ui, formatProfile(key),
                 {layout.form.x + 16, bottom(layout.leads(false)) + 14},
                 type::control, secondaryInk);
  }
  drawLightAction(draw, emphasis, layout.run(), searchMode_ ? "Run search" : "Decipher",
                  controls, LightAction::Primary, !running_);
  if (searchMode_) {
    drawLightAction(draw, ui, layout.pause(),
                    paused_ && running_ ? "Resume" : "Pause", controls,
                    LightAction::Outline, running_);
    drawLightAction(draw, ui, layout.step(), "Step", controls,
                    LightAction::Outline, !running_ || isPaused());
    drawLightAction(draw, ui, layout.cancel(), "Cancel", controls,
                    LightAction::Quiet, running_);
  }
  const float resultX = layout.results.x + 16;
  draw.addText(emphasis, searchMode_ ? "Bombe results" : "Plaintext", {resultX, 156},
               type::section, ink);
  if (searchMode_) {
    drawWrappedText(draw, ui, {resultX, 177, layout.results.width - 32, 35},
                    searchStatus_, type::control, ink);
    draw.addText(ui, submittedSetup_[0], {resultX, 212}, type::caption, ink);
    draw.addText(ui, submittedSetup_[1], {resultX, 229}, type::caption, secondaryInk);
    const float drumsRight = right(layout.results) - 20;
    const float drumsWidth = 230;
    const float drumsX = drumsRight - drumsWidth;
    const float drumsY = 245;
    const float drumsHeight = 65;

    if (progress_.alignments > 0) {
      draw.addText(mono, std::to_string(progress_.viableAlignments) + "/" +
                             std::to_string(progress_.alignments) + " viable positions",
                   {resultX, 248}, type::caption, secondaryInk);
      draw.addText(mono, std::to_string(progress_.settingsChecked) + "/" +
                             std::to_string(progress_.totalSettings) + " settings",
                   {resultX, 265}, type::caption, secondaryInk);
      auto matches = std::to_string(candidates_.size()) +
                     (candidates_.size() == 1 ? " match" : " matches");
      if (progress_.work > progress_.settingsChecked) {
        matches += " · " + std::to_string(progress_.work - progress_.settingsChecked) +
                   " plug tests";
      }
      draw.addText(mono, matches, {resultX, 282}, type::caption,
                   candidates_.empty() ? secondaryInk : amberInk);
    }
    const Rectangle meter{resultX, 302, drumsX - resultX - 14, 4};
    draw.addRectangle(meter, sheetRule);
    if (progress_.totalSettings > 0) {
      auto fill = meter;
      fill.width *= static_cast<float>(progress_.settingsChecked) /
                    static_cast<float>(progress_.totalSettings);
      draw.addRectangle(fill, amberEdge);
    }

    draw.addBox({drumsX, drumsY, drumsWidth, drumsHeight}, chassis, chassisRule, 0.24F);
    std::array<int, rotorCount> models = progress_.rotors;
    std::array<int, rotorCount> starts{};
    auto reflector = progress_.reflector;
    bool hasWindows = progress_.start.has_value();
    if (match && !running_) {
      hasWindows = true;
      std::copy_n(match->settings.rotorTypes.begin(), rotorCount, models.begin());
      std::copy_n(match->settings.starts.begin(), rotorCount, starts.begin());
      reflector = match->settings.reflectorIndex;
    } else if (progress_.start) {
      auto encoded = *progress_.start;
      for (auto i = starts.size(); i > 0; --i) {
        starts[i - 1] = static_cast<int>(encoded % 26);
        encoded /= 26;
      }
    }
    std::string drumTitle = "Scramblers";
    if (match && !running_) {
      drumTitle = std::string("Match key  ·  ") + enigma::reflectorNames[reflector];
    } else if (progress_.profile > 0) {
      drumTitle = std::to_string(progress_.profile) + "/" +
                  std::to_string(progress_.profiles) + "  ·  " +
                  enigma::reflectorNames[reflector];
      if (progress_.cribOffset) {
        drumTitle += "  ·  pos " + std::to_string(*progress_.cribOffset + 1);
      }
    }
    draw.addCenteredText(ui, drumTitle,
                         {drumsX + drumsWidth * 0.5F, drumsY + 9},
                         type::caption, chassisMuted);

    for (int d = 0; d < 3; ++d) {
      const float dcx = drumsX + 38.0F + static_cast<float>(d) * 77.0F;
      const float dcy = drumsY + 32.0F;
      const float drumRadius = 15.0F;

      draw.addCircle({dcx, dcy}, drumRadius + 1.0F, chassisRule);
      draw.addCircle({dcx, dcy}, drumRadius, chassisWell);

      if (hasWindows) {
        const auto pos = starts[d];
        draw.addCenteredGlyph(mono, indexToChar((pos + 25) % 26), {dcx, dcy - 10}, 9, chassisMuted);
        draw.addCenteredGlyph(mono, indexToChar(pos), {dcx, dcy}, 14, amberFill);
        draw.addCenteredGlyph(mono, indexToChar((pos + 1) % 26), {dcx, dcy + 10}, 9, chassisMuted);
      } else {
        draw.addCenteredText(mono, "–", {dcx, dcy}, 14, chassisMuted);
      }
      draw.addCenteredText(ui, enigma::rotorNames[models[d]], {dcx, drumsY + 57},
                           type::caption, chassisMuted);
    }
  }
  if (match) {
    drawLightAction(draw, ui, layout.previous(), "Previous", controls,
                    LightAction::Outline, selected_ > 0);
    drawLightAction(draw, ui, layout.next(), "Next", controls,
                    LightAction::Outline, selected_ + 1 < candidates_.size());
    const auto matchLabelX = (right(layout.previous()) + layout.next().x) * 0.5F;
    const auto matchLabel = "Crib match " + std::to_string(selected_ + 1) + " / " +
                            std::to_string(candidates_.size());
    draw.addCenteredText(ui, matchLabel,
                         {matchLabelX, center(layout.previous()).y}, type::control, ink);
    const auto lines = describeKey(*match, submittedLeads_);
    constexpr std::array rows{346.0F, 367.0F, 387.0F, 407.0F, 426.0F};
    constexpr std::array sizes{type::body, type::control, type::control,
                               type::control, type::caption};
    for (std::size_t i = 0; i < lines.size(); ++i) {
      draw.addText(mono, lines[i], {resultX, rows[i]}, sizes[i],
                   i == lines.size() - 1 ? secondaryInk : ink);
    }
  }
  if (searchMode_) {
    draw.addText(ui, "Plaintext preview", {resultX, layout.preview(true).y - 23},
                 type::control, secondaryInk);
  }
  drawInput(Plaintext, layout.preview(searchMode_), "Plaintext will appear here");
  drawLightAction(draw, emphasis, layout.copy(), "Copy plaintext", controls,
                  LightAction::Primary, !text(Plaintext).empty());
  if (match) {
    drawLightAction(draw, ui, layout.loadKey(), "Load key", controls, LightAction::Outline);
    drawLightAction(draw, ui, layout.copyKey(), "Copy key", controls, LightAction::Quiet);
  }
  const std::string_view shortcuts = searchMode_
      ? "Tab  Focus    ·    Ctrl+C  Copy    ·    Ctrl+V  Paste    ·    PgUp / PgDn  Scroll tape    ·    F6  Pause / resume    ·    F7  Step    ·    Esc  Back"
      : "Tab  Focus    ·    Ctrl+C  Copy    ·    Ctrl+V  Paste    ·    PgUp / PgDn  Scroll tape    ·    Esc  Back";
  drawWrappedText(draw, ui, {layout.body.x, bottom(layout.results) + 4,
                            layout.body.width, 36},
                  actionStatus_.empty() ? shortcuts : std::string_view(actionStatus_),
                  type::control, actionStatus_.empty() ? secondaryInk : statusInk(actionTone_));
  if (!sharePreview_.empty()) {
    drawChallengePreview(draw, assets, layout, modalPointer, sharePreview_,
                         shareStatus_, shareTone_);
  }
  const int activeButton = sharePreview_.empty() ? focusedButton_ : focusedShare_;
  if (activeButton >= 0) {
    const auto targets = focusTargets(width, height);
    if (const auto *target = findFocus(targets, activeButton)) {
      draw.addFocusOutline(target->bounds, theme::focus);
    }
  }
}

} // namespace bombe
