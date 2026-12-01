# Enigma Workbench UI redesign checklist

The numbers match the [implementation plan](WORKBENCH-UI-IMPLEMENTATION-PLAN.md). Check an item after verifying it. Record the test result or capture path beside its section, and include logical and framebuffer sizes for scaling checks.

## Design and layout

### 1. Establish the visual direction and baseline

- [ ] Capture idle and populated baseline states at 1080×720 and 1320×840 and record how to reproduce them. The prior guide image is preserved at `build/ui-redesign/baseline-1080x720.png`; no prior 1320×840 capture was available.
- [x] Review the museum reference and agree on materials, the use of amber, and the minimum-size layout.
- [x] Check that the sketch identifies where to type, where to read the output, and where to configure the machine.

The `build/ui-redesign/desktop-idle-*` and `build/ui-redesign/desktop-populated-*` captures cover 1080×720, 1320×840, and 1880×1160. They were captured on a 1920×1200 Ryoku/Hyprland output at 1×. Window and framebuffer sizes were equal. The interface uses a 1361×840 design space at 1880×1160, scaling graphics and pointer targets together.

### 2. Build one continuous machine deck

- [x] Group the lampboard, keyboard, rotors, and plugboard on one shared surface.
- [x] Check QWERTZ alignment, three through five rotor rows, all 26 sockets, and ten attached leads at 1080×720.
- [x] Confirm that control bounds, menu anchors, and pointer targets agree at minimum, default, and ultrawide sizes.

Verified by responsive geometry tests at 1080×720, 1320×840, and 3440×1080. The populated minimum capture uses five rotors and ten leads.

### 3. Give each control a distinct physical form

- [x] Distinguish keys, lamps, sockets, and live windows in the idle state.
- [x] Keep model selection and clearly marked **Start** and **Ring** controls reachable.
- [x] Verify legible labels and distinct focused, selected, disabled, and lit states on the new surfaces.

The graphite deck and light workspace use enamel, Bakelite keycap, and paper artwork at low opacity. The populated captures show five rotors, ten leads, and the complete signal trace. [Asset credits and prompts](assets/ATTRIBUTION.md#workbench-surface-artwork)

## Workflow and interaction

### 4. Put the tape, utilities, and trace in their own areas

- [x] Verify empty, short, and 240-letter tapes, five-letter grouping, truncation, and full ciphertext copying.
- [x] Verify visible **Presets** and **Decipher** actions, challenge creation, utility menu actions, attribution, and meaningful status messages.
- [x] Check the idle trace and both signal directions, including every stage for five rotors and the final lamp.

The unit/UI suite covers the 240-letter limit and clipboard payloads. The idle and five-rotor trace states are recorded in the final captures above.

### 5. Tune mechanical feedback

- [ ] Compare key travel, lamp response, rotor windows, and audio for pointer and keyboard input. Rendering and shared audio triggers are covered; a subjective listening comparison was not performed.
- [x] Verify selected sockets, cable preview, connected leads, and lead removal.
- [x] Check rapid input, paste, undo, and replay. Confirm that any transient redraws stop after feedback settles.

Single-key rotor-step highlighting is state-based and does not schedule an animation loop; paste, undo, reset, and replay clear it.

### 6. Verify navigation through relocated controls

- [x] Exercise Tab, Shift+Tab, arrows, Enter, Space, Escape, and clipboard shortcuts through the revised layout.
- [x] Resize with overlays open and verify hit targets, focus containment, and focus restoration.
- [x] Complete a keyboard-only machine setup and Workbench → Decipher → Workbench round trip.

Covered by `Workbench keyboard focus reaches controls and returns from dialogs` and `Keyboard-only Bombe search browses matches and restores the Workbench opener`.

## Verification and documentation

### 7. Verify the rendered build and refresh the guide

- [x] Record the Release tests, Vulkan smoke test, challenge and recovered-key round trip, and session restore results.
- [ ] Compare native captures at minimum, default, and ultrawide sizes. Record supported scale checks and any platform checks that could not be run.
- [x] Update the Workbench screenshot and guide. Build the docs and check their links and captions against the verified UI.

Release result for the current Workbench: 47/47 tests passed. The Vulkan startup and resize smoke tests passed with validation on Intel Arc. Challenge import/export, recovered-key replay, saved-session restore, and scaled pointer alignment passed in the suite.

Native captures were checked at 1080×720, 1320×840, and 1880×1160 at 1× output scale. The active 1920×1200 output cannot provide a native 3440×1080 capture. Responsive geometry tests cover ultrawide and tall windows. Fractional output scale, 2× output scale, and Windows were unavailable for this capture pass.
