# stages

`make_stages.py` writes `stages.txt`: the stages of 173 mission scripts, in order. MissionReplay uses it for the list of moments. [docs/DEVELOPER.md](../../docs/DEVELOPER.md) tells what a stage is.

1. Extract `script_story000_master.rpf` with vicerpf.
2. Build the command line tool of [OpenRage](https://github.com/ragetools/openrage).
3. Export the scripts as source. This takes about 10 minutes and 800 MB. `--names` takes one file, so repeat it for each file with script names in the `assets` folder of OpenRage:

```powershell
openrage-cli script export <folder of script_story000_master.rpf> -o <out> --names <names file> --natives-db <natives file>
```

4. Run the script:

```powershell
python make_stages.py <out> stages.txt
```

The exported source is game code, so it stays out of git. `stages.txt` is in git: it has only numbers and names, no code or text of the game. 735 of 2100 stages have a name. The names come from the lists of OpenRage and from a search for two words.
