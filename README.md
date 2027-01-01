# TRR Mod: Outfits Extended

Change Lara's outfit at any time in **Tomb Raider I-III Remastered**. Wear every outfit in the game, including the ones you have not unlocked
yet, and add new outfit packs alongside them without replacing any game file. Each saved game remembers its own outfit. Requires
[TRR Mod: Loader](https://github.com/trr-mod/loader).

<p align="center"><img src="docs/outfits.gif" width="560" alt="Lara changing outfit at the press of a key in The Great Wall"></p>

Version 1.1.1. For the Steam and GOG versions of the game on Windows (Steam build 25209630, GOG build 60089001912254513). Other versions, such as the one from the
Epic Games Store, are not supported yet. Outfits are shown with the new graphics only, not with the classic ones.

**[Download](https://github.com/trr-mod/outfits-extended/releases/latest)** · [Install](#install) · [Add outfits](#add-outfits) · [Use](#use) · [Saved games](#outfits-and-saved-games) · [Limits](#limits)

## What it does

- **All of the game's outfits**, including the ones you have not unlocked yet. There is nothing extra to download for this.
- **New outfits alongside the game's own**, not instead of them: each pack has a folder of its own, and its outfits also appear in the game's
  own outfit lists and in photo mode, after the original ones.
- **An outfit for each saved game**, or always the same one if you prefer.
- **Keys for the next and the previous outfit**, to change while you play.
- **Your saved games are never opened or changed**, and they work without the mod too.

## Install

You need [TRR Mod: Loader](https://github.com/trr-mod/loader) **1.1.0 or later** installed first. The steps are the same for Steam and GOG. With the game closed:

1. Download the zip from [Releases](https://github.com/trr-mod/outfits-extended/releases/latest) and extract it anywhere outside the game's folder.
2. Copy the contents of `dist\1` into the game's folder `1` for Tomb Raider I, `dist\2` into `2` for II and `dist\3` into `3` for III. You only
   need to do this for the games you play. `outfits-extended.dll` ends up in their `mods` folder.
3. Start the game, press **F11**, open **Loader and mods** and switch on `outfits-extended.dll`.
4. Restart the game.

| | |
|---|---|
| **Update** | With the game closed, copy the new `outfits-extended.dll` over the old one in each `mods` folder. Your settings are kept. If you are coming from 1.0.0, update the loader to 1.1.0 first. |
| **Switch it off** | Press F11, open **Loader and mods**, switch off `outfits-extended.dll` and restart the game. |
| **Uninstall** | With the game closed, delete `outfits-extended.dll` from the `mods` folders. Your settings are in `mods\outfits_extended.ini`, and your packs and the list of outfits for your saved games in the folder `mods\outfits`: delete them too if you do not want to keep them. Your saved games are not changed. |

## Add outfits

The mod works on its own with the game's outfits; no pack is included. To add more, extract each pack you download into a folder of its own
inside `1\mods\outfits`:

    1\mods\outfits\Home Outfit\1\ITEM\OUTFIT_TR2_GYM.TRM
    1\mods\outfits\My outfit\OUTFIT_RED.TRM
    1\mods\outfits\My outfit\8004.DDS

Restart the game, and they are in the list. Packs in `1\mods\outfits` are for all three games; packs in `2\mods\outfits` and `3\mods\outfits`
are only for II and III.

> [!IMPORTANT]
> Do **not** copy packs into the game's `ITEM` and `TEX` folders, even if their instructions say so: there they would replace the game's files.

<details>
<summary><b>Which packs work, and how they are named</b></summary>

- Packs made to replace an outfit work: files `OUTFIT_....TRM` and textures `<number>.DDS`, in any folder inside the pack. Two packs can use the
  same names and numbers, even the game's: each uses its own.
- A `.TRM` file right in the pack's folder is an outfit, whatever its name.
- A pack with only textures becomes a variant of the game's outfit those textures belong to.
- A pack can also have its own hands (bare or with gloves), holsters, head and hair: they are used only with its own outfits, and for what the
  pack does not have, Lara keeps the game's. Other things in a pack (weapons to pick up, medipacks, enemies) are ignored.
- An outfit is named after its file, or after the pack's folder if the file has the name of one of the game's outfits. The numbers that websites
  add to the folder's name are left out.
- A model that lacks half of its textures or more is not used. If it lacks only some, the nearest ones take their place. `loader.log` says which
  files were left out or mended, and why.

</details>

## Use

Press F11 and open the **Outfits Extended** page:

<p align="center"><img src="docs/page.gif" width="560" alt="The page Outfits Extended: going through the list, with two added outfits at the end"></p>

| Setting | |
|---|---|
| Modded outfits | on, the outfits you added are in the lists and can be worn; off, there are only the game's |
| Outfit | what Lara wears: first the 44 outfits of the game, then those you added |
| Always the same outfit | off, each saved game has its own outfit; on, Lara always wears the one you chose |
| Hands | as in the game, with gloves or bare, for the outfits you added |
| Next outfit, Previous outfit | keys that change outfit while you play, through the whole list and round again; none by default |

<p align="center"><img src="docs/keys.gif" width="560" alt="The page Outfits Extended, then Lara by the fireplace of Croft Manor changing outfit at the press of a key"></p>

The outfits you added are also at the end of the list where the game changes outfits, and of the one in **photo mode**, with "(Mod)" after the name.
From the first outfit, go back once to reach the last.

<p align="center"><img src="docs/list.gif" width="560" alt="The outfit list of photo mode in Croft Manor: the game's outfits first, then the added ones with (Mod) after the name"></p>

The outfits you have not unlocked stay locked in the game's own lists: to wear them, use the F11 page or the two keys. The mod unlocks nothing in
the game: the outfits and achievements of the challenges are earned as always.

## Outfits and saved games

- Each saved game has its own outfit: load it, and Lara wears what she had on when you saved.
- The outfit carries over from one level to the next, until the level gives her another one (such as the wetsuit) or you start a new game.
- With **Always the same outfit** on, the one you chose stays in all games.

**Your saved games are never opened or changed**, and they work without the mod too. Which outfit goes with which saved game is written in
`mods\outfits\saves.txt`. If you remove a pack, the games saved with one of its outfits go back to the game's outfit.

## Limits

- The textures of a pack must be like the game's: DDS in BC7 format, 512 × 512, with at least 6 mipmaps.
- A level can hold 383 textures at most. If there is no room for the outfit, Lara keeps the one the level gives her and the menu says so.
- With an outfit you added, the hair moves around the body of the game outfit underneath it: with a very different shape, the hair can pass
  through the new one.

## Languages

The mod is available in the game's 20 languages and follows the one chosen in the game's options. The translations have not been reviewed by
native speakers yet: corrections are welcome.

## For developers

<details>
<summary><b>Building</b></summary>

All you need is PowerShell 7.

    .\build.ps1          # makes outfits-extended.dll in dist\1\mods, dist\2\mods and dist\3\mods
    .\build.ps1 -Test    # makes it and runs the tests

The first time, the compiler is downloaded into `.toolchain\` (about 180 MB, 700 on disk). It installs nothing: to get rid of it, delete the folder.

The loader's repository is not needed to build. If it is beside this one, in a folder called exactly `tr-mod-loader`, its compiler is used when it
already has it, and once it is built the tests that need it run too:

    git clone https://github.com/trr-mod/loader tr-mod-loader

The tests run the mod on the code of a copy of the three games that is never started; how an outfit looks can only be judged in the game.
`.\build.ps1 -Test -Packs <folder>` also tries all the outfits of the packs in that folder. The game's folder is only read. What needs the
game is skipped if it is not there.

`sdk\` is a copy of the loader's. To update it, with the two repositories side by side: `.\tools\update-sdk.ps1`. A mod built with a newer SDK than
the loader installed does not start, and the menu says so.

</details>

<details>
<summary><b>Translations</b></summary>

The texts are in English in the code; the translations are in `lang\`, a file for each language with lines `English = translation`. They are put into
the DLL when building, and `build.ps1` checks that they match the code.

</details>

<details>
<summary><b>Publishing a version</b></summary>

1. Change the version in `src\outfits.cpp` (`TRML_MOD`), in `src\outfits.rc` (twice) and in this README ("Version ..."). If they differ, `build.ps1`
   stops and says so.
2. Try it with `.\build.ps1 -Test` and in the game: GitHub does not have the game, so there the tests that need it are skipped.
3. Commit, and push to `main`.

GitHub then builds it, runs the other tests and publishes the version on the Releases page, with the tag `v<version>`, the zip of `dist` and the
commits since the last version. A push that does not change the version publishes nothing. `.\tools\package.ps1` makes the same zip here, in `build\`.

</details>

<details>
<summary><b>Folders</b></summary>

| | |
|---|---|
| `src` | the mod; the addresses of the games are in `games.h` |
| `lang` | the translations |
| `sdk` | the interface with the loader |
| `tests` | the tests |
| `tools` | the compiler, the check of the translations, the version and the zip, `update-sdk.ps1` |
| `docs` | the pictures of this page |

</details>

## Credits

Part of the addresses of Tomb Raider I come from [Tomb Raider Remastered Remastered](https://github.com/linerec/tr1-remastered-remastered) by
[linerec](https://github.com/linerec) (MIT). Thank you for publishing it as open source!

## Licence

[MIT](LICENSE). Not affiliated with or endorsed by the publishers and developers of the game.
