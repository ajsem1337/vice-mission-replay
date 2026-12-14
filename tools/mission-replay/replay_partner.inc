// Brings the partner when the mission needs Jason and Lucia together: the game's own "Meet Up", without the menu. The partner
// comes by car or on foot, as after an invitation, and joins the group by itself.
// The script gamemodes.story000 has one object for this (BE6EE06504990B08). Other scripts can ask it for the partner when it is
// not ready yet. Then it keeps the question in a flag at +0x60, with the details at +0x68 (41 A62B). Without details it does
// what the menu does. It looks at the flag (41 B1A2) when it gets ready, and then every 0.8 seconds, but only with a place to
// meet nearby. Elsewhere it sleeps: in Credit Check it did not see the flag in 70 seconds (2026-12-14). So the plugin makes it
// get ready again. It is not ready while another script owns the partner (16 72AF), so the plugin claims the partner, sets
// the flag, and releases the partner, all with the game's own calls. hangoutpartnerfreeroamintro claims the same way.
// Until 0.13.6 the plugin did the group and a teleport itself, but the partner waits at 4000 4000 2500, outside the map and
// without collision, and then stood in the ground or in a wall (Credit Check, 2026-12-13).
constexpr uint64_t kMeetUp = 0xBE6EE06504990B08ull;
enum MeetField { M_STATE = 0x28, M_READY = 0x38, M_ASKED = 0x60, M_DETAILS = 0x68 };  // the state object has its state at +0x28 too

struct MeetUp { uint64_t at = 0; uint32_t state = 255; int copies = 0; };  // state 0: not possible now, 1: can be called, 2: on the way or here
// An old copy can still be in the memory. BLOCKED: after a claim, the one that the game uses is in state 0.
static MeetUp meetUp(bool blocked) {
    MeetUp out;
    auto rank = [&](uint64_t at, uint32_t state) { return state == 2 ? 3 : blocked && state == 0 ? 2 : state == 1 && q64(at + M_READY) ? 1 : 0; };
    int best = -1, copies = 0;
    for (const uint64_t at : findObjects(kMeetUp, kStoryScript)) {
        const uint64_t machine = q64(at + M_STATE);
        const uint32_t state = machine ? q32(machine + M_STATE) & 0xFF : 255;
        if (state > 3) continue;
        copies++;
        if (const int k = rank(at, state); k > best) best = k, out.at = at, out.state = state;
    }
    out.copies = copies;
    return out;
}

constexpr uint64_t kOwner = 4;  // the kind of the claim. 3 is the meet up itself
static void partnerIndex(uint64_t (&index)[2]) {
    uint64_t who[2] = {};
    callNative(0xD619914E19AA62DDull, Args{}, who);                   // _GET_PARTNER_PLAYER_CHARACTER_HASH
    callNative(0xCFF4391AEED220A9ull, Args{}.cell(who[0]), index);  // _QUERY_PERSCHAR_INDEX_FROM_HASH
}
static bool claimPartner() {
    uint64_t index[2] = {}, owner[2] = {}, kind[2] = {}, r[2];
    partnerIndex(index);
    const bool owned = callNative(0xC50B713D7C403882ull, Args{}.cell(index[0]).cell(index[1]).cell(reinterpret_cast<uint64_t>(owner)).cell(reinterpret_cast<uint64_t>(kind)), r) && (r[0] & 0xFF);
    const bool ok = askBool(0x57C323B6CFB9608Full, Args{}.cell(index[0]).cell(index[1]).cell(scriptThread()).cell(kOwner));  // _TRY_TO_CLAIM_PERSCHAR_OWNERSHIP
    logf("meet up: owner before: %d, thread %u, kind %u. Claimed: %d", owned, static_cast<uint32_t>(owner[0]), static_cast<uint32_t>(kind[0]) & 0xFF, ok);
    return ok;
}
static void releasePartner() {
    uint64_t index[2] = {}, r[2];
    partnerIndex(index);
    callNative(0x56F4844DF08DFD65ull, Args{}.cell(index[0]).cell(index[1]).cell(scriptThread()).cell(kOwner).cell(0).cell(255), r);  // _RELEASE_PERSCHAR_OWNERSHIP
}

static void callPartner() {
    enum Step { S_START, S_CLAIMED, S_ASKED, S_COMING, S_GAVE_UP };
    static Step step = S_START;
    static ULONGLONG since = 0;
    static int tries = 0;
    static uint32_t seen = 99;
    static std::string last;
    const ULONGLONG now = GetTickCount64();
    const std::string key = g_now.id + std::to_string(g_jumped);
    auto go = [&](Step next) { step = next, since = now; };
    if (key != last) {
        if (step == S_CLAIMED) releasePartner();
        last = key, tries = 0, seen = 99, g_inviting = false, go(S_START);
    }
    if (g_played || step == S_GAVE_UP || partnerRule(ruleOf(g_now.id).text) <= 0 || now - g_landedAt < 8000) return;
    if (!missionFlag(g_now.id, 14)) {  // the partner is here
        if (step == S_CLAIMED) releasePartner();
        g_inviting = false;
        return go(S_START);
    }
    if (step == S_COMING && now - since < 3000) return;
    const MeetUp m = meetUp(step == S_CLAIMED);  // a look through the memory takes about 15 ms
    if (m.state != seen) seen = m.state, logf("meet up: state %u, objects %d", m.state, m.copies);
    if (m.state == 2) {
        if (step == S_CLAIMED) releasePartner();
        if (!g_inviting) say("your partner is on the way to you");
        g_inviting = true;
        return go(S_COMING);
    }
    if (step == S_COMING) g_inviting = false, go(S_START);  // the partner turned around: call again
    if (step == S_START && m.state == 1) {
        if (tries++ >= 3) return say("your partner does not come. Choose \"Meet Up\" yourself"), go(S_GAVE_UP);
        if (claimPartner()) go(S_CLAIMED);
    } else if (step == S_CLAIMED && (m.state == 0 || now - since > 5000)) {
        const uint8_t on = 1;
        const bool ok = m.state == 0 && !q64(m.at + M_DETAILS) && poke(m.at + M_ASKED, on);
        releasePartner();
        logf("meet up: state %u, the game is asked for the partner, try %d%s", m.state, tries, ok ? "" : ": not written");
        go(S_ASKED);
    } else if (step == S_ASKED && now - since > 8000) {
        logf("meet up: no answer, state %u, flag %u", m.state, m.at ? q32(m.at + M_ASKED) & 0xFF : 0);
        go(S_START);
    }
}
