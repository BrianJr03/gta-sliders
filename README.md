# GTA Sliders

Sliders for the bodies of Lucia and Jason, on a web page you open on your phone or computer. Changes show in the game right away. Each of the two keeps their own settings, also after a restart. Clothes stay on.

**[Download GTA Sliders](https://github.com/BrianJr03/gta-sliders/releases/latest)**

You need a jailbroken PS5 with a payload manager, and GTA VI 01.003.001 (PPSA38500). It was tested on firmware 14.42 only. On any other version of the game it changes nothing.

## Use

1. Make a manual save. For the first run, leave other mods off.
2. Start GTA VI and load your save.
3. Launch the ELF in Payload Manager. GitHub calls the download `GTA.Sliders.elf`. It needs to be launched again after each restart of the PS5; your sliders are remembered.
4. On a phone or computer in the same network, open the address from the notification: `http://YOUR_PS5_IP:9897`. The page has no password, so use it on your home network only.

- **Reapply by itself** (on at first): puts your sliders back after a load, a switch between Lucia and Jason, or a scene.
- **Reapply now**: puts them back once, for when the first is off.
- **Show own body**: the character's own body, with your sliders kept.
- **Characters**: presets with the build of people in the game. They change the build only: no face, clothes or height. For Lucia: Roxy, Bae-Luxe, Mandy, Vicki and Andrea, made by eye on top of her own body. For Jason: Cal, Brian, Kent Paul, Raul, Donnie, Dre'Quan and Boobie, by the game's own numbers. With one of Jason's on, the sliders start from an average body and not from his own, so how trained he is doesn't show. Any other preset or Reset all ends that.
- **Body types**: 14 presets for Lucia and 12 for Jason. Each of the two only gets their own.
- **Your own presets**: move the sliders, type a name and press Save preset. Up to 12 for each of the two. They stand in the dropdown above the built-in ones, where you can also rename and delete them. The menu in the game has them too, and can save new ones. It has room for 18 of them, Lucia's first; the page shows all.
- **Menu in the game** (off at first): R1, then D-pad down, opens a menu with the same presets and sliders. [GTA Shortcuts](https://github.com/BrianJr03/gta-shortcuts) 1.3.0 or newer draws it, so that has to be in the game too.
- **Reset all**: all sliders of this character to 0, and the own body back.
- **Stop GTA Sliders**: ends the program. What is on the body stays until the game makes the body anew. To go back first, press Show own body.

## What it does

It hooks nothing and changes no code of the game. It writes only the body values of the character you play, and only when that is Lucia's or Jason's own model. The own values are saved before the first change.

Lucia has 34 of the 36 known controls; the other two (Cleavage and Biceps) don't show for her. Values stay between -0.5 and 1.5, as in Kerosene.

Files on the PS5, still under the old name so that your sliders stay: `/data/body-sliders/settings.txt`, `presets.txt` with your own presets, `log.txt` and `log-before.txt`. The log is also at the bottom of the page.

## Tested

Confirmed on a PS5 (PPSA38500, 01.003.001, firmware 14.42), also together with other mods: the sliders, the presets, reapplying, the menu in the game, your own presets, and the characters for Lucia. The characters for Jason passed the tests on a computer.

## New in 8

Presets with the build of characters from the game. There was no public version 7.

Going back to version 6 is possible, but it can't read settings or own presets that were saved with one of Jason's characters on, and starts without them. Press Reset all first, and delete own presets made from one.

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

The numbers of the characters' builds: [Leonida Enhanced Edition](https://github.com/lowbit/leonida-enhanced-edition) by lowbit. Controls, slider math and most presets: [Kerosene](https://github.com/ACDevkit/Kerosene) (MIT, see `LICENSE-Kerosene`) and the [Modmee Character Editor](https://github.com/Modmee/modmee-character-editor) (GPL-3.0), on the research of KLVS and Z-ROX; names from SixNG by holdmysocks. Addresses: [VIModLoader](https://github.com/flashierpeak/VIModLoader) and [OpenLeonidaMenu](https://github.com/jamesst20/OpenLeonidaMenu). Writing memory: True-GTA and CheatRunner, by way of [gta6-mission-replay](https://github.com/PhialsBasement/gta6-mission-replay). This program: GPL-3.0.

A fan project for single player on your own console, not affiliated with Rockstar Games or Take-Two.
