# MPC-BEX

**MPC-BEX** is a customized build of [MPC-BE (Media Player Classic - Black Edition)](https://github.com/Aleksoid1978/MPC-BE) for Windows, currently synced with upstream commit `bdfeed101` (`1.9.3+`).

It keeps everything from upstream MPC-BE and adds practical quality-of-life upgrades for watching movies, lectures, and low-volume videos, along with stability fixes for audio device handling.

---

## Features & Custom Additions

### 1. 200% Volume Boost (`0%–200%`)
Standard video players stop at `100%`, which can be too quiet on laptop speakers or in softly mastered videos. MPC-BEX doubles the range to `200%`.

- **How it works:** From `0%` to `100%`, volume works the usual way. Above `100%`, MPC-BEX's internal Audio Switcher smoothly boosts the audio up to `2.0x` and softens sudden loud peaks so sound stays louder without harsh crackling or digital clipping.
- **Where it works:** Toolbar volume bar (including proper scaling on dark-theme bars), **Options -> Audio**, web interface, LCD display, and the `/volume` command-line option (`0–200`).
- **Note:** Audio boosting requires the built-in **Audio Switcher** filter to be enabled (enabled by default). S/PDIF and HDMI bitstream passthrough tracks (raw AC3/DTS/TrueHD sent straight to a receiver) are never altered and stay capped at `100%`.

### 2. Dialogue Enhancer (Clearer Voices)
Makes spoken voices stand out clearly when background music, explosions, or sound effects are too loud.

- **Four levels:** `Off`, `Low`, `Medium`, and `High`.
- **Smart channel handling:**
  - **Surround sound (5.1 / 7.1):** Focuses strictly on the Center channel where movie dialogue lives, leaving music and surround effects untouched.
  - **Stereo & 2.1 / 4.0 mixes:** Gently brings out the center-mixed vocal range (`2.4 kHz` speech core + `5 kHz` clarity) while trimming low-end mud (`120 Hz` low-shelf) without stripping the bass out of music.
  - **Mono tracks:** Applies vocal clarity directly to the single channel.
- **Default setting vs. quick toggle:**
  - Set your permanent default level in **Options -> Audio -> Sound processing -> Dialogue enhance**.
  - Bind any key to **Dialogue Enhance** in **Options -> Player -> Keys** to cycle `Off -> Low -> Medium -> High -> Off` on the spot. Using the hotkey only affects the video you are currently watching and returns to your saved default when you open the next file.

### 3. One-Key Custom Playback Speed
Switch straight to your favorite playback speed and back to normal with a single key press.

- **Pick your speed:** Choose from `0.25x`, `0.5x`, `0.75x`, `1.1x`, `1.25x`, `1.5x`, `1.75x`, `2.0x`, `2.25x`, `2.5x`, `3.0x`, `4.0x` under **Options -> Playback -> Custom speed** (any custom speed set in configuration is also kept in sorted order). Default is `1.5x`.
- **Toggle anytime:** Bind a shortcut to **Set Custom Speed** under **Options -> Player -> Keys**, or click **Play -> Custom Speed**. Pressing it toggles between your chosen speed and `1.0x` for video files and DVDs.

### 4. Freeze Fix on Pause & Rapid Seeking (`MPC Audio Renderer`)
Fixed a bug in the internal MPC Audio Renderer where pausing playback for more than a few seconds, pressing play again, and seeking forward or backward repeatedly could cause the player to lock up ("Not Responding").

- Resolved lock-order deadlocks between the idle device release timer, the WASAPI audio thread, and UI play/pause/seek transitions, and guarded seek flushes and device reinitialization states cleanly.

---

## System Requirements

- Windows 7, 8, 8.1, 10, or 11 (32-bit or 64-bit)
- SSE2-capable CPU
- DirectX 9.0c (Pixel Shader 3.0) compatible graphics card

---

## Building

- **Building on GitHub:** Fork or clone this repository and trigger the **Build MPC-BE** workflow from the **Actions** tab.
- **Building locally:** Follow upstream MPC-BE requirements (Visual Studio 2022/2026 with **MFC/ATL** support + MPC-BE's MinGW/MSYS toolchain) and run `build.bat Build Packages`.

---

## Credits & License

MPC-BEX is based on **MPC-BE** by Aleksoid1978, v0lt, and contributors (see [`docs/Authors.txt`](docs/Authors.txt) and [`docs/Authors mpc-hc team.txt`](docs/Authors%20mpc-hc%20team.txt)), licensed under the **GNU General Public License v3.0 (GPLv3)**.
