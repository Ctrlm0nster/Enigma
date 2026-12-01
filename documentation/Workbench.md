# Workbench Guide {#workbench_guide}

@tableofcontents

The Enigma Workbench provides an authentic, fully interactive desktop simulation of the historical Enigma cipher machine.
Rendered in hardware-accelerated Vulkan 1.3, it combines physical accuracy, procedural mechanical audio synthesis,
and real-time signal visualization with historical WWII configurations and cryptanalysis tools. The lampboard,
keyboard, rotors, and plugboard share a graphite deck. The message and signal
trace sit below it, with a lightly textured paper strip for the ciphertext.

## Physical Lampboard and Typewriter Keyboard {#lampboard_keyboard}

The Enigma Workbench faithfully reproduces the physical architecture and tactile response of the historical machine:

- **Dedicated 26-Bulb Lampboard (*Glühlampenfeld*)**:
  - Located directly above the typewriter keys, arranged in the historical German QWERTZ layout.
  - The output letter lights amber after a keypress. The rest of the lamps stay dim.

- **Physical Typewriter Keycaps (*Tastatur*)**:
  - Circular keycaps use Bakelite artwork and shift down slightly when pressed.
  - Can be operated via physical keyboard input or by clicking keycaps directly with the mouse.

- **Procedural Mechanical Audio Engine**:
  - Employs zero-asset mathematical sound synthesis (44.1 kHz 16-bit mono) to generate physical acoustics in real time:
    - **Key Strikes**: Resonant steel-on-stop impacts (~36ms).
    - **Ratchet Clicks**: Spring-loaded pawl ratchet turnover clicks (~48ms).
    - **Plug Snaps**: Brass banana plug socket friction and spring clamp snaps (~28ms).
  - Controlled from **Tools** → **Sound on/off**, with safe automatic fallback in headless or non-ALSA environments.

## Historical WWII Tagesschlüssel Presets {#historical_presets}

Click **Presets** in the header to configure the machine from wartime daily key sheets (*Tagesschlüssel*):

| Preset Name | Historical Date | Configuration & Operation |
| --- | --- | --- |
| **Operation Barbarossa** | 22 June 1941 | Wehrmacht Heer frontline key at the launch of the Eastern Front (Rotors II-IV-V, Reflector B, start `W-X-C`, rings `02-21-12`, 10 plug pairs). |
| **U-552 Triton Shark** | 1 February 1942 | Kriegsmarine M4 4-rotor operational key in North Atlantic U-boat patrol (Greek Beta, Rotors II-IV-I, Thin Reflector Bruno, start `V-J-Z-E`, rings `01-20-11-04`, 10 plug pairs). |
| **North Atlantic Wolfpack** | 14 December 1943 | Kriegsmarine M4 4-rotor operational key with naval dual-notch Rotor VII (Greek Gamma, Rotors VII-V-III, Thin Reflector Bruno, start `N-A-V-Y`, rings `12-05-18-22`, 10 plug pairs). |
| **Normandy Invasion** | 6 June 1944 | German Army Group B command circuit during the Allied D-Day landings (Rotors III-I-II, Reflector B, start `D-A-Y`, rings `06-14-25`, 10 plug pairs). |
| **Scharnhorst Final** | 26 December 1943 | Battle of the North Cape naval battle group cipher key (Rotors III-VI-VIII with dual-notch Rotors VI and VIII, Reflector B, start `U-Z-K`, rings `01-08-13`, 10 plug pairs). |

Selecting any preset immediately loads the rotor complement, starting positions, ring settings, reflector, and plugboard leads, and replays the current message tape.

## Knurled Cylindrical Rotors and Settings {#change_rotor_count}

The rotor table occupies the upper-right of the shared machine deck. Select a **Model** button to choose from rotors I–VIII, Beta, and Gamma. Select the reflector button above the rotor rows to choose A, B, C, Thin B, or Thin C. The picker marks the current model with a checkmark.

- **Live** shows the current window letter after the machine has processed the tape.
- **Start** sets the window letter before the first keypress when you replay the tape.
- **Ring** sets the internal wiring offset (*Ringstellung*) from **01** to **26**.
- Use **+** and **−** beside the reflector to keep between three and five rotors. **−** removes the rightmost rotor.

After one typed or clicked key, an amber window edge identifies each rotor that stepped. Paste, undo, and settings replay clear that cue because those actions rebuild the tape rather than representing one mechanical stroke.

Selecting a model preserves your start positions and rings. The machine replays the current message and refreshes the lampboard and signal path with the new settings.

## Catenary Draped Plugboard (Steckerbrett) {#connect_plugboard}

The plugboard occupies the lower-right of the same deck, directly below the rotor table:
- **Patch cords** connect paired sockets. Hover over a connected socket to highlight its cord and see the pair.
- **Patching Controls**:
  - Click an unpatched socket, then click a target socket to connect a cord.
  - Click a selected socket again to cancel selection.
  - Click an existing connected socket to unplug its cord.
  - Click **Clear leads** to remove all connected patch cords.
  - Supports up to 10 patch cords (20 letters connected, 6 letters unplugged).

## Entering and Editing Messages {#enter_message}

- **Typing**: Type letters using your keyboard or click on-screen typewriter keys. The Workbench automatically capitalizes letters, ignores spaces and punctuation, and accepts up to 240 letters on the tape.
- **Tape Display**: The paper-style tape below the machine shows plaintext and ciphertext in standard 5-letter military groups. Long messages retain the complete 240-letter value while the visible readout shows the newest groups with a truncation marker.
- **Undo**: Press `Backspace` to delete the last entered letter. The machine rewinds the rotor positions, stepping history, and signal trace to the exact state after the previous letter.
- **Clipboard**:
  - **Paste** (`Ctrl+V`): Inserts text from the system clipboard, normalizing letters and skipping invalid characters.
  - **Copy ciphertext** (`Ctrl+C`): Copies the entire ciphertext output as an unbroken string to the clipboard.
- **Clear Tape**: Click **Clear** to wipe the tape and return the rotors to their configured starting positions.
- **Reset session** under **Tools** clears the tape, restores the default machine, and removes the saved session.

## Restore the Last Session {#restore_last_session}

When you quit, Enigma saves changes to the Workbench plaintext, machine settings, window size, and sound preference. On the next launch it replays the message with the saved settings and fits the window to the current display. An incomplete or unsupported save opens with defaults and a notice in the Workbench footer.

The local file is `Enigma/session.txt` under `$XDG_CONFIG_HOME` or `~/.config` on Linux and under `%LOCALAPPDATA%` on Windows. **Reset session** removes the record so the next launch starts with defaults. Workbench changes after a reset start a new saved session.

## Keyboard Navigation {#workbench_keyboard_navigation}

Press **Tab** or **Shift+Tab** to move the blue focus outline through the Workbench. **Enter** or **Space** activates the focused control. The rotor panel, plugboard sockets, and on-screen keyboard each share a Tab stop. Use the arrow keys to move within one of those groups. Press **Enter** on two sockets to connect a plugboard lead, or press it on a wired socket to remove its lead.

Open **Tools** → **Keyboard help** for the shortcut summary. The same menu contains sound, the museum photograph, and session reset. **Presets** and **Decipher** are in the header.

In **Presets**, use **Up** and **Down** to choose a preset and **Enter** to load it. A rotor or reflector picker opens with focus on the current choice. Use the arrow keys to move and **Enter** or **Space** to select the focused model. **Tab** stays inside an open menu or dialog. **Esc** closes it and returns focus to its opener. Typing A–Z in the Workbench enters letters on the message tape.

## Signal Path Inspection {#inspect_signal_path}

Directly underneath the message tape, the **Signal path** panel provides a full-width real-time trace of the electrical circuit for the most recent keypress. Before the first keypress it shows an idle cue and the complete unenergized route:
- **Top Row (Forward Pass)**: Follows the electrical signal entering the plugboard, progressing through each rotor from right to left, and reaching the reflector.
- **Bottom Row (Reverse Pass)**: Follows the reflected signal returning through each rotor from left to right, traversing the plugboard, and illuminating the final lamp.

## Deciphering and Cryptanalysis {#decipher_message}

Click **Decipher** in the top bar to open the modal cryptanalysis workstation:
- Test suspected keys without modifying your live Workbench configuration.
- Launch the Turing-Welchman Bombe search engine with a known crib.
- Watch the 3-drum Bombe scrambler bank animate in real time and monitor search throughput in Megakeys/second.
- Transfer recovered keys back into the live Workbench with one click.
See @subpage bombe_guide "Decipher and Bombe Search Guide" for detailed instructions.

## Historical Museum Photo {#machine_photo}

Open **Tools** → **Machine photo** to view a high-resolution photograph of an Enigma machine at the Imperial War Museum in London.
Press `Esc`, click **Close**, or click outside the photo dialog to return to the Workbench.
