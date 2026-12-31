# Interfaz

A game launcher for [goodluckOS](https://github.com/CodeZombie/goodluckOS) (GA36-MB / R36S clones with an Allwinner A33) with eight visual styles to pick from. It lives entirely on the HOME partition, and Puppy stays one step away.

*Español: las instrucciones completas están en [paquete/LEEME.txt](paquete/LEEME.txt).*

| | |
|---|---|
| ![Steam-like style](capturas/steam.png) | ![DS-like style](capturas/ds.png) |
| ![Switch-like style](capturas/sw.png) | ![Wii-like style](capturas/wii.png) |
| ![PlayStation-like style](capturas/ps.png) | ![Xbox 360-like style](capturas/x360.png) |
| ![Classic Xbox-like style](capturas/xbox.png) | ![Xbox Series-like style](capturas/series.png) |
| ![Style picker](capturas/selector.png) | ![Language picker](capturas/idiomas.png) |
| ![Consoles view](capturas/consolas.png) | ![Search](capturas/buscar.png) |
| ![Settings in Japanese](capturas/ajustes-ja.png) | |

## Features

- Eight styles, switched at any time with **SELECT + X**. The last option is the original Puppy.
- Menus in English, Spanish, Portuguese, Chinese (Simplified), Japanese and Russian. You pick one on the first start and can change it later in Settings. Game names and descriptions stay as they are on the card.
- Shows the same games as Puppy: `.puppy` entries, ROM folders, ports, installed apps and the TF-2 card. Games are opened through `appctl`, exactly as Puppy does.
- **Consoles**: one entry per system that has games, each with its own drawing. Inside, the last games you opened come first.
- **Search** with **SELECT**: an on-screen keyboard that looks through every port, app and ROM as you type, ignoring accents, hyphens and apostrophes.
- Favorites, recents, a list with all ports and apps, and launch-on-boot.
- Rereads the library by itself when files change. If the card can't be read, it keeps the last good list.
- Never waits for the card: reading the library, saving, covers, volume and launching all run in the background, so a slow SD card shows a small spinner instead of a frozen menu.
- Nothing is redrawn while idle.
- Falls back to Puppy if it is missing, crashes three times in a row or doesn't draw anything within 20 seconds.
- If the menu hangs for 12 seconds, it writes where it got stuck to `.config/interfaz/congelado.log` and closes itself, so goodluckOS opens it again. Shorter stalls (over 0.4 seconds) are noted in `.config/interfaz/tirones.log`; please attach both files if you report one.
- Optional artwork per game (the package includes none; see `LEEME.txt`).

## Install

There are two ways: as an app, opened from Puppy, or in place of Puppy.

### As an app (goodluckOS 0.2.1 or later)

1. Download the `-app` zip from [Releases](../../releases/latest) and copy it, still zipped, into the `apps` folder of HOME.
2. Open **App Installer** on the console and install it.
3. Open **Interfaz** in the Apps row. Games come back to it, and **START + SELECT** in its menu goes back to Puppy.

Puppy still opens when the console starts. To start in Interfaz, press SELECT on it in Puppy (autolaunch). Uninstalling it from App Installer leaves Puppy as it was.

### In place of Puppy

1. Turn the console off and put its card (TF-1) in a computer.
2. Download the zip from [Releases](../../releases/latest) and extract it into the root of the HOME partition, including the hidden `.local` folder. The only existing file it replaces is `.local/launcher.sh`, and a copy of the original comes along as `.local/launcher.puppy.sh`.
3. Put the card back and turn the console on. Pick a language and a style.

**Going back to Puppy:** choose "Puppy (original)" in the style picker, hold L2 + R2 while the menu loads (one time only), or create an empty file called `usar_puppy.txt` in the root of HOME. To uninstall, copy `.local/launcher.puppy.sh` over `.local/launcher.sh`.

## Tested on

One GA36-MB V1.2 (A33) with goodluckOS 0.2.1. Reports from other units are welcome.

## Credits

- [Maicon Alves (@alvesmaicon)](https://github.com/alvesmaicon) made the **Xbox Series style** and the **App Installer package**, and fixed how square covers with transparency are drawn.
- [CodeZombie](https://github.com/CodeZombie) makes goodluckOS and Puppy.

## Translations

All the text is in one table, [src/idiomas.cpp](src/idiomas.cpp), one column per language. The translations haven't been reviewed by native speakers yet; corrections are welcome as an issue or a pull request.

## Build

```sh
podman build -t interfaz-build contenedor     # or docker
podman run --rm -v "$PWD":/w -w /w interfaz-build make
./empaqueta.sh                                 # leaves the files for HOME in paquete/ and the app in build/app/
```

It is C++17 with SDL2, SDL2_image and SDL2_ttf, and uses the libraries and fonts that goodluckOS already ships.

The Xbox Series-like style plays the selected game's video in the background, once and without sound, when there is one in `roms/<system>/media/videos/<ROM name>.mp4` (where goodluckOS's Scraper app saves them) or `roms/<system>/videos/<ROM name>.mp4`. Native games have no ROM folder, so theirs is the one the Scraper leaves in `ports/media/videos/<name>.mp4`, and in every style their picture is the one in `ports/media/images`, or else their own icon. It needs an `ffmpeg` next to the program, or in the system; without it the picture stays. `./ffmpeg.sh`, run in the same container before `empaqueta.sh`, builds a small one. Settings > Animated background turns the videos off.

## License

MIT, see [LICENSE](LICENSE).

The styles are original drawings inspired by the menus of those consoles. They contain no logos, fonts, images or sounds from them. This project is not affiliated with Sony, Nintendo, Microsoft or Valve; the names belong to their owners. The screenshots show placeholder entries for free software; those games are not included.
