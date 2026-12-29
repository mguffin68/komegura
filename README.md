# Komegura

A native client for the [Silo](https://github.com/Silo-Server) media server,
made for [Omarchy](https://omarchy.org). It is an independent project, not made
or endorsed by the Silo project.

- Takes its colours, font and corner rounding from the current Omarchy theme,
  and changes with it while running.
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

## Install on Omarchy

    cd packaging && makepkg -si

That installs the dependencies, builds, and adds Komegura to the app launcher.
To build without installing:

    sudo pacman -S --needed cmake ninja qt6-base qt6-declarative qt6-imageformats qt6-svg qt6-wayland mpv
    cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    build/komegura

Without `qt6-imageformats` posters stay blank, because Silo sends them as WebP.

## Sign in

Enter your server's address, then your username and password, or choose **Use my
browser instead** to approve the sign-in from a browser where you are already
signed in to Silo.

The password is never stored. The sign-in tokens are kept unencrypted in
`~/.local/state/komegura/session.json`, readable only by you. Signing out
removes them.

## Settings

Picture and sound options go in `~/.config/komegura/mpv.conf`, in mpv's own
format. For example:

    hwdec=no
    scale=ewa_lanczossharp

To open Komegura with a key, add a line to `~/.config/hypr/bindings.lua`:

    o.bind("SUPER + SHIFT + K", "Komegura", { launch = "komegura" })

## When something goes wrong

`KOMEGURA_MPV_LOG=/tmp/komegura.log komegura` writes mpv's log. The log contains
stream links that stay usable for about a day, so remove those before sharing it.
