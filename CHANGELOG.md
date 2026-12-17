# Changelog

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
