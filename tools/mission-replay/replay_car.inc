// The player's own car comes along. The game has a list of all cars that the player owns, with the place of each one, and
// knows which one Jason and Lucia use now. A car that is far away is not in the world. Then its record has the place, and
// an area of 400 m around that place. When the player comes into the area, the game makes the car there again.
// (gamemodes.story000: the manager 1393 60, the car's functions 40 CA8D and 14 E0EB.) After a story jump the cars are not
// at the mission, and the recovery service can be off (Breakfast Run, 2026-12-13). So the plugin moves the place and the
// area to a free parking spot of the home next to the mission start, or to the side of the road. Only this session
// changes: no car is made or lost, and a load of the real save has the old place.
// The first version put the car in the queue of cars to make. It stayed there: the game sleeps until something wakes it.
// Each record also has the parking spot at home. The first scene of a mission can park the car there (motelmontage 00 3219,
// Breakfast Run). The game takes the spot from the home that is active now (23 55EB). After a story jump that is a home of
// the later story, so the mission sent the car miles away. The plugin writes the spot near the mission start there too.

constexpr uint64_t kCarManager = 0x2C8CD7BD1508EAF5ull;  // the class, in the script gamemodes.story000
constexpr uint32_t kStoryScript = 0x0E8E47D1;
enum CarField {  // of a car's record
    C_MANAGER = 0x18, C_AREA = 0x50, C_ON_THE_WAY = 0x58, C_HEADING = 0xA4, C_PLACE = 0xE8, C_ENTITY = 0xF8, C_STATE = 0x108, C_MAIN = 0x10C,
    C_SECOND = 0x10D, C_AWAY = 0x111, C_LOST = 0x11A, C_OWNER = 0x128, C_ID = 0x134, C_HOME = 0x148 /* place, heading */
};
constexpr float kAside = 3000;
constexpr uint32_t kCars = 0x18;  // of the manager: the cars by number

static uint64_t g_carNow[2];        // the car in the world
static uint32_t g_carId;            // the car that was asked for and is not there yet, 0: none
static bool g_carLifted;            // the area of the car is out of the way for a moment
static Vec g_carAt;
static Vec g_carHome;               // the parking spot near the mission start
static float g_carHomeHeading;
static bool g_carHasHome;
static ULONGLONG g_carAsked;
static bool g_carDriven, g_carOff;  // the player used it; "car=0" in MissionReplay.ini

static bool entityThere(const uint64_t (&e)[2]) { return (e[0] || e[1]) && askBool(0xD1F0E9882BD42914ull, Args{}.cell(e[0]).cell(e[1])); }  // DOES_ENTITY_EXIST
static void loadCarSetting() { g_carOff = GetPrivateProfileIntW(L"MissionReplay", L"car", 1, iniPath().c_str()) == 0; }

// The record of the car that the played character uses now, 0: none. An old copy of the manager can still be in the
// memory, so its records must point back to it. They can move: look again for each use.
static uint64_t currentCar() {
    uint64_t index[2] = {}, who[2] = {};
    callNative(0x26A8372BB81C7A4Full, Args{}, index);               // GET_PLAYER_INDEX
    callNative(0x6BB683FC651CCE47ull, Args{}.cell(index[0]), who);  // _GET_PLAYER_CHARACTER_HASH
    uint64_t second = 0;
    for (const uint64_t manager : findObjects(kCarManager, kStoryScript)) {
        const uint64_t dict = q64(manager + kCars), list = q64(dict + 0x10);
        const uint32_t count = q32(dict + 0x18), size = q32(list + 0x10);
        if (!isDictionary(dict) || count > 1000 || size != 24) continue;
        for (uint32_t i = 0; i < count; i++) {
            const uint64_t entry = list + 0x28 + i * size, car = q64(entry + 16);
            if (static_cast<int32_t>(q32(entry)) < 0 || q64(car + C_MANAGER) != manager || q32(car + C_ID) != q32(entry + 8)) continue;
            if (q32(car + C_OWNER) != static_cast<uint32_t>(who[0])) continue;
            if (q32(car + C_MAIN) & 0xFF) return car;
            if (q32(car + C_SECOND) & 0xFF) second = car;
        }
    }
    return second;
}
template <typename T> static bool poke(uint64_t at, const T& v) { return WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(at), &v, sizeof(v), nullptr) != 0; }

// The side of the road that is closest to the mission start, small and private roads too. Not on top of the player.
static bool carPlace(Vec& at, float& heading) {
    float best = 150;
    bool found = false;
    for (int type : {0, 1}) {
        alignas(16) Vec node;
        alignas(16) float turn[4] = {};  // radians
        if (!askBool(0x34DBCCABDC3002B3ull, Args{}.vec(g_now.start).out(node).cell(reinterpret_cast<uint64_t>(turn)).cell(type).num(3.0f).cell(0))) continue;
        const float d = std::hypot(node.x - g_now.start.x, node.y - g_now.start.y);
        if (!nearStart(g_now.start, node) || d >= best) continue;
        best = d, found = true, at = node, heading = turn[0];
        alignas(16) Vec side;
        alignas(16) float turned[4] = {};  // _GET_POSITION_BY_SIDE_OF_ROAD_USING_HEADING, degrees
        if (askBool(0xDDEDEFC91E014B73ull, Args{}.vec(node).num(turn[0] * 57.29578f).out(side).cell(reinterpret_cast<uint64_t>(turned))) && std::hypot(side.x - node.x, side.y - node.y) < 15) at = side;
    }
    Vec me;
    if (found && playerAt(me) && std::hypot(at.x - me.x, at.y - me.y) < 5) at = aheadOf(at, heading, 8);
    return found;
}

// A free parking spot of a home at most 150 m from the mission start, from the game's own list. The closest one.
static bool parkingSpot(Vec& at, float& heading) {
    static const std::set<uint32_t> kinds{joaat("vehicleparking"), 0x17DC827A, 0x36B6A1C0, 0x836114FE, 0x8D1235CF, 0x93B0EB49};
    float best = 150;
    int spots = 0, taken = 0;
    for (const char* home : {"safeh_st000_portgellhornmotel", "safeh_st000_jasonkeysapt", "safeh_st000_baysideapt", "safeh_st000_yhotelroom", "safeh_st000_bilpenthouse"}) {
        uint64_t list[2] = {};
        if (!callNative(0xD87F2B4C6BC8E907ull, Args{}.cell(joaat(home)), list) || !list[0]) continue;  // _GET_REAL_ESTATE_LOCATIONS
        const uint32_t count = static_cast<uint32_t>(list[1]);
        for (uint32_t i = 0; i < count && count <= 512; i++) {
            struct { uint32_t id, pad[3]; Vec at; float heading; uint32_t kind, pad2, flags, rest[4]; } s;
            static_assert(sizeof(s) == 0x40, "as in the game");
            if (!rawRead(list[0] + i * sizeof(s), &s, sizeof(s)) || !kinds.count(s.kind)) continue;
            const float d = std::hypot(s.at.x - g_now.start.x, s.at.y - g_now.start.y);
            if (!std::isfinite(d) || d > 150) continue;
            spots++;
            if (askBool(0xBC7CEFEA7DA35C12ull, Args{}.vec(s.at).num(1.5f).cell(0).cell(1).cell(1).cell(0).cell(0).cell(0).cell(0).cell(0))) { taken++; continue; }  // IS_POSITION_OCCUPIED
            if (d < best) best = d, at = s.at, heading = s.heading;
        }
    }
    logf("parking spots near the start: %d, taken: %d", spots, taken);
    return best < 150;
}

static Vec entityAt(const uint64_t (&e)[2]) {
    uint64_t now[2] = {};
    Vec at;
    callNative(0x6C660BB25792A0F9ull, Args{}.cell(e[0]).cell(e[1]).cell(1), now);  // GET_ENTITY_COORDS
    memcpy(&at, now, 16);
    return at;
}
static float fromStart(const Vec& at) { return std::hypot(at.x - g_now.start.x, at.y - g_now.start.y); }

static std::string carState(uint64_t car) {
    Vec at;
    char b[160];
    rawRead(car + C_PLACE, &at, sizeof(at));
    snprintf(b, sizeof(b), "%08X: state %u, away %u, lost %u, area %X, at %.1f %.1f %.1f", q32(car + C_ID), q32(car + C_STATE), q32(car + C_AWAY) & 0xFF,
             q32(car + C_LOST) & 0xFF, q32(car + C_AREA), at.x, at.y, at.z);
    return b;
}

// The car's parking spot at home is the one near the mission start. The game can write its own spot again at any time.
static void keepHome(uint64_t car) {
    Vec home;
    if (!g_carHasHome || !car || !rawRead(car + C_HOME, &home, sizeof(home)) || std::hypot(home.x - g_carHome.x, home.y - g_carHome.y) < 1) return;
    const bool done = poke(car + C_HOME, g_carHome) && poke(car + C_HOME + 0x10, g_carHomeHeading);
    logf("the home spot of car %08X was %.1f %.1f %.1f, now %.1f %.1f%s", q32(car + C_ID), home.x, home.y, home.z, g_carHome.x, g_carHome.y, done ? "" : ": not written");
}

static void bringCar() {
    g_carTries++;
    g_carAsked = GetTickCount64();
    g_carNow[0] = g_carNow[1] = 0;
    g_carDriven = g_carHasHome = false;
    if (g_carOff) return;
    const uint64_t car = currentCar();
    if (!car) return logf("no current car of this character");
    g_carId = q32(car + C_ID);
    uint64_t there[2] = {q64(car + C_ENTITY), q64(car + C_ENTITY + 8)}, r[2];
    const bool made = entityThere(there);
    Vec was, at;
    float heading = 0;
    rawRead(car + C_PLACE, &was, sizeof(was));
    logf("current car %s, in the world %d", carState(car).c_str(), made);
    const bool spot = parkingSpot(at, heading), place = spot || carPlace(at, heading);
    at.w = 0;
    if (place) g_carHome = at, g_carHomeHeading = heading, g_carHasHome = true, keepHome(car);
    Vec me;
    if (made && playerAt(me)) {
        was = entityAt(there);
        if (fromStart(was) < 60 && std::fabs(was.z - g_now.start.z) < 15) return g_carNow[0] = there[0], g_carNow[1] = there[1], g_carAt = was, g_carId = 0, logf("the car is here already");
    }
    if (q64(car + C_ON_THE_WAY)) return g_carId = 0, logf("the game moves this car already");
    if (!place) return g_carId = 0, logf("no place for the car");
    g_carAt = at;
    const uint32_t area = q32(car + C_AREA);
    uint64_t centre[2] = {};
    Vec middle;
    if (!made) {  // only with its own area around its own place: a car in any other state is the business of the game
        callNative(0xF77F6F37AB9B41BAull, Args{}.cell(area), centre);  // _GET_SCRIPT_AREA_POSITION
        memcpy(&middle, centre, 16);
        if (!area || !(q32(car + C_AWAY) & 0xFF) || (q32(car + C_LOST) & 0xFF) || std::hypot(middle.x - was.x - (g_carLifted ? kAside : 0), middle.y - was.y) > 5)
            return g_carLifted = false, g_carId = 0, logf("this car cannot be moved: area %X at %.1f %.1f", area, middle.x, middle.y);
        // Only a step into the area brings the car. A player who is in it already must be out of it first.
        if (!g_carLifted && playerAt(me) && std::hypot(was.x - me.x, was.y - me.y) < 500) {
            was.x += kAside;
            callNative(0xBB4A9EAB2204A5D7ull, Args{}.cell(area).vec(was), r);  // _SET_SCRIPT_AREA_COORDS
            return g_carLifted = true, logf("the area of the car goes aside for a moment");
        }
    }
    g_carLifted = false;
    poke(car + C_PLACE, at), poke(car + C_HEADING, heading);
    if (made) {
        const Args it = Args{}.cell(there[0]).cell(there[1]);
        callNative(0x15BCF836160842C5ull, Args(it).vec(at).num(heading).cell(0).cell(1).num(-1.0f), r);  // _SET_ENTITY_COORDS_AND_HEADING_NO_OFFSET_DEFERRED
        callNative(0xA4EE0DA55B00329Bull, Args(it).cell(1), r);                                        // SET_VEHICLE_DOORS_SHUT
        callNative(0xC4E16243430F7907ull, Args(it).cell(0).cell(0).cell(0), r);                        // and down on its wheels
    } else {
        callNative(0xBB4A9EAB2204A5D7ull, Args{}.cell(area).vec(at), r);  // _SET_SCRIPT_AREA_COORDS
        callNative(0xF77F6F37AB9B41BAull, Args{}.cell(area), centre);
        memcpy(&middle, centre, 16);
        logf("the area of the car is at %.1f %.1f now", middle.x, middle.y);
    }
    logf("the car goes to %.1f %.1f %.1f, %s", at.x, at.y, at.z, spot ? "a parking spot" : "the side of the road");
}

// During a replay after a story jump: the car when the place is ready, and again when the first scene of the mission is
// over and the car is not near the start.
static void tickCar() {
    static ULONGLONG next = 0, stageSince = 0;
    static uint32_t stage = 0;
    const ULONGLONG now = GetTickCount64();
    if (g_quick || g_carOff || !g_now.hasStart || !g_ready || now < next) return;
    next = now + 1000;
    if (!g_carTries) g_carLifted = false;
    if (!g_carTries || g_carLifted) return bringCar();
    if (stage != g_stageNow) stage = g_stageNow, stageSince = now;
    Vec me;
    // Only in the part right after the first scene (33824F3B, intro_cs). Later, the mission decides about the cars: near its
    // end, Breakfast Run puts this car away and gives Jason one.
    const int part = stageIndex(g_moments, stage);
    const bool early = stage != 0x33824F3B && part > 0 && (part == 1 || g_moments.list[part - 1].hash == 0x33824F3B);
    static ULONGLONG homeAt = 0;
    if (g_playing && part <= 0 && now - g_missionAt < 180000 && now - homeAt > 2000) homeAt = now, keepHome(currentCar());  // until the first scene is over
    const bool again = g_carTries < 5 && g_playing && early && now - stageSince > 5000 && !inVehicle() && playerAt(me) && fromStart(me) < 150;
    if (entityThere(g_carNow)) {
        uint64_t ped[2] = {}, used[2] = {};
        callNative(0x6471F11FF69D8A77ull, Args{}, ped);
        callNative(0xE5D157829F6B52FEull, Args{}.cell(ped[0]).cell(ped[1]).cell(0), used);
        g_carDriven |= used[0] == g_carNow[0] && used[1] == g_carNow[1];
        if (g_carDriven) return;
        const Vec at = entityAt(g_carNow);
        if (std::hypot(at.x - g_carAt.x, at.y - g_carAt.y) > 5 || std::fabs(at.z - g_carAt.z) > 5)
            logf("the car is at %.1f %.1f %.1f now, %.0f m from the start", at.x, at.y, at.z, fromStart(at));
        g_carAt = at;  // the dot goes with the car
        if (again && (fromStart(at) > 100 || std::fabs(at.z - g_now.start.z) > 15)) bringCar();
        return;
    }
    if (g_carNow[0] || g_carNow[1]) {
        const uint64_t car = currentCar();
        logf("the car is gone. Current car %s", car ? carState(car).c_str() : "not found");
        g_carNow[0] = g_carNow[1] = 0;
    }
    if (g_carDriven) return;
    if (!g_carId) {
        if (again) bringCar();
        return;
    }
    next = now + 2000;  // a look through the memory takes about 15 ms
    const uint64_t car = currentCar();
    uint64_t there[2] = {q64(car + C_ENTITY), q64(car + C_ENTITY + 8)};
    if (car && q32(car + C_ID) == g_carId && entityThere(there)) {
        g_carNow[0] = there[0], g_carNow[1] = there[1];
        g_carId = 0;
        logf("the car is there after %.0f s", (now - g_carAsked) / 1000.0);
        return say("your car is parked near the start. Look for the blue dot");
    }
    if (now - g_carAsked > 30000) g_carId = 0, logf("the game did not make the car in 30 seconds. %s", car ? carState(car).c_str() : "Not found");
}
