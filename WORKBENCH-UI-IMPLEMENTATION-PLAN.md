# Enigma Workbench UI redesign implementation plan

Give the rotors, lampboard, keyboard, and plugboard one continuous machine surface. Put the message tape and signal diagram below it, where they can support the simulation without competing for attention. Track each numbered item in the [UI redesign checklist](WORKBENCH-UI-CHECKLIST.md).

## Implementation order

1. Capture the current interface and settle the design at the minimum window size (1).
2. Build the machine layout and tape area first (2 and 4). Update pointer geometry and focus order alongside each layout change (6).
3. Apply the control styling and tune feedback once the layout fits (3 and 5).
4. Run the full layout and workflow checks. Update the screenshot and guide from the verified build (7).

## 1. Establish the visual direction and baseline

**Primary references** [current screenshot](documentation/images/workbench.png), [museum photograph](assets/Enigma-Imperial-War-Museum.jpg), [asset credits](assets/ATTRIBUTION.md), and [Workbench guide](documentation/Workbench.md).

1. Capture the existing Workbench at 1080×720 and 1320×840 in two states. Use a fresh session for the first and a reproducible five-rotor session with ten leads and a populated tape for the second. Record the fixture and use it for the final comparisons.
2. Use the museum photo to guide the key rims, lamp lenses, rotor windows, and sockets. Settle on painted metal for the deck, dark Bakelite for keys, restrained brass for fittings, and a light paper surface for the app's message tape.
3. Sketch the 1080×720 arrangement with five rotors, all sockets, two tape readouts, and the full signal trace. Review whether the lamp and keys draw attention before the utilities, and whether a first-time user can see where to type and where the result appears.

**Accept when** the baseline is reproducible and the minimum-size sketch shows a clear machine silhouette and room for the full set of controls.

## 2. Build one continuous machine deck

**Primary files** `src/workbench/Layout.*`, `src/workbench/View.cpp`, `src/workbench/Input.cpp`.

1. Make `Layout::machine` cover all four components. Place the lampboard over the keyboard on the left and the rotor controls over the plugboard on the right. Use alignment, space, and a few seams to separate components within the shared surface.
2. Preserve the QWERTZ row alignment between the lampboard and keyboard. Use a compact rotor table with room for five rows and keep all 26 sockets and **Clear leads** reachable with ten leads attached.
3. Size the deck, tape, and trace together at 1080×720. At wider sizes, give additional space to the tape and the schematic while keeping the keys and sockets grouped. Derive visual bounds, hitboxes, and menu anchors from the same layout in logical window coordinates.

**Accept when** the four components read as one object and the smallest supported window fits every active control for three, four, and five rotors.

## 3. Give each control a distinct physical form

**Primary files** `src/workbench/View.cpp`, `src/workbench/Geometry.hpp`, `src/workbench/Typography.hpp`, `src/workbench/Controls.hpp`.

1. Draw matte key faces, thin metal rims, recessed lamp lenses, and sockets with a visible opening and plug collar. Use the renderer's existing primitives. Keep leads legible against the deck, particularly when several cross.
2. Keep direct model and reflector selection. Give live rotor windows a recessed frame and use compact, clearly marked increment and decrement controls for **Start** and **Ring**. Put the meaning of those settings in contextual help and the guide.
3. Use a smaller title and one size hierarchy for labels. Keep the bundled UI face for utility text and the monospaced face for characters and numbers in the first pass. Introduce Workbench-specific colors and sizes where shared styles also serve Decipher. Reserve luminous amber for the lit lamp and active trace. Use shape, contrast, or an outline for focus and selection.

**Accept when** the keycaps, lamps, sockets, and rotor windows are distinguishable at a glance in the idle state, and their labels and focus cues are readable at minimum size.

## 4. Put the tape, utilities, and trace in their own areas

**Primary files** `src/workbench/Layout.*`, `src/workbench/View.cpp`, `src/workbench/Input.cpp`, `src/workbench/InputDispatch.hpp`, `src/bombe/DecipherPanel.cpp`.

1. Place plaintext and ciphertext on a compact paper-style tape below the deck. Keep the five-letter grouping, message count, and visible truncation marker. Keep **Paste**, **Clear**, **Copy ciphertext**, and **Create challenge** near the tape. Verify that copying returns all 240 characters at the limit, even when only the tail fits.
2. Keep **Presets** and **Decipher** visible in the toolbar. Group sound, machine photo, keyboard help, and **Reset session** under a compact Workbench menu. Move the shortcut legend there and remove the redundant **Lit** and **Last key** captions. Keep the first-run typing prompt, the photo credit, and preset details. Use the footer for temporary action feedback, including clipboard and reset errors.
3. Draw the signal path as a quiet schematic below the tape. Keep the forward and return lanes, stage names, and letter values. Align the lamps and trace with the same session output. Provide an idle cue when no trace is available and leave enough vertical room for the full five-rotor route.
4. Update the shared `decipherLauncher` geometry and its callers together if the launcher moves. Check the visible button, the open/close hit targets, and focus restoration after returning from Decipher or the challenge preview.

**Accept when** a user can type, paste, copy, create a challenge, and open Decipher from their visible actions. The full trace is readable and its last letter matches the lit lamp.

## 5. Tune mechanical feedback

**Primary files** `src/workbench/View.cpp`, `src/workbench/Input.*`, `src/workbench/AudioEngine.*`, `src/main.cpp` if transient redraws are needed.

1. Start with the existing key travel, lamp bloom, and synthesized sounds. Make the key press and return legible with the new key rims, and keep the lamp's light within its lens and immediate surround. Reuse the existing audio triggers and persisted sound setting.
2. Compare the live rotor positions immediately before and after a single accepted press to show which windows stepped. Clear that cue on paste, undo, or settings replay. Use the selected socket state to distinguish the armed socket and cable preview from a connected lead. Try a short settle effect only if rapid typing remains readable. Schedule any transient redraws only while the effect is active.
3. Compare single presses, rapid input, paste, undo, and replay after a preset or ring change. Verify that the rendered key, window letters, lamp, and trace reflect the session for each action.

**Accept when** pointer and keyboard presses give equivalent feedback, the latest output stays readable during rapid input, and the idle window returns to event-driven rendering.

## 6. Verify navigation through relocated controls

**Primary files** `src/workbench/Input.*`, `src/workbench/Navigation.hpp`, `src/workbench/InputDispatch.hpp`, `test/test_main.cpp`, `test/bombe_panel_tests.cpp`.

1. Match the Tab order to the new layout and retain arrow navigation within rotor controls, keys, and sockets. Keep the focus outline visible across the metal deck and paper tape. Make help reachable by keyboard.
2. Exercise presets, the Workbench menu, model pickers, the photo viewer, and challenge preview. Verify Enter and Space activation, Escape dismissal, focus restoration, and pointer activation after a resize with each overlay open.
3. Update the existing layout and input tests to check the new geometry and focus order. Exercise typing and clipboard use, rotor configuration, lead pairing, and the Workbench → Decipher → Workbench key flow through the normal input dispatcher.

**Accept when** a keyboard-only user can configure the machine, enter and copy a message, open and close the secondary controls, and return from Decipher with focus on its launcher.

## 7. Verify the rendered build and refresh the guide

**Primary files and outputs** `mise.toml`, `test/`, `documentation/Workbench.md`, `documentation/images/workbench.png`, `build/ui-redesign/`.

1. Run `mise run test` and the existing Workbench Vulkan `--smoke-test` on the built executable. Run the known challenge and recovered-key round trip, including replay after quit and relaunch with the saved session.
2. Capture at 1080×720, 1320×840, and 3440×1080. Cover the baseline states, a full tape, an open picker or menu, and visible keyboard focus. Check 1×, fractional, and 2× scaling where available. Record logical and framebuffer sizes and the platform with the captures. Use the Windows smoke path when a Windows runner is available.
3. Compare the baseline and final captures at the same size and session state. Check the deck silhouette, idle contrast, prominence of the lit lamp, and legibility of a full trace at minimum size. Record the capture paths and test outcomes in the checklist.
4. Replace the Workbench screenshot used by the README and update the guide's control locations, shortcuts, and descriptions to match the build. Run `mise run docs` and check the relevant links and captions.

**Accept when** the test and smoke results are recorded, the before-and-after captures show the intended hierarchy at supported sizes, and the guide matches the revised interface.
