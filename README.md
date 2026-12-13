# CozyDesk

A lightweight, low-RAM desktop weather and seasonal overlay for **Arch Linux (KDE Plasma / Wayland)** and **Windows 10/11**, written in C.

## Features
- **7 Modes:** Snow, Rain, Autumn Leaves, Spring Petals, Summer Fireflies, Fireplace Embers, and Clear.
- **Window-Top Snow & Gravity Drop:** Snow layers along the bottom and on open window top edges, falling with gravity when windows move or close.
- **Snowballs & Snowman:** Gather snow by dragging, launch snowballs with gravity, and stack snowman parts.
- **Top Garland & Frost:** Optional glowing top-edge fairy lights and frosted screen edge.
- **Layer Placement:** Display effects **Over Windows** (click-through), **Desktop Only** (wallpaper layer), or in a **Top Strip**.
- **Low Memory Footprint:** Uses fixed-size C arrays with no per-frame heap allocations.

---

## Project Layout

```text
cozydesk/
├── .gitignore
├── README.md            # Documentation
├── build.sh             # Linux build, autostart setup & optional Windows cross-compile
├── cozy_core.h          # Shared physics & state definitions
├── cozy_core.c          # Shared simulation logic
├── linux/
│   ├── platform_linux.c # Arch Linux / KDE Wayland backend (GTK4 + layer-shell)
│   └── PKGBUILD         # Arch Linux package script
└── windows/
    └── platform_win32.c # Windows 10/11 native layered overlay + tray menu
```

---

## How to Download

### Option 1: Prebuilt Releases (Recommended for End Users)
1. Go to the **Releases** page on this GitHub repository.
2. Download the file for your system:
   - **Windows:** `cozydesk-win64.exe`
   - **Arch Linux:** Download the source archive or clone the repo to build locally.

### Option 2: Clone with Git
```bash
git clone [https://github.com/YOUR_USERNAME/cozydesk.git](https://github.com/YOUR_USERNAME/cozydesk.git)
cd cozydesk
```

---

## Installation & Usage

### Arch Linux (KDE Plasma / Wayland)

1. **Install dependencies:**
   ```bash
   sudo pacman -S --needed base-devel gtk4 gtk4-layer-shell pkgconf
   ```
2. **Build and configure auto-start:**
   ```bash
   chmod +x build.sh
   ./build.sh
   ```
   This compiles `./cozydesk` and creates `~/.config/autostart/cozydesk.desktop` so it starts automatically when you log in.

3. **Run manually with custom options:**
   ```bash
   ./cozydesk --mode snow --place over --intensity 0.7 --size 1.0 --speed 1.0 --wind 0.2
   ```

   **Available CLI flags:**
   - `--mode snow|rain|leaves|petals|fireflies|embers|clear`
   - `--place over|desktop|top`
   - `--intensity 0.0..1.0`
   - `--size 0.5..2.0`
   - `--speed 0.3..2.5`
   - `--wind -2.5..2.5`
   - `--no-garland` (disable top fairy lights)
   - `--frost` (enable frosted top edge)
   - `--interactive` (enable mouse drag snowballs & snowman placement)

4. **Runtime controls (while running):**
   ```bash
   pkill -USR1 cozydesk   # Snowplough (clear bottom & window snow piles)
   pkill -USR2 cozydesk   # Toggle frosted top edge
   pkill -TERM cozydesk   # Toggle interactive snowball/snowman pointer capture
   ```

---

### Windows 10 / 11

1. **Run:** Double-click `cozydesk-win64.exe`.
2. **Controls:** Right-click (or left-click) the **CozyDesk** icon in the Windows system tray to switch modes, throw snowballs, add snowman parts, clear snow (`Snowplough`), toggle frost/garland, switch between `Over Windows` and `Wallpaper Only`, or quit.
3. **Auto-start on login:**
   - Press `Win + R`, type `shell:startup`, and press **Enter**.
   - Place a shortcut to `cozydesk-win64.exe` inside that Startup folder.

4. **Build from source (optional):**
   From Arch Linux with `mingw-w64-gcc` installed:
   ```bash
   sudo pacman -S --needed mingw-w64-gcc
   x86_64-w64-mingw32-gcc -O2 -mwindows -Wall -Wextra cozy_core.c windows/platform_win32.c \
     -I. -o cozydesk-win64.exe -lgdi32 -luser32 -lshell32 -lm
   ```