// replay-saves: the saves part of Mission & Moments Replay without the game. For a start script, before it copies or uses
// saves: `recover` puts back what a replay that was cut off (a crash, a GPU reset, a kill) left in them.
#include <cstdio>
#include <cstring>

#include "replay_saves.h"

int main(int argc, char** argv) {
    if (argc < 3 || argc > 4 || (strcmp(argv[1], "status") && strcmp(argv[1], "recover")) || (argc == 4 && strcmp(argv[1], "recover"))) {
        fputs("usage: replay-saves status SAVES | replay-saves recover SAVES [KEEP]\n"
              "SAVES: PengVIn's saves folder, with 7952987A in it. KEEP: a new folder for what the replay wrote.\n", stderr);
        return 2;
    }
    try {
        if (!replay_saves::isOpen(argv[2])) return puts("no open replay"), 0;
        if (!strcmp(argv[1], "status")) return puts("a replay is open"), 1;
        const int n = replay_saves::revert(argv[2], argc == 4 ? argv[3] : "");
        printf("a replay was cut off: %d save containers are as they were before it\n", n);
        return 0;
    } catch (const std::exception& e) {
        fprintf(stderr, "replay-saves: %s\n", e.what());
        return 1;
    }
}
