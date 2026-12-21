# All Safe Houses

I hated that Crime City Game 6 took your houses away at the end of the game. All five safehouses are in there, and the story still hands you one at a time like a landlord with trust issues. So I put them back.

All Safe Houses is a modified version of [Home Sweet Home](https://github.com/sjackp/Home-Sweet-Home) by sjackp. That mod restores Jason's house after Chapter 1, inside and out. All credit for that work goes to sjackp. I added the other four safehouses.

Use it for educational purposes only. Have fun with it, and try not to think too hard about the property laws in Leonida.

## What you get

- Jason's house
- Port Gellhorn motel
- Bayside Apartment
- The unnamed story safehouse
- Billionaire penthouse

Jason's house is sjackp's work. The other four are mine. If one of mine breaks, that is my problem. If Jason's house breaks, ask sjackp.

Load a save and the mod runs. There is no menu to open and nothing to configure. The only controls are the two house toggles below.

## Install

1. Close the game. Moving files while it runs tends to end badly.
2. Open the mods folder for your larp based fork.
3. Put `AllSafeHouses.asi` and `AllSafeHouses.early.ini` in there.
4. You need ViceHook. Most forks ship `ViceHook.dll` in the mods folder. If yours does not, grab it from [ViceHook](https://github.com/0x000NULL/vicehook) and put it beside the ASI. It has to go in mods, not plugins, or ViceHook will ignore the ASI. This is the part people get wrong.
5. Launch the game and load a save.

## Use

- `Ctrl+Shift+F8` toggles the house fix when you are near Jason's house.
- `Ctrl+Shift+F11` switches the mod off for the session.

If you only want the safehouses, you can leave those alone. They apply when the save loads.

## Save behavior

The houses are added when the save loads. The save file stays untouched. Remove the mod, load again, and the extra houses are gone.

## Known issues

- Lucia cannot use the bed or stash at Jason's house. Jason can. I have not fixed that one.
- The hotel on the outskirts, not the one in VC, shows there is a disturbance 24/7.
- When an unowned safehouse is granted, the player's personal car is moved to another residence. It disappears from its parking spot and the map still shows it at the new residence. If the game loads the player in that car, the player is teleported with it when it moves. I have not fixed that one.

## Remove

Delete `AllSafeHouses.asi` and `AllSafeHouses.early.ini` from the mods folder, then load your save again.

## Tested

- Build 1.0.2.1
- Most larp based forks should work
- Tested with [ViceHook](https://github.com/0x000NULL/vicehook)
- Tested on a save game exported from Xbox console after beating the main story

## Untested

- Saves before Chapter 5
- Missions and cutscenes
- Other house or safehouse mods
- The Ctrl hotkeys
- Saving while inside the restored house
- Loading again after removing the mod
- Turning the mod on after a save is already loaded
- Controllers
- Other game versions
- Long sessions and many saves

## Source

The source is in `source`. It is the same code used for the released ASI. Open a Visual Studio Developer Command Prompt, go to the source folder, and run `build.bat`. It builds `AllSafeHouses.asi` in the folder above. The ViceHook headers, import library, and their licenses are included.

## Credits

All credit for restoring Jason's house goes to sjackp:
https://github.com/sjackp/Home-Sweet-Home

The original project is MIT licensed. The full license is in `LICENSE.txt`. The four extra safehouses are my work.

ViceHook is its own project. Credit for ViceHook goes to its authors:
https://github.com/0x000NULL/vicehook

Have fun. This is for educational purposes only.
