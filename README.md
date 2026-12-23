# [Hatred Access](https://store.steampowered.com/app/341940/Hatred/)

A mod that makes Hatred (2015) playable for blind players using NVDA.

**[Download Hatred Access 0.2.0 beta for Windows](https://github.com/liliancoghlan1-tech/hatred-access/releases/download/v0.2.0/HatredAccess-0.2.0.zip)** · [Report an issue](https://github.com/liliancoghlan1-tech/hatred-access/issues)

## Getting started

You need the Windows Steam edition of Hatred, build 20919581, and [NVDA](https://www.nvaccess.org/download/). I played through the first level on Steam. I completed the campaign on a separate test installation.

1. Install Hatred through Steam and close the game.
2. Download the release ZIP above and extract the entire folder. Keep the Mod folder beside HatredAccessSetup.exe.
3. Run HatredAccessSetup.exe. Check the game folder it finds and choose Yes. The installer backs up the original executable and changes your local copy to load the mod.
4. Start NVDA and launch Hatred through Steam. When the main menu opens, you should hear the selected item. Press M to repeat it.

To upgrade an installation made with the 0.1.0 installer, close Hatred and run the 0.2.0 installer. It will offer to upgrade. To uninstall 0.2.0, close Hatred and run the 0.2.0 installer again. Choose Yes to restore the original executable. The installer leaves your saves alone. If Steam updates the game, wait for a compatible release. The installer refuses unknown builds.

## What it covers

- Spoken menus, objectives, interaction prompts and health updates.
- Auto-aim or sound-based aiming for civilians, enemies and other relevant targets.
- A scanner that lets you browse nearby objects and choose a destination.
- Automatic walking or spoken directions if you prefer to steer yourself.
- Gameplay assists including automatic and remote executions, ammo collection and a key to seek cover.
- Experimental driving assistance. Driving in this game is volatile at the best of times, so I wouldn't rely on it.

## Controls

### Controller

Hold **L1 (LB)** for mod shortcuts. Hold **L1 and L2 (LB and LT)** for a second set. In menus, hold L1 and press **Triangle (Y)** to repeat the selected item. In gameplay, hold L1 and press **D-pad Down** to browse the scanner, or **Cross (A)** to travel to the selection.

The controller layer uses XInput. A DualSense needs a Steam Input gamepad layout or another setup that presents it to Hatred as an Xbox controller. The controller mapping passed offline tests. In-game controller testing is pending. [Full PlayStation and Xbox button guide](Controller%20controls.md)

### Menus

- Use the arrow keys to browse, Enter to select and Escape to go back. M repeats the current selection.
- In the key bindings menu, press U on a row to change the binding.
- On the Survival map screen, use Up and Down to browse settings and Left and Right to change them. Enter activates the selected option. Escape goes back.

### Finding your way

- O reads the current objective. Shift+O cycles through main and side missions.
- N toggles spoken directions. Shift+N toggles automatic travel towards the selected objective.
- Page Up and Page Down browse scanner items. Hold Shift with either key to change categories.
- Home toggles automatic travel to the scanner selection. Shift+Home gives directions only.
- Use W, A, S or D to take over from automatic walking.
- P repeats the interaction prompt. I reports the cursor direction using a clock face. J toggles movement sounds.

### Gameplay assists

- H reports health and status. Shift+H gives an ammo report.
- B cycles through aiming modes. In lock-on mode, hold L or your bound Aim key. Shift+B toggles the sound for a centred target.
- Shift+X selects the nearest eligible execution target. Use Home to approach.
- X toggles automatic executions. Z toggles remote executions. Only one can be active at a time.
- C seeks cover or stops the current cover route. Shift+C gives directions only.
- U toggles invincibility during gameplay. It starts off.
- V selects a vehicle on foot. Use Home to approach and E when prompted to enter. While driving, V reports speed and bearing. You still control acceleration and braking.

## Known limitations

- For the penultimate level, Military Base, turn on invincibility with U. I needed it to finish. I feel like I'm only very slightly to blame for this one. It's a spectacular example of bad level design, barely manageable for anyone, let alone someone playing the game completely differently.
- Auto-walk can get stuck, especially around the Power Plant reactor chambers and the final control room. You may need to walk part of the way yourself.
- The Survival menu is still clunky. Use a 16:9 resolution for the map controls. Map selection and settings announcements have been tested. Starting a match hasn't been fully tested.
- User Content announces when Total Conversion and Map Packs are unavailable. Browsing installed content still needs testing.

## Troubleshooting

If the game won't launch, close it and use Steam's Properties, Installed Files, Verify integrity of game files to restore the official executable. If the game is silent, check that NVDA is running and press M in the main menu. Include the build number and what you were doing in any issue report. The mod writes a local NativeMenu.log beside the game executable. Review it before sharing any excerpts.

Please let me know about any issues you encounter, and enjoy cleansing the world.
