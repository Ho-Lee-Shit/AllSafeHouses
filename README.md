# All Safe Houses

[**Download**](https://github.com/Ho-Lee-Shit/AllSafeHouses/releases/latest) · [Install](#install) · [Save Fixer](#save-fixer) · [Credits](#credits)

All five story safehouses stay usable, with their interiors and access repaired. The mod runs automatically when you load a save.

All Safe Houses is a modified version of [Home Sweet Home](https://github.com/sjackp/Home-Sweet-Home) by sjackp. That mod restores Jason's house after Chapter 1, inside and out. All credit for that work goes to sjackp. I added the other four safehouses.

Use it for educational purposes only. Have fun with it, and try not to think too hard about the property laws in Leonida.

## What you get

- Jason's house
- Port Gellhorn motel
- Bayside Apartment
- The unnamed story safehouse
- Billionaire penthouse

Jason's house is sjackp's work. The other four are mine. If one of mine breaks, that is my problem. If Jason's house breaks, ask sjackp.

## New in 0.2.3

- Bayside Apartment: the entrance doors unlock.
- Starlet Motel: the boarded windows are removed and the entrance and reception doors unlock.
- Y Hotel: the suite doors unlock and the lift reaches Room 701.

## Requirements

- GTA VI Xbox build 1.0.2.1 on Windows
- A larp based fork
- [ViceHook](https://github.com/0x000NULL/vicehook). Most forks already include it in the mods folder.

## Install

1. Close the game.
2. Open the mods folder for your fork.
3. Copy `AllSafeHouses.asi` and `AllSafeHouses.early.ini` into it.
4. If ViceHook is not already there, put `ViceHook.dll` in the mods folder beside the ASI. It has to go in mods, not plugins, or ViceHook will ignore the ASI.
5. Start the game and load a save.

## Controls

- `Ctrl+Shift+F8` toggles the house fix when you are near Jason's house.
- `Ctrl+Shift+F11` turns the mod off for the session.

You do not need the shortcuts for normal play.

## Save behavior

The safehouses are restored each time you load the save. They are not stored as permanent property ownership.

Saving while the mod is active can leave extra safehouse icons on that save after you remove the mod. Loading again does not clear them. If this happens, use the Save Fixer below.

## Save Fixer

The Save Fixer is a separate download named `AllSafeHousesSaveFixer.exe`.

The tool works offline while the game is closed. Use it only after you remove All Safe Houses from your mods folder.

1. Save the game while the mod is active. Close the game.
2. Remove `AllSafeHouses.asi` and `AllSafeHouses.early.ini` from the mods folder.
3. Run `AllSafeHousesSaveFixer.exe`.
4. Select your profile data folder, for example `data\7952987A`. The fixer finds every save under its `saves` folder. You can also select the `saves` folder, an account folder, or a save folder inside it. For larp based installs the saves are under `data\<profile>\saves\<user>\<slot>`. For LMB they are inside the runner's root folder in the data folder. Check your runner's readme for the save location.
5. Tick one or more of the listed saves. You can fix several saves in one run.
6. Choose the story step for each save you ticked.
7. Click `Back up folder and fix selected saves`.
8. Start the game without the mod and load the repaired save. Check the map.

The fixer makes a full backup of every affected save folder before changing anything. Backups are stored under `%LOCALAPPDATA%\AllSafeHousesSaveFixer\backups`.

If the fixer cannot find the game executable automatically, it asks you to select `game_scarlett_master.exe`. Choose the file in your game folder, not the launcher.

### Which chapter do I choose?

Choose the story step you had reached. Do not choose based on the icons on the map, because an affected save can show extra safehouse icons.

| Fixer choice | Story step |
| --- | --- |
| 1 | Chapter 1, Jason's house |
| 2 | Chapter 2, Starlet Motel |
| 3 | Chapter 3, Bayside Apartment |
| 4 | Chapter 4, Y Hotel |
| 5 | Chapter 5, Pegassi Residences penthouse |
| 6 | Endgame, Pegassi Residences penthouse |

The repaired save needs the right choice for its own story step. If you choose the wrong chapter, restore the backup the fixer made.

## Known issues

- Saving with the mod active can leave extra safehouse icons on that save after the mod is removed. Use the Save Fixer to clear them.
- Lucia cannot use the bed or stash at Jason's house. Jason can.
- The hotel on the outskirts, not the one in VC, shows a disturbance 24/7 on the main big map.
- When an unowned safehouse is granted, the player's personal car is moved to another residence. It disappears from its parking spot and the map still shows it at the new residence. If the game loads the player in that car, the player is teleported with it when it moves.

## Remove

Close the game. Delete `AllSafeHouses.asi` and `AllSafeHouses.early.ini` from the mods folder, then load your save again. The extra houses are no longer restored by the mod.

If extra safehouse icons remain on the map, close the game and run the Save Fixer on that save.

## Compatibility

Tested on build 1.0.2.1 with an Xbox exported endgame save and [ViceHook](https://github.com/0x000NULL/vicehook). Most larp based forks should work.

Saves before Chapter 5, missions and cutscenes, controllers and other game versions are not fully tested. Other safehouse mods may conflict.

## Credits

All credit for restoring Jason's house goes to sjackp:
https://github.com/sjackp/Home-Sweet-Home

Home Sweet Home 0.4.1 and later changed its license. This project uses the MIT licensed 0.4.0 and earlier work. The full MIT license is in [LICENSE](LICENSE). The four extra safehouses are my work.

ViceHook is its own project. Credit for ViceHook goes to its authors:
https://github.com/0x000NULL/vicehook

The Save Fixer uses save format handling from Save Garage. Based on Save Garage by NotHGM (https://github.com/NotHGM/save-garage). The Save Fixer is a separate modified tool and is not the official Save Garage. Save Garage is GPL-3.0. Its license and notice are in `save-fixer\licenses`.

The save packer helper is based on the GPL-3.0 `jh-savepack` source from the Starlet Motel Safehouse repository by PatchLabs.

See [THIRD_PARTY.txt](THIRD_PARTY.txt) for third party license details.

Have fun. This is for educational purposes only.
