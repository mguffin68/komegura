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
- Works with media keys and Waybar (MPRIS), and keeps hypridle from locking the
  screen while something plays.

Films and series only for now. Books, music and live TV are not covered. HDR
video is tone-mapped to the screen rather than sent as HDR.

## The name

*Komegura* (米倉) is Japanese for a rice storehouse, from *kome* (rice) and
*kura* (storehouse). It's a granary, much like a silo, and the Japanese word is
a nod to Omarchy, whose own name plays on *omakase*.

## Install on Omarchy

Download `komegura-…-x86_64.pkg.tar.zst` from the [latest
release](https://github.com/mguffin68/komegura/releases/latest), then install it
from the folder you saved it in:

    sudo pacman -U komegura-*-x86_64.pkg.tar.zst

That also installs what it needs and adds Komegura to the app launcher. To
update, do the same with a newer release.

### From source

    git clone https://github.com/mguffin68/komegura.git
    cd komegura/packaging && makepkg -si

To build without installing, from the `komegura` folder:

    sudo pacman -S --needed cmake ninja qt6-base qt6-declarative qt6-imageformats qt6-svg qt6-wayland mpv
    cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    build/komegura

Without `qt6-imageformats` posters stay blank, because Silo sends them as WebP.

## Sign in

Enter your server's address, then your username and password, or choose **Use my
browser instead** to approve the sign-in from a browser where you are already
signed in to Silo.

Komegura uses an encrypted connection unless the server is on your own network.
To reach another server without encryption, type `http://` in front of its
address.

The password is never stored. The sign-in tokens are kept unencrypted in
`~/.local/state/komegura/session.json`, readable only by you. Signing out
removes them and ends the session on the server. If the server can't be reached,
Komegura says so and keeps trying while it is open.

## Settings

Click your profile name at the top right, or press `,`, to switch profile or user,
change server or sign out. You stay signed in until the new user or server works.
Komegura remembers one server and one user at a time.

Komegura uses your regular mpv settings, `~/.config/mpv/mpv.conf`, for picture,
sound and subtitles. Options that would break the built-in player, weaken its
security or start mpv scripts are ignored.

To give Komegura settings of its own, put them in
`~/.config/komegura/mpv.conf`, in mpv's format. It is then used instead of the
regular file. The settings page shows which one is in use. For example:

    hwdec=no
    scale=ewa_lanczossharp

To open Komegura with a key, add a line to `~/.config/hypr/bindings.lua`:

    o.bind("SUPER + SHIFT + K", "Komegura", { launch = "komegura" })

## When something goes wrong

`KOMEGURA_MPV_LOG=~/komegura.log komegura` writes mpv's log, readable only by you.
The log contains
stream links that stay usable for about a day, so remove those before sharing it.

## Report a bug

Please report bugs [on GitHub](https://github.com/mguffin68/komegura/issues).
Say what you did, what happened, and which versions of Komegura, Omarchy and the
Silo server you use. Leave out your server's address and any stream links.

## Keys

| Where | Keys |
| --- | --- |
| Everywhere | `h j k l` or arrows to move, `Enter` to open, `Esc` to go back, `/` search, `0` home, `1` to `9` libraries, `w` watchlist, `P` switch profile, `,` settings, `Ctrl R` reload, `Ctrl Q` quit |
| Library | `s` sort, `f` filter by genre, year or unwatched, `u` unwatched only |
| Title page | `r` play from the start, `m` series, film or selected episode watched, `M` season watched, `a` watchlist, `f` favorite, `v` version |
| Player | `Space` pause, `h l` 10 seconds, `H L` 1 minute, `j k` volume, `m` mute, `s` subtitles, `a` audio, `v` quality, `i` skip intro or credits, `n` next episode, `[ ]` slower or faster, `=` normal speed, `z Z` subtitles earlier or later, `x X` sound earlier or later, `f` full screen, `q` stop |

## Code

C++20 and Qt 6 (QML), with video drawn by libmpv.

| Path | What it does |
| --- | --- |
| `src/api.*` | Talks to the Silo server: requests, sign-in, saved session |
| `src/playback.*` | Runs one viewing: start, progress, tracks, recovery, next episode |
| `src/mpvitem.*` | The video surface |
| `src/mpvconfig.*` | Which mpv settings file is used, and what it may change |
| `src/theme.*`, `src/palette.*` | Reads the Omarchy theme and watches it for changes |
| `src/mpris.*` | Media keys, and keeping the screen awake |
| `qml/` | Every page and control |
| `packaging/` | Arch package, launcher entry and icon |

Run the tests with `ctest --test-dir build`.

## Licence

Komegura is free software under the [GNU General Public License, version
3](LICENSE).
