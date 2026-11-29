#pragma once

#include "bombe/Bombe.hpp"
#include "workbench/Navigation.hpp"

#include <array>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace workbench {
struct Assets;
class DrawList;
class FontAtlas;
struct InputEvent;
struct PlatformContext;
class Session;
} // namespace workbench

namespace bombe {

class DecipherPanel {
public:
  bool isOpen() const { return open_; }
  bool isRunning() const { return running_; }
  bool isPaused() const { return pausedAtCheckpoint_; }
  bool isSharing() const { return !sharePreview_.empty(); }
  std::string_view searchStatus() const { return searchStatus_; }
  std::string_view actionStatus() const { return actionStatus_; }
  bool update();

  // An empty result lets the Workbench handle the event. A value reports
  // redraw.
  std::optional<bool> handle(const workbench::InputEvent &event,
                             const workbench::PlatformContext &platform,
                             workbench::Session &session,
                             const workbench::FontAtlas &mono, int width,
                             int height);
  void draw(workbench::DrawList &draw, const workbench::Assets &assets,
            workbench::Vector2 cursor, int width, int height,
            std::optional<workbench::Vector2> pointerPress = {}) const;

private:
  enum Field {
    Ciphertext,
    Crib,
    Start,
    Rings,
    SearchRings,
    Offset,
    Leads,
    SearchLeads,
    Plaintext,
    FieldCount
  };

  enum Control : int {
    Back = FieldCount, KnownTab, SearchTab, TryChallenge, PreviewShare,
    ImportChallenge, UseSettings, RotorFixed, RotorThree, RotorFive, Reflector,
    BoardUnknown, BoardLeads, BoardKnown, Run, Pause, Step, Cancel, PreviousMatch,
    NextMatch, CopyPlaintext, LoadKey, CopyKey, ShareCopy, ShareClose
  };

  struct TextState {
    std::size_t caret = 0;
    std::size_t anchor = 0;
    std::optional<double> scroll;
  };

  void copySettings(enigma::MachineSettings settings);
  void loadChallenge();
  void createChallenge(const workbench::Session &session);
  void loadSearch(SearchRequest request);
  SearchRequest searchInputs() const;
  void previewChallenge();
  void showStatus(std::string_view text, workbench::StatusTone tone = workbench::StatusTone::Info);
  void clearPreview(bool both = false);
  void clearForEdit();
  void focus(Field field);
  void setText(Field field, std::string text);
  void replaceSelection(std::string_view text);
  std::size_t edit(std::string_view text);
  void run(bool step = false);
  void togglePause();
  void stepSearch();
  const Candidate *selectedMatch() const;
  void selectMatch(std::size_t index);
  std::string_view text(Field field) const;
  std::optional<std::size_t> cribHighlight(Field field) const;
  workbench::FocusTargets focusTargets(int width, int height) const;

  bool open_ = false;
  bool searchMode_ = false;
  bool running_ = false;
  bool pausedAtCheckpoint_ = false;
  bool selecting_ = false;
  Field focus_ = Ciphertext;
  int focusedButton_ = -1;
  int focusedShare_ = ShareCopy;
  std::array<TextState, FieldCount> textStates_;
  PlugboardMode boardMode_ = PlugboardMode::Unknown;
  RotorScope rotorScope_ = RotorScope::FirstThree;
  ReflectorScope reflectorScope_ = ReflectorScope::B;
  std::array<std::string, Plaintext> fields_{
      {"", "", "AAA", "01 01 01", "01 01 01", "", "", ""}};
  std::array<int, enigma::maximumRotorCount> knownRotors_ =
      enigma::MachineSettings{}.rotorTypes;
  int knownReflector_ = enigma::MachineSettings{}.reflectorIndex;
  std::string knownPlaintext_;
  std::string actionStatus_;
  workbench::StatusTone actionTone_ = workbench::StatusTone::Info;
  std::string searchStatus_;
  std::array<std::string, 2> submittedSetup_;
  std::vector<enigma::PlugPair> submittedLeads_;
  struct ChallengeSource {
    std::string plaintext;
    enigma::MachineSettings key;
  };
  std::optional<ChallengeSource> challengeSource_;
  std::string sharePreview_;
  std::string shareStatus_;
  workbench::StatusTone shareTone_ = workbench::StatusTone::Info;
  SearchProgress progress_;
  std::vector<Candidate> candidates_;
  std::size_t selected_ = 0;
  std::size_t cribLength_ = 0;
  std::mutex mailboxMutex_;
  std::condition_variable_any searchGate_;
  bool paused_ = false;
  bool stepRequested_ = false;
  bool waiting_ = false;
  std::optional<SearchProgress> pendingProgress_;
  std::vector<Candidate> pendingCandidates_;
  std::optional<SearchResult> pendingResult_;
  std::string pendingError_;
  std::jthread worker_;
};

} // namespace bombe
