# GTA Sliders 6, for GTA VI 01.003.001 on PS5 (PPSA38500)

Sliders for the bodies of Lucia and Jason, on a web page you open on your phone or computer. Changes show in the game right away. Each of the two keeps their own settings, also after a restart. Clothes stay on.

## Use

1. Make a manual save. For the first run, leave other mods off.
2. Start GTA VI and load your save.
3. Launch `GTA Sliders.elf` in Payload Manager. It needs to be launched again after each restart of the PS5; your sliders are remembered.
4. Open the address from the notification: `http://YOUR_PS5_IP:9897`.

- **Reapply by itself** (on at first): puts your sliders back after a load, a switch between Lucia and Jason, or a scene.
- **Reapply now**: puts them back once, for when the first is off.
- **Show own body**: the character's own body, with your sliders kept.
- **Presets**: 14 for Lucia and 12 for Jason. Each of the two only gets their own.
- **Your own presets**: move the sliders, type a name and press Save preset. Up to 12 for each of the two. They stand in the dropdown above the built-in ones, where you can also rename and delete them. With GTA Shortcuts 1.3 the menu in the game has them too, and can save new ones.
- **Menu in the game** (off at first): R1, then D-pad down, opens a menu with the same presets and sliders. [GTA Shortcuts 1.2](https://github.com/BrianJr03/gta-shortcuts/releases) draws it, so that has to be in the game too.
- **Reset all**: all sliders of this character to 0, and the own body back.
- **Stop GTA Sliders**: ends the program. What is on the body stays until the game makes the body anew. To go back first, press Show own body.

## What it does

It hooks nothing and changes no code of the game. It writes only the body values of the character you play, and only when that is Lucia's or Jason's own model. The own values are saved before the first change. On any other version of the game it writes nothing.

Lucia has 34 of the 36 known controls; the other two (Cleavage and Biceps) don't show for her. Values stay between -0.5 and 1.5, as in Kerosene.

Files on the PS5, still under the old name so that your sliders stay: `/data/body-sliders/settings.txt`, `presets.txt` with your own presets, `log.txt` and `log-before.txt`. The log is also at the bottom of the page.

## Tested

Confirmed on a PS5 (PPSA38500, 01.003.001, firmware 14.42), also together with other mods: the sliders, the presets, reapplying, and the menu in the game. Not yet confirmed: your own presets, new in 6.

## New in 6

Presets of your own, for Lucia and Jason apart.

## New in 5

The new name. It was called Body Sliders.

## New in 4

The menu in the game, with its switch on the page.

## New in 3

The dropdown names the preset the sliders are at. After a change by hand it says "Presets for Lucia" or "Presets for Jason" again.

## New in 2

Lucia and Jason have separate presets. New for Lucia: Bombshell, Slim Curves, Gym Curves, Round Butt, Pin-up, Soft Curves. New for Jason: Action Hero, V-Taper, Ripped, Heavyweight Boxer, Linebacker, Beach Body.

## Build

`make PS5_PAYLOAD_SDK=...`, with ps5-payload-sdk of 2026-12-17 or newer for firmware 14.42.

## Credits

Controls, slider math and most presets: [Kerosene](https://github.com/ACDevkit/Kerosene) (MIT, see `LICENSE-Kerosene`) and the [Modmee Character Editor](https://github.com/Modmee/modmee-character-editor) (GPL-3.0), on the research of KLVS and Z-ROX; names from SixNG by holdmysocks. Addresses: [VIModLoader](https://github.com/flashierpeak/VIModLoader) and OpenLeonidaMenu. Writing memory: True-GTA and CheatRunner, by way of gta6-mission-replay. This program: GPL-3.0.
