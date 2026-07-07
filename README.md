# 🛡️ Viking Chess (Hnefatafl)

[![C++ Version](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://en.wikipedia.org/wiki/C%2B%2B17)
[![Raylib](https://img.shields.io/badge/Raylib-6.0-red.svg)](https://www.raylib.com/)
[![License](https://img.shields.io/badge/license-MIT-green.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-Windows-lightgrey.svg)](https://www.microsoft.com/windows)

**Viking Chess** is a modern, premium, and feature-rich desktop recreation of *Hnefatafl* (the ancient Scandinavian board game of the Vikings). Built with high-performance C++, Raylib, and CEGUI, it blends historical board game mechanics with modern gaming conveniences like video recording (with sound!), match notation playback, and secure encrypted game history.

---

## 📸 Preview & Aesthetics

Featuring custom Norse-inspired aesthetics, smooth piece movements, dynamic particle effects, and screen shakes on capture:

*   **Sleek Dark Theme**: Eye-catching board designed with glassmorphic sidebar interfaces.
*   **Juicy Feedback**: Visual feedback for captures, moves, and winning runs.
*   **Custom Soundboard**: Rich auditory feedback for board interactions.

---

## ⚡ Key Features

*   ⚔️ **Authentic Game Variants**: Play traditional variants including *Fetlar Hnefatafl* with accurate rule enforcement.
*   📼 **Cinematic Video Recorder**: Record your gameplay to `.mp4` video with synchronized gameplay sound effects and music (encoded in H.264/AAC using FFmpeg).
*   💾 **Encrypted Match Database**: Match history and player settings are secured locally via an encrypted SQLCipher SQLite database.
*   📂 **Import / Export Notation**: Export matches to standard Hnefatafl Portable Notation (HPN) files or import them to review later.
*   🔁 **Interactive Replay Controller**: Step forward, backward, or fast-forward through imported games using dedicated playback buttons (`<<`, `<`, `>`, `>>`).
*   🤖 **AI Opponent**: Test your strategy against offline computer players using customized AI personalities.

---

## 🎮 How to Play

Hnefatafl is an asymmetrical game of siege:

1.  **The Attackers (Dark Pieces)**: Positioned on the edges. Their goal is to capture the King by surrounding him on all four sides.
2.  **The Defenders (Light Pieces)**: Guard the center. Their goal is to escort their **King (Gold Piece)** safely to one of the four corner escape corners.
3.  **Movement**: All pieces move like Rooks in Chess (any number of vacant squares orthogonally).
4.  **Capture**: Capture enemy pieces by sandwiching them orthogonally between two of your own pieces.

---

## 🛠️ Controls

| Control | Action |
| :--- | :--- |
| **Left Click** | Select and move pieces on the board / Interact with UI |
| **`N`** | Start a new game |
| **`R`** | Reset the current board |
| **`Ctrl + Z`** | Undo last move |
| **`Ctrl + Y`** | Redo last move |

---

## 🚀 How to Build & Run

### Prerequisites
*   **MinGW-w64** (UCRT64 environment via MSYS2 recommended)
*   **FFmpeg Dynamic Libraries** (H.264/AAC encoding)
*   **Raylib 6.0 & CEGUI 0.8.7** libraries

### Compilation
Build the binary using the provided batch script:
```bash
.\scripts\build_debug.bat
```
Or use the Makefile:
```bash
make debug
```
The compiled executable will be placed in `bin/viking_chess.exe`.

### Packaging (Inno Setup)
To compile a native 64-bit installer with administrator privileges and pre-configured database folders:
1. Open the [viking_chess_setup.iss](viking_chess_setup.iss) script in the Inno Setup Compiler.
2. Click **Compile** (`Ctrl + F9`).
3. Find your installer inside the `installer/` directory.

---

## 📜 License

This project is licensed under the MIT License. See the [LICENSE](LICENSE) file for details.

*Created with passion by [Joseph Fuchaka](mailto:josephfuchaka@hotmail.com).*
