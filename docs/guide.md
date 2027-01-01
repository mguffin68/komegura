# Komegura user guide

- [Install, update and remove](#install-update-and-remove)
- [Sign in](#sign-in)
- [Profiles, users and servers](#profiles-users-and-servers)
- [Find something to watch](#find-something-to-watch)
- [The title page](#the-title-page)
- [Play](#play)
- [HDR](#hdr)
- [mpv settings](#mpv-settings)
- [When something goes wrong](#when-something-goes-wrong)
- [All keys](#all-keys)

Everything works from the keyboard and with the mouse. The sidebar on the left
leads to every page and shows its key. In a narrow window it shows only the keys.
The bar at the bottom of each page shows the keys that matter there, and `?`
lists them all.

## Install, update and remove

Download `komegura-…-x86_64.pkg.tar.zst` from the [latest
release](https://github.com/mguffin68/komegura/releases/latest). Then, in the
folder you saved it in:

    sudo pacman -U komegura-*-x86_64.pkg.tar.zst

Komegura is now in the app launcher. If you downloaded several versions, type
the full file name instead of the `*`.

To **update**, do the same with the newer release. Your sign-in and settings
stay. `komegura --version` shows which version you have.

To **remove** it:

    sudo pacman -Rs komegura

That leaves your settings in `~/.config/komegura` and your sign-in in
`~/.local/state/komegura`. Sign out first, so that the server ends the session
too, then delete both folders if you don't want to keep them.

To open Komegura with a key, add a line to `~/.config/hypr/bindings.lua`:

    o.bind("SUPER + SHIFT + K", "Komegura", { launch = "komegura" })

## Sign in

1. Enter the address of your Silo server, such as `silo.example.com`.
2. Enter your username and password. Or choose **Use my browser instead**, and
   approve the code it shows in a browser where you are signed in to Silo.
3. Choose who is watching, if the account has more than one profile.

Komegura uses an encrypted connection unless the server is on your own network.
To reach another server without encryption, type `http://` in front of its
address. Komegura then warns you before you enter a password.

Your password is never stored. The sign-in itself is kept in
`~/.local/state/komegura/session.json`. That file is not encrypted, but only
your own account on the computer can read it.

## Profiles, users and servers

Press `P` or click your profile name in the sidebar to switch profile. A profile
with a PIN asks for it when you choose it, not each time Komegura starts.

Press `,` or click **Settings** in the sidebar for the settings page:

| Setting | What it does |
| --- | --- |
| Profile | Switches to another profile of the same user |
| User | Signs in as someone else on the same server |
| Server | Connects to another Silo server |
| HDR | When HDR video is sent to the screen as HDR, see [HDR](#hdr) |
| mpv | Shows which mpv settings file is in use |

Komegura remembers one user and one server at a time. When you switch, the old
sign-in stays until the new one works, so `Esc` takes you back safely.

## Find something to watch

**Home** (`0`) shows what you were watching and what is new.

**Libraries** are on `1` to `9`, in the order shown in the sidebar. In a library:

- `s` changes the order: title, recently added, newest, highest rated.
- `f` filters by genre, by decade or year, and by what you haven't watched.
- `u` shows only what you haven't watched, and again shows everything.

The active filters are listed beside the library's name. **Clear filters** in
the `f` menu removes them.

**Search** (`/`) looks through all films and series as you type. Press `Enter`
or the down arrow to move to the results.

**Watchlist** (`w`) holds what you saved for later with `a` on a title page.

Posters show a ✓ for what you have watched, how many episodes of a series are
left, and the quality of the file.

Books, music and live TV are not covered.

## The title page

`Enter` plays from where you left off, and `r` from the start. `v` chooses
between versions when the server has more than one file. `a` adds the title to
your watchlist and `f` to your favorites.

The row of pictures shows the **cast and crew** with their roles and jobs,
starting with the director and the writer. The down arrow or `j` leads there,
past the episodes in a series, and `h` and `l` or the mouse wheel move along it.
A short window leaves the row out.

To mark something as watched, or as unwatched again:

| What | Key | Mouse |
| --- | --- | --- |
| A film, or a whole series | `m` with the buttons at the top selected | The **Mark watched** or **Mark series watched** button |
| One season | `M` | **Mark season watched**, beside the seasons |
| One episode | `m` with the episode selected | The box at the end of its row |

In a series, `h` and `l` change the season while an episode is selected.

## Play

Move the mouse or press a key to see the title, the time and the controls. `Space`
pauses, `q` stops, and `f` or a double click switches full screen.

- **Moving around:** `h` and `l` go 10 seconds back or ahead, `H` and `L` one
  minute. `0` to `9` jump to that tenth of the film, so `5` is the middle.
- **Volume:** `j` and `k`, or the mouse wheel. `m` mutes.
- **Subtitles** (`s`) and **audio** (`a`): choose a track from the list.
- **Quality** (`v`): the original file, or a smaller one that the server
  converts, for a slow connection.
- **Intro and credits:** `i` skips them when the server knows where they are.
- **Next episode:** starts by itself at the end, or right away with `n`.
- **Speed:** `[` and `]`, and `=` for normal.
- **Subtitles out of step:** `z` shows them earlier and `Z` later, a tenth of a
  second at a time.
- **Sound out of step:** `x` plays it earlier and `X` later.

Speed stays the same for the next episode. The two delays go back to normal,
because they usually belong to one file.

Media keys and Waybar work too, and the screen doesn't lock while something
plays.

## HDR

Komegura can send HDR10 and HLG video to the screen as HDR. That needs a screen
that supports HDR, and a desktop with colour management, such as Hyprland. On
other setups, HDR video is converted to look right on a normal screen.

HDR also has to be **turned on for the screen**, which it isn't by default in
Omarchy. [Hyprland's page on
colours](https://wiki.hypr.land/configuring/core/monitors/colors/) explains how.
In Omarchy, monitor settings go in `~/.config/hypr/monitors.lua`.

The HDR row on the settings page has three choices:

- **When the screen is in HDR mode**, which is the normal choice.
- **Always sent as HDR.** The desktop then converts it for a normal screen.
- **Always converted**, if you prefer how that looks.

While a film plays, the controls show `HDR` when it is being sent as HDR. Dolby
Vision itself is not supported.

## mpv settings

Komegura plays video with mpv, and uses your regular `~/.config/mpv/mpv.conf` for
picture, sound and subtitles. To give it settings of its own, put them in
`~/.config/komegura/mpv.conf`. That file is then used **instead of** the regular
one. For example:

    hwdec=no
    scale=ewa_lanczossharp
    sub-font-size=48

Changes apply the next time Komegura starts.

Some options are ignored:

| Ignored | Why |
| --- | --- |
| `vo`, `osc`, `osd-level`, key bindings, `force-window`, `terminal` | Komegura draws the picture and the controls itself |
| `keep-open`, `loop-file`, `loop-playlist`, `end`, `length`, `save-position-on-quit` | The next episode and your place in a film come from Silo |
| `sid`, `secondary-sid`, `sub-auto`, `sub-visibility` | Subtitles are chosen from Silo's list |

A few more are ignored in the regular file, but work in Komegura's own:
`tls-verify`, `load-unsafe-playlists`, `ytdl`, `log-file`, `input-ipc-server` and
`scripts`. mpv scripts expect mpv's own window and keys, so most won't work here.

## When something goes wrong

**Posters stay blank.** Install `qt6-imageformats`. The package does this for
you, but a build from source doesn't.

**The server can't be reached.** Check that its address opens in a browser on the
same computer. If the server has no encryption and is not on your own network,
type `http://` in front of the address.

**Video stutters.** Press `v` during playback and choose a lower quality. The
controls show `GPU decoding` when the graphics card does the work.

**The picture is wrong or black.** Check whether an option in your mpv settings
causes it: put an empty file at `~/.config/komegura/mpv.conf` and start Komegura
again. For HDR video, also try **Always converted** in the settings.

**Something else.** Start Komegura from a terminal to see its messages. This also
writes mpv's log to a file that only you can read:

    KOMEGURA_MPV_LOG=~/komegura.log komegura

Please [report the problem on
GitHub](https://github.com/mguffin68/komegura/issues). Say what you did, what
happened, and which versions of Komegura, Omarchy and the Silo server you use.
**Remove your server's address and all links from the log first.** The links let
others play from your server for about a day.

## All keys

| Where | Keys |
| --- | --- |
| Everywhere | `h j k l` or arrows to move, `Enter` to open, `Esc` to go back, `/` search, `0` home, `1` to `9` libraries, `w` watchlist, `P` switch profile, `,` settings, `Ctrl R` reload, `Ctrl Q` quit |
| Library | `s` sort, `f` filter by genre, year or unwatched, `u` unwatched only |
| Title page | `r` play from the start, `m` series, film or selected episode watched, `M` season watched, `a` watchlist, `f` favorite, `v` version |
| Player | `Space` pause, `h l` 10 seconds, `H L` 1 minute, `j k` volume, `m` mute, `s` subtitles, `a` audio, `v` quality, `i` skip intro or credits, `n` next episode, `[ ]` slower or faster, `=` normal speed, `z Z` subtitles earlier or later, `x X` sound earlier or later, `f` full screen, `q` stop |
