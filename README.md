# Komegura

A native client for the [Silo](https://github.com/Silo-Server) media server,
made for [Omarchy](https://omarchy.org). It is an independent project, not made
or endorsed by the Silo project.

![Home page with Continue Watching and recently added films](docs/home.png)

The titles and posters in the screenshot are made up.

- Follows your Omarchy theme.
- Everything works from the keyboard, with `h j k l` or the arrows. Press `?`
  for the full list.
- Plays the original file through mpv, with hardware decoding where available.
  The server converts it only when you pick a lower quality or the file needs it.
- Resumes where you left off, moves on to the next episode, skips intros and
  credits when the server knows where they are.
- Sends HDR video to the screen as HDR when the screen is in HDR mode, and
  converts it for a normal screen otherwise.
- Works with media keys and Waybar (MPRIS), and keeps hypridle from locking the
  screen while something plays.

Films and series only for now. Books, music and live TV are not covered.

**The [user guide](docs/guide.md) covers signing in, finding and playing things,
HDR, mpv settings and what to do when something goes wrong.**

## The name

*Komegura* (米倉) is Japanese for a rice storehouse, from *kome* (rice) and
*kura* (storehouse). It's a granary, much like a silo, and the Japanese word is
a nod to Omarchy, whose own name plays on *omakase*.

## Install on Omarchy

Download `komegura-…-x86_64.pkg.tar.zst` from the [latest
release](https://github.com/mguffin68/komegura/releases/latest), then install it
from the folder you saved it in:

    sudo pacman -U komegura-*-x86_64.pkg.tar.zst

That also installs what it needs and adds Komegura to the app launcher. Start
it, enter your server's address and sign in. To update, do the same with a newer
release.

### From source

    git clone https://github.com/mguffin68/komegura.git
    cd komegura/packaging && makepkg -si

To build without installing, from the `komegura` folder:

    sudo pacman -S --needed cmake ninja qt6-base qt6-declarative qt6-imageformats qt6-svg qt6-wayland wayland libglvnd mpv
    cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    build/komegura

Without `qt6-imageformats` posters stay blank, because Silo sends them as WebP.

## Report a bug

Please report bugs [on GitHub](https://github.com/mguffin68/komegura/issues).
Say what you did, what happened, and which versions of Komegura, Omarchy and the
Silo server you use. Leave out your server's address and any stream links. The
guide shows [how to get a log](docs/guide.md#when-something-goes-wrong).

## Code

C++20 and Qt 6 (QML), with video drawn by libmpv.

| Path | What it does |
| --- | --- |
| `src/api.*` | Talks to the Silo server: requests, sign-in, saved session |
| `src/playback.*` | Runs one viewing: start, progress, tracks, recovery, next episode |
| `src/mpvitem.*` | The video surface |
| `src/hdr.*`, `protocols/` | The surface under the window that HDR video goes to |
| `src/mpvconfig.*` | Which mpv settings file is used, and what it may change |
| `src/theme.*`, `src/palette.*` | Reads the Omarchy theme and watches it for changes |
| `src/mpris.*` | Media keys, and keeping the screen awake |
| `qml/` | Every page and control |
| `docs/guide.md` | The user guide |
| `packaging/` | Arch package, launcher entry and icon |

Run the tests with `ctest --test-dir build`.

## Licence

Komegura is free software under the [GNU General Public License, version
3](LICENSE).
