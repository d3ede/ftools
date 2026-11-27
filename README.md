<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/branding/mint/PNG/Dark/ftools-dark-horizontal-transparent.png">
  <source media="(prefers-color-scheme: light)" srcset="assets/branding/mint/PNG/Light/ftools-light-horizontal-transparent.png">
  <img src="assets/branding/mint/PNG/Light/ftools-light-horizontal-transparent.png" width="480" height="150" alt="FTools logo">
</picture>

# FTools

**Know your damage. Keep track of your farm.**

An in-game Flyff toolkit for damage, experience, loot and farm sessions, with customizable overlays.

[![Release](https://img.shields.io/github/v/release/d3ede/ftools?color=64C8A1&labelColor=19211D)](https://github.com/d3ede/ftools/releases/latest)
[![Windows](https://img.shields.io/badge/Windows-x86%20client-64C8A1?labelColor=19211D)](https://github.com/d3ede/ftools/releases)
[![DirectX 9](https://img.shields.io/badge/DirectX-9-64C8A1?labelColor=19211D)](https://github.com/d3ede/ftools/releases)
[![MIT License](https://img.shields.io/badge/license-MIT-64C8A1?labelColor=19211D)](LICENSE)

**[Releases](https://github.com/d3ede/ftools/releases)** · [Features](#what-ftools-offers) · [Installation](#installation) · [Hotkeys](#hotkeys) · [Updates](#updates-and-recovery) · [Report an issue](https://github.com/d3ede/ftools/issues)

**English** · [Русский](README.ru.md)

</div>

---

## What FTools offers

| | Features |
| --- | --- |
| **Farm panel (current source)** | Experience, Damage, Loot and History share one scrollable page. Jump to each section from the toolbar while keeping the clock and session controls visible. Loot initially shows up to five entries and history four, with the full lists available on demand. |
| **Trade search (current source)** | The tab between Farm and Touches has a small magnifying glass to the right of its label and reads the original game trade list. A compact search toolbar leaves most of the panel for goods. Item icons and names align left; other columns are centered. Extra filters open in a popup; level and stack total are optional columns. Penya and perin prices show their currency icons, including mixed offers. Sorting and price filters compare the combined value at 1 perin = 100,000,000 penya; the price range is entered in penya. Hover an item for the game-generated details of that exact offer, including its equipment properties and set bonuses. Long displayed prices shorten to k/kk/kkk with exact value on hover. Search words ignore Latin/Cyrillic case; filter seller, shop, level, gender, class and minimum quantity. Shift-click adds a sort column. Favorites and filters last for this run; favorites clear on character/world changes. Double-click an item, right-click its row, or use the selected-row actions to open the seller conversation or copy the offer. The game search remains available from the filter popup. Refresh waits for a new server response before enabling seller actions. No purchases or messages are sent automatically. Local and unpublished; live currency/item-detail checks are still required. |
| **Damage** | Recent DPS, damage to the tracked mob, counts and percentages of hits, misses, criticals and your attacks blocked by the target over the last five minutes. Outcome percentages use actual counts; DPS remains smoothed. Finishing hits without critical/block information widen those results into a range, with the unclassified count shown separately. Blocks are included in hits; critical percentage uses hits, block/miss percentage uses all attacks. Live combat works independently of farming; session total damage counts only while farming is running. |
| **Experience & farm** | Latest XP, session Total XP, smoothed XP/hour, next-level ETA, penya and confirmed kills. Latest and total XP percentages show three decimal places, or four for positive values below 0.01%. Latest nonzero XP changes below 0.0001% show `+<0.0001 %` (gain) or `−<0.0001 %` (loss) when the percentage is known. Pace and ETA update every five seconds after a 30-second warm-up. |
| **Farm sessions** | Start, pause, resume and finish from the panel. A fixed-width clock has its own pause/resume button. Native sessions checkpoint per character and can resume after a restart; offline time and paused gains are excluded. Finish archives the result. |
| **Loot & history** | Item totals sorted alphabetically by displayed name, including Russian names, in the current session and History. Client icons, a compact feed of confirmed gains/removals, and the latest 100 completed sessions; older records stay in the history file. |
| **Session earnings in History** | Expand a session to see XP received as an exact amount and percentage, penya received, wallet debits and net penya before combat details. Missing fields in older or incomplete records show a dash. Existing history files remain compatible. |
| **Touches** | Goddess Touch rolls are saved per character as they are confirmed while FTools is connected in-game, even with the panel closed or farming paused. Totals carry over across logins and game restarts. Item icons show uses by item type. Expand a property to see each rolled value, its count and its share of all recorded Touches. |
| **Awakenings** | Confirmed equipment awakenings are saved per character across logins and game restarts. Item icons count each application once. Expand a property to see each value, its count and its share of all rolled awakening properties. |
| **Currency** | Optional penya/perin conversion, compact k/kk/kkk values and exact amounts on hover. Farm Total penya is received income minus wallet debits, including transfers/conversions; it is not a change in total wealth. |
| **Alternative camera (current source)** | Optional switch in Settings, off by default and saved between runs. Keeps the character slightly below center without forcing a viewing angle. Normal mouse rotation and wheel zoom remain available; framing decreases near the character and at steep angles. Camera distance returns smoothly after obstacles while retaining the game collision limit. Normal on-foot and flight follow modes are accepted; Settings distinguishes world loading, first-frame initialization and active application. Local and unpublished; live checks of clicking, occlusion and other graphics mods remain required. |
| **Overlays** | Clock, damage, farm and loot widgets with separate visibility and opacity. Automatic left stacking, collapse/expand, Alt-drag and a placement mode with Save, Cancel and Reset. |
| **Calculator** | Keyboard input, parentheses, decimals, percentages and normal arithmetic precedence. Spaces group thousands in expressions and results, such as `2 222 222`. Expressions remain available while navigating within the same run. |
| **Change appearance (current source)** | The sidebar entry is Appearance. Seven separate cosmetic slots: cape, mask, wings, head, body, hands and feet. Select slots around a native 3D character preview and browse compact square item tiles. Empty slots use raster silhouettes from the installed game, recolored mint without its inventory frames; no game artwork is bundled. The preview uses a separate model with the current character's face, hair and equipment, and shows selected cosmetics even while the world override is off. Drag the character to rotate it; double-click to face forward. Reopening the page restores the front view. Equipped-slot icons fade with the menu. It is available inside the supported game client; standalone UI preview has no substitute character. Names and IDs appear on hover. Search by name or ID; the icon buttons filter by gender, reload the catalog and reset a part. Right-click a slot to restore its game appearance, or reset the whole selection. Selected wings are restored if the game independently replaces their attachment. Each selection and the enable switch save immediately and reapply after logging in again; the feature starts disabled. The preview accepts DX9 proxy devices that share the game back buffer. The local model builder uses a temporary read view and immediately restores the real inventory references; it sends no equipment or appearance requests. Only your character on your client is targeted. The catalog is read incrementally while the tab is open; visible icons use the existing bounded cache and models stay in game resources. A client item is not necessarily sold or obtainable on the server. Local, unpublished implementation: actual model rendering, equipment changes, reconnects and visibility from a second client still need in-game verification. |
| **Pack control (current source)** | Compact settings, a centered locator with character direction, an estimated distance margin and an optional shared world contour. Right-edge anchoring, hit-anchor mode, combat retention and appearance save independently. |
| **Appearance & languages** | Compact mint panel, adjustable scale and backgrounds, English by default and Russian. Fonts and branding are embedded; settings save automatically. |
| **Viewed shops (current source)** | Enable **Mark viewed shops** in Settings to turn a shop's sign green after opening its items. Marks follow the seller and shop name through camera turns, distance and visits to other shops. A different name or a closure confirmed by the client starts fresh. FTools also recognizes signs drawn through FENB's Direct3D 9 proxy. The circular arrow next to the checkbox clears all marks immediately. Auto-reset runs every 30 minutes by default and accepts 1–1,440 minutes. Marks are scoped to the current character and world. |
| **Panel updates** | Check GitHub Releases, download and verify an update, then apply it after the game exits. The previous DLL pair is retained for rollback. Settings, language, history and checkpoints stay in place. |

## Installation

**Requirements:** Windows and the supported **32-bit DirectX 9 Homesickness Flyff client** (`Neuz.exe`). No installer is needed.

1. **Close the game.** Download **`FTools-tN-win32.zip`** from the [latest release](https://github.com/d3ede/ftools/releases/latest).
2. Extract **`FTools.dll`**, **`version.dll`**, **`INSTALL.txt`**, **`LICENSE`** and the **`licenses/`** folder beside **`Neuz.exe`**. Keep both DLLs from the same release.
3. Launch the game normally and **enter the world**. FTools waits through login and character selection.
4. Press **F10** to open the panel. Choose **Start farming** to begin a session, then pause/resume or finish it whenever needed.

**Do not overwrite another tool's `version.dll`.** Keep FENB's `d3d9.dll`, configuration and profiles unchanged. FTools is a separate toolkit. Copying only `FTools.dll` does not enable automatic startup.

Use **Settings → Hide game loot popups** to hide new on-screen item and penya pickup messages in both floating-text and center-notice modes. They are visible by default and the preference is saved. Game chat, warnings, the FTools loot feed and statistics are preserved.

Enable **Settings → Online gift notification** in-game. FTools plays one sound when the game confirms that the online gift is ready. The outline stays on the visible gift icon until the gift is collected. The setting is off by default and is saved.

Enable **Settings → Chat timestamps** to prefix game chat messages with their local arrival time as `[HH:MM]`, without seconds. The setting is off by default and is saved. Toggling it updates retained messages whose arrival was observed by FTools; earlier messages with no recorded time remain unchanged. Native chat colors and filtering are preserved.

Item icons load from the game's `Item/` resources as loot entries and item rows come into view. The bounded texture cache replaces older images as needed, so new items can still display their icons during long sessions. Temporary loading failures retry at most once per second while the item is visible. Missing or unsupported files show a placeholder.

Choose **Settings → Language** to change language. Enable or hide widgets under **Overlays**, then use **Arrange overlays** to position them. Changes save automatically. The archive's [INSTALL.txt](INSTALL.txt) contains short English and Russian instructions.

The current source adds **Pack control → Enable pack control**, off by default and independent of farm sessions. The switch sits beside its label. Up to 64 observed mobs are collected from your attack events, incoming attacks and explicit native attack destinations. Only confirmed damaging hits establish a distance anchor; other observations appear as amber hollow marks with an unknown-anchor count. Incoming attacks keep targets alive. The default anchor is the first damaging hit; last-hit mode remains optional. Brief read gaps have a two-second grace period, and queue loss preserves surviving observations while marking data incomplete. Optional departure detection removes mobs only after sustained motion away from you and toward their anchor without recent incoming attacks or a native pursuit destination. This movement heuristic can be disabled under **View and position**. Death, confirmed identity/world changes, prolonged disappearance and idle expiry also remove targets. The count is observed combat targets, not a complete server aggro list.

The passive locator has no outer frame. Its title, mob count and margin bar use the same width as the circular radar; a footer shows distance to the limiting mob or a short data-status message. Character facing follows the model’s forward direction on fixed world axes. Size, opacity and placement live in **View and position**; right-edge anchoring follows resolution changes. **World boundary** is a thin edge with soft glints and a short fade toward the inside of the area, rendered in the native 3D world pass before the interface. It samples ground across the drawing and uses scene depth, so opaque terrain and objects can cover it. The edge also draws when the world finishes with translucent effects that leave depth writes off. Its color follows the estimated margin from green through amber to red. **View and position** contains width in game units, glow and pulse controls. Pulse makes the glints move along the edge when interface animation is enabled. Missing heights leave gaps, and incomplete observations suppress the effect. Unsupported world passes show a status instead of an on-screen fallback. Bridges and roofs are not sampled. These are distance estimates: 120 units is an editable, unverified reference, and positive values do not guarantee server aggro. The changes remain local and unpublished; the latest fixes still need live validation. See [pulling details](docs/PULLING.md).

**Manual update:** close the game and replace both FTools DLLs and notices with files from the new release. Keep `%LOCALAPPDATA%/FTools/` intact.

**Uninstalling:** close the game and remove FTools' `FTools.dll` and `version.dll`. Saved data can be kept for later. Leave other tools' files in place.

## Hotkeys

| Shortcut or control | Action |
| --- | --- |
| **F10** | Open or close the panel. While arranging overlays, cancel the draft and return to the panel. |
| **Esc** | Close an update dialog; otherwise close the panel. In placement mode, save positions and return to the panel. |
| **Alt + drag** | Move an overlay. Hold Alt to interact with overlay details. |
| **Overlay arrow** | Collapse or expand a widget with an ordinary click. |
| **Clock pause/play button** | Pause or resume the active farm session with one click, without Alt. |
| **Enter / =** | Calculate in the calculator. Backspace removes a character/selection; its C button clears the expression. |

**WASD and Space remain available** while the panel is open, except when editing a text or numeric field. Opening the panel alone does not enable overlay dragging.

Placement **Save** and Esc save draft positions; **Cancel** and F10 discard them. The placement toolbar's **Reset positions** still needs Save. **Reset positions** in the main Overlays page immediately saves defaults and restores automatic stacking. **Settings → Reset window size**, or double-clicking the title, restores and centers the panel.

## Updates and recovery

Open **Settings → Updates**, or click the **version at the lower-left of the panel**. Choose **Check for updates**. Enable **Check automatically** for one check when opening the panel during each game run; it is off by default. Downloading always requires your choice.

Choose **Download update** when a newer version is available. FTools checks the archive size, SHA-256 and payload before asking you to exit. Use **Close game to apply**, or exit normally. **Wait for the completion message before launching again.** Updates need Internet access, Windows PowerShell 5.1 or later, and write access to the game folder. Files are replaced only after exit.

**Restore previous version** schedules rollback after exit. Replacement errors restore the saved pair automatically where possible. If interrupted, close the game and follow the [recovery instructions](docs/UPDATES.md#recovery). Do not delete `FTools-update/` while an operation or recovery is pending. Manual updates remain available.

## Compatibility and saved data

FTools discovers the supported **32-bit Homesickness client ABI** from unique instruction signatures and validated code/data references. A changed executable hash, file size or resource section alone no longer blocks startup; compatible code/data may move. Missing or ambiguous signatures and inconsistent references reject the connection before gameplay hooks are installed. Changes to native structures or packet formats may still require an FTools update. Native startup, F10 and overlays were confirmed on the original client; the newer local client passes offline discovery, but live operation on it and broader compatibility with FENB remain unverified. Server permission for this implementation has not been established.

FTools reads known client fields and temporarily hooks native event handlers. It does not intercept network traffic, automate gameplay or bypass anti-cheat. A connected DLL remains loaded until game exit.

Settings live in **`%LOCALAPPDATA%/FTools/settings.ini`**. Finished sessions use `history.tsv`; active native sessions use `active-<character-id>.tsv` checkpoints beside it. They save periodically and at manual boundaries. A crash resumes from the last successful snapshot; pace and ETA warm up again. Save failures appear with Retry, and unreadable existing data is preserved.

Touch and awakening totals are stored beside the settings in `touches-<character-id>.tsv` and `awakenings-<character-id>.tsv`. FTools retries failed writes while connected and reports storage errors in the corresponding tab.

Client images are read locally and are not distributed. Missing values show a dash. Retained totals after a source gap do not estimate missed events. **XP without bonuses** remains unavailable until the source supplies the necessary bonus information. See [source details](docs/SOURCES.md), [XP limits](docs/EXPERIENCE.md) and [session persistence](docs/SESSIONS.md).

## Building and contributing

FTools uses **C++20**, **Dear ImGui** and **Direct3D 9**. See [BUILD.md](docs/BUILD.md) for pinned dependencies, builds, tests and release packaging. The standalone preview uses synthetic data and is a developer tool, outside the player archive.

FTools is [MIT licensed](LICENSE). Dear ImGui, MinHook and Manrope retain their notices in `licenses/` in every release.

Found a problem? [Open an issue](https://github.com/d3ede/ftools/issues) with your FTools version, client build and steps to reproduce it. Remove character information and personal paths from attached logs or captures.
