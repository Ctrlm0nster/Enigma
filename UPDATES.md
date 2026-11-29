# Enigma Workbench updates

## Enigma Workbench 1.0.0

Create a shareable challenge from the Workbench, run or step a Bombe search, and
load a recovered key to replay the tape. The release includes desktop and
CLI-only archives for Arch Linux x86-64 with SHA-256 checksums. [Downloads and release notes](https://github.com/Ctrlm0nster/Enigma/releases/tag/v1.0.0)

### Bombe and Decipher

- **Known leads** can infer additional pairs. **Known board** fixes the entire plugboard.
- The results panel shows the searched settings, progress, and final outcome alongside clipboard and key-loading confirmations.
- A shared challenge carries the ciphertext, crib, and selected hints. You can copy a recovered key separately from the plaintext.
- Decipher supports a visible caret and selection, scrollable tapes, and crib highlighting.
- The walkthrough compares crib length, position, rotor scope, and plugboard mode on the same ciphertext. [Solve the sample puzzle](documentation/BombeWalkthrough.md)

### Desktop Workbench

- The layout adapts to the minimum window size, ultrawide screens, and display scaling.
- Keyboard focus reaches machine controls, presets, and dialogs. The rotor and reflector pickers show the active model.
- The Workbench restores the last session on launch. **Reset session** clears the save.

### Verification

Release smoke checks run the extracted CLI against the walkthrough and render the relocated Workbench archive with Vulkan validation. The Workbench round-trip test checks that a recovered key replays the expected plaintext.

## Development since 1.0.0

- The pinned clang-tidy check compares project diagnostics with a reviewed
  baseline and reports new warnings with their current source locations.
