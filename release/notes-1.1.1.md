# Mega Man 7 Recomp v1.1.1 — RecompLauncher support

The downloads now carry a RecompLauncher profile, so RecompLauncher can set the game up from your ROM and start it without the game's own launcher window. The game itself is unchanged from v1.1.0.

- **Easy Setup:** RecompLauncher asks for your Mega Man 7 (USA) ROM, checks it and builds the game with the tools in the download. A ROM from another region is refused with the reason.
- **Settings on the game's page:** Widescreen, Aspect ratio, HUD anchoring and Window mode. Widescreen stays off until you turn it on.
- **Save backups:** RecompLauncher can back up your save states, settings and key bindings.
- **Download names:** the files are now `Mega-Man-7-Recomp-v1.1.1-Windows-x64.zip` and `Mega-Man-7-Recomp-v1.1.1-Linux-x64.zip`.
- **Documentation:** the [player guide](https://github.com/desmou/MM7Recomp/blob/v1.1.1/README.md) is reorganized, and credits are in [THIRD_PARTY.md](https://github.com/desmou/MM7Recomp/blob/v1.1.1/THIRD_PARTY.md).

**Updating.** Unzip the new release into a new folder and set it up with your ROM. To keep your settings and save states, copy `build/config.ini`, `build/keybinds.ini` and the `build/saves` folder from the old folder into the new one after setup. For RecompLauncher, unpack the Windows x64 ZIP, enable **Settings → Developers → Developer tools**, choose **Add a build** and select the unpacked folder.

RecompLauncher setup has been tested by running its setup and start steps directly on Windows. It has not yet been tested inside RecompLauncher or on Linux. [Player guide and known limitations](https://github.com/desmou/MM7Recomp/blob/v1.1.1/README.md#known-limitations)
