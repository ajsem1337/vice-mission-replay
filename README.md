# Mission & Moments Replay for PengVIn

![Made with AI](https://raw.githubusercontent.com/ajsem1337/ajsem1337/main/assets/made-with-ai.svg)
[![CI](https://img.shields.io/github/actions/workflow/status/ajsem1337/vice-mission-replay/ci.yml?branch=main&style=for-the-badge&logo=githubactions&logoColor=F2C9DC&label=CI&labelColor=161B22)](https://github.com/ajsem1337/vice-mission-replay/actions/workflows/ci.yml)

Replay finished GTA VI story missions, from the start or from a chosen part, in [PengVIn](https://git.gtahub.st/joshdude/PengVIn) on Linux.

## Features

- Replay menu with finished story and side missions, their parts, recaps and favorites.
- Start from the beginning or jump to any part of a mission.
- Saves and achievements are kept before a replay and put back after it, also after a crash.
- The REPLAY MODE text can sit in any corner or be hidden.
- Keyboard and controller support.

## Compatibility

- GTA VI build 1.0.2.1
- PengVIn 0.3.0 with mod ABI 1.4, Linux x86-64

ViceHook is not required.

## Installation

1. In PengVIn's mod browser, open **Sources**, add `https://github.com/ajsem1337/vice-mission-replay` and install **Mission & Moments Replay**. Or download `mission-replay-pengvin.zip` from the [latest release](https://github.com/ajsem1337/vice-mission-replay/releases/latest) and unpack it into PengVIn's `mods` directory.
2. Make the mission lists from your own copy of the game. This needs Python 3 and [vicerpf](https://github.com/0x000NULL/vicerpf) 0.3.3:

   ```sh
   python3 mods/mission-replay/tools/get_lists.py --game "/path/to/GTA VI" --vicerpf /path/to/vicerpf
   ```

3. Enable **Mission & Moments Replay** in PengVIn's mod list.

## Usage

1. Save by hand in a new slot.
2. Press **F5** or **LB + left stick**, then choose a mission and a part.
3. Do not save during the replay.
4. Load your manual save when you are done, then wait for "The autosave is your real story again".

Hide or move the REPLAY MODE text under **Settings → Replay text**.

## Original project

A fork of [Mission & Moments Replay](https://github.com/bwcon/vice-mission-replay) by Wozman (bwcon), which runs on Windows with ViceHook. This fork adds the native PengVIn port in [`pengvin`](pengvin) and the option to hide the text. Licensed under [GPL-3.0](LICENSE), with credits in [THIRD_PARTY.md](THIRD_PARTY.md).

---

<p align="center"><sub>Built by <a href="https://github.com/ajsem1337">ajsem</a> with AI assistance.</sub></p>
