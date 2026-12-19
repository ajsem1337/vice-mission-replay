# Changelog

## 1.7.1-pengvin.1

- Native PengVIn mod for Linux, based on version 1.7.1. It needs no ViceHook.
- Saves and achievements are kept before a replay and put back after it or at the next start.
- Mission lists are made on Linux with `get_lists.py`.
- New choice "hidden" for the replay text.

## 1.7.1

- A new menu in the style of Vice City FPV, in pink and cyan. Lists are on the left. The picture, the recap or the save rules are on the right. The menu design is by DeraFPV, the creator of LeonidaFPV.
- New tab Settings: Replay text, Send scene names and Update scene names. They were below the chapters before.
- New tab About: the three rules that protect your saves, a link to this page, and the credits.
- The recap and the picture of a finished mission are always there, so Left and Right do not hide them any more. A mission that you did not finish shows no recap.
- The start page has rows for the method, the part and the favorite.
- All messages of the mod are cards in the look of the menu, at the top right. They do not cover the cards of my other mods. The bar on the left tells the kind: pink and cyan for information, amber if you must do something, teal if it worked. The REPLAY MODE text and the warnings have the same letters.
- After you load your manual save, a message stays on the screen until the autosave is restored. Do not quit the game before that.
- The key hints show the buttons of the controller when you use it.
- Esc goes back and closes the menu, like Backspace.
- LB and RB change the tab when you let them go. So LB + left stick click and RB + D-pad right do not also change the tab.
- The game gets no mouse buttons while the menu is open, and no keys for a moment after it closes.
- The letters need ViceHook 0.15.0. With an older ViceHook, the menu uses a font of Windows.
- `restore-saves.ps1` replaces only a folder that ends with `7952987A\saves`, if you do not give another one.

## 1.6.0

- The save backup works with any game runner. The mod does not look at the name of the runner any more. It takes the saves folder that got a save since you started the game.
- The mod never copies old saves of another runner. If it is not certain which folder is yours, it starts no replay and tells you what to do.
- New: save by hand (or wait for an autosave) after each start of the game, before your first replay.
- New setting `saves` for the path of your saves folder, if the mod cannot find it.
- Each backup has a file `from.txt` with the path of the folder that it came from. Old backups stay as they are, and you can still put them back.
- `Get lists.cmd` finds the game folder of more runners by itself.
- Before you update, load your manual save and wait for "The autosave is your real story again".

## 1.5.0

- "Update scene names", below "Send scene names": gets the newest names for mission parts, without a new version of the mod. If the list has another name for a part that you named, you see both names and choose: keep yours, use the new ones, or only name the parts that have no name.
- `Get lists.cmd` gets the same names. It asks you before it downloads, and never changes the names that you typed.

## 0.14.0

First public version.

- A menu with the missions that you finished, by chapter, with side missions and missed missions in their own tabs.
- Starts a mission from the beginning or at a part.
- Copies your saves before each replay, and keeps the autosave of a replay from opening as your story.
- Parks your car near the start, calls your partner, and sets the GPS and the time of day.
- Favorites, your own names for parts, and a form to share them.
- A page in VISE Menu.
