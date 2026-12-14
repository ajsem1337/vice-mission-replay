#pragma once
// Ids that storylist.h does not have. A mission with more than one way to start has one story step and one id for each way,
// for example Crosstown Traffic as Jason or as Lucia. The id is of the world event that starts it, and the game keeps its
// "complete" flag there. PARTS: the id of the mission script. PLACE: the id of the start place.
// An id such as "0x5B09A922" is the number itself: see idHash.
// From the story steps and the world events of the game, build 1.0.2.1. Facts only.
#include <cstdint>
#include <cstdlib>
#include <string>

struct MoreId { uint32_t node; const char* id; const char* parts; const char* place; };
inline const MoreId kMoreIds[] = {
    {0x491D8680, "com_oldf_clot", "com_oldf_clot", "com_oldf_clot"},
    {0x76020812, "int_priso_trigger_late", "int_priso", "int_priso"},
    {0x82F71C77, "int_priso_trigger_early", "int_priso", "int_priso"},
    {0x018E507B, "com_kbos_plndate_plane_n_dinner_date", "com_kbos_plndate", "com_kbos_plndate"},
    {0x57992DCC, "bil_pick_night_time_start", "bil_pick", "bil_pick"},
    {0xC86B8CD3, "bil_pick_day_time_start", "bil_pick", "bil_pick"},
    {0x65BFF777, "up_mlspm", "up_mlspm", "up_mlspm"},
    {0x8B4CA7DE, "up_mlspm_confront", "up_mlspm", "up_mlspm"},
    {0x898411BC, "mtl_check_low_rel", "mtl_check", "mtl_check"},
    {0x8C9868E8, "mtl_check_high_rel", "mtl_check", "mtl_check"},
    {0x54204C4D, "bil_motel_non_violent", "bil_motel", "bil_motel"},
    {0xCFF805D4, "bil_motel_violent", "bil_motel", "bil_motel"},
    {0x1654C7A8, "ant_intro_apartment", "ant_intro", "ant_intro"},
    {0x7F06C74C, "ant_intro_storage", "ant_intro", "ant_intro"},
    {0x9A2D377C, "ant_recov", "ant_recov", "ant_recov"},
    {0xDC43C745, "com_dlr_miss", "com_dlr_miss", "com_dlr_miss"},
    {0x6DA1950F, "rob_boat_j_jason", "rob_boat", "rob_boat_j"},
    {0xC3253109, "rob_boat_l_lucia", "rob_boat", "rob_boat_l"},
    {0x92B06BCD, "com_rob_kill", "com_rob_kill", "com_rob_kill"},
    {0xD9573744, "air_cater_dhp", "air_cater", "air_cater"},
    {0x8DBD397B, "air_cater_dhf", "air_cater", "air_cater"},
    {0xBF3459D5, "air_cater_dhs", "air_cater", "air_cater"},
    {0x10FFCE8D, "air_final_data_hack_passed", "air_final", "air_final"},
    {0xD734A81D, "air_final_data_hack_failed", "air_final", "air_final"},
    {0x35697AD2, "bil_pent_m_mendez", "bil_pent", "bil_pent_m"},
    {0x79791CD0, "bil_pent_b_brian", "bil_pent", "bil_pent_b"},
    {0x0057BCB7, "bil_finale_m", "bil_finale_m", "bil_finale_m"},
    {0x5CBA76FA, "bil_final_b", "bil_final", "bil_final_b"},
    {0x9897C896, "fin_cont", "fin_cont", "fin_cont"},
    // Side missions and strangers. Their ids have no known name, so here is the number of the id.
    {0xC52336CA, "0x4705FC2B", "0xC14E510A", "0x4705FC2B"},
    {0x2E52C93F, "0x66E63152", "0x75032933", "0x66E63152"},
    {0x0B8F732B, "0x78ACBAF5", "0x78ACBAF5", "0x78ACBAF5"},
    {0xA2C3E9CE, "0x454C9A54", "0xC14E510A", "0x454C9A54"},
    {0xF4297B22, "0xA58E25EF", "0xA58E25EF", "0xA58E25EF"},
    {0xD0BB271E, "0xA9D3BF31", "0x454BBA7F", "0xA9D3BF31"},
    {0x5CC06D4B, "0xAB5DD424", "0xAB5DD424", "0xAB5DD424"},
    {0x9966545C, "0xD211FEF6", "0xD211FEF6", "0xD211FEF6"},
    {0x8E2C223F, "0xF19A609C", "0xF19A609C", "0xF19A609C"},
    {0xC981B3A2, "0x5683B21C", "0x5683B21C", "0x5683B21C"},
    {0x01A90CF1, "0xB032B1AD", "0xB032B1AD", "0xB032B1AD"},
    {0xD67687FC, "0x45376922", "0x45376922", "0x45376922"},
    {0xD9181F44, "0x82C3E446", "0x82C3E446", "0x82C3E446"},
    {0xFCC153D8, "0xBB0FFB33", "0xBB0FFB33", "0xBB0FFB33"},
    {0xAA31EBAC, "0x64048FC1", "0x64048FC1", "0x64048FC1"},
    {0x5CABCFC1, "0x4DC7A971", "0x4DC7A971", "0x4DC7A971"},
    {0x7050A4E9, "0x1E47609F", "0x1E47609F", "0x1E47609F"},
    {0x5E66F85A, "0x40850EEC", "0x40850EEC", "0x40850EEC"},
    {0x423031CC, "0x950C3815", "0x950C3815", "0x950C3815"},
    {0xD88DF72A, "0x72437268", "0x72437268", "0x72437268"},
    {0xE9AE2E0B, "0x63C2D583", "0x63C2D583", "0x63C2D583"},
    {0x2A4822B9, "0x7190711E", "0x7190711E", "0x7190711E"},
    {0x4AAAE4B5, "0x87759CE8", "0x87759CE8", "0x87759CE8"},
    {0xA54D9AF2, "0x64F9D7D5", "0x64F9D7D5", "0x64F9D7D5"},
    {0xE329558E, "0x3D19A36E", "0xCCDD0C0A", "0x3D19A36E"},
    {0xA99F1F88, "0x5F5AA1DA", "0x5F5AA1DA", "0x5F5AA1DA"},
    {0x55527DFA, "0x7884441A", "0xCCDD0C0A", "0x7884441A"},
    {0xBC294FC0, "0x8EAC8C4D", "0x958C542F", "0x8EAC8C4D"},
    {0xA2B2F7F5, "0x90622FBC", "0x143ADE4F", "0x90622FBC"},
    {0x34FB193B, "0x1D39BCD7", "0x1D39BCD7", "0x1D39BCD7"},
    {0x66672A36, "0xA3BC7019", "0xA3BC7019", "0xA3BC7019"},
    {0x0F9674A9, "0xB0FA3900", "0x143ADE4F", "0xB0FA3900"},
    {0x5816F4A6, "0xBC0C6BE8", "0xBC0C6BE8", "0xBC0C6BE8"},
    {0xE6C723EB, "0xE7CB8E2F", "0xE7CB8E2F", "0xE7CB8E2F"},
    {0xA82AAEF8, "0xE97D8B07", "0xE97D8B07", "0xE97D8B07"},
    {0xC90CB045, "0xF518F032", "0x143ADE4F", "0xF518F032"},
    {0xC10AE38A, "0xBA85D260", "0xBA85D260", "0xBA85D260"},
    {0xA038AC1D, "0x4E937275", "0x4E937275", "0x4E937275"},
    {0xAB30BA86, "0xA9ADA678", "0xA9ADA678", "0xA9ADA678"},
    {0x51B9CEB4, "0xE43AA821", "0xE43AA821", "0xE43AA821"},
    {0xBC739A75, "0x35D2B794", "0x35D2B794", "0x35D2B794"},
    {0x3580E071, "0x0A6CD599", "0x0A6CD599", "0x0A6CD599"},
    {0x40023181, "0xA21F22B2", "0xE6001B17", "0xA21F22B2"},
    {0x5B4288FA, "0x2D34B0C8", "0xC8F8C028", "0x2D34B0C8"},
    {0x9E85318E, "0xAB1B9DB3", "0xC8F8C028", "0xAB1B9DB3"},
    {0x767AF876, "0x27464A5E", "0xCCDD0C0A", "0x27464A5E"},
    {0x4A8A2D73, "0x3FFF0E2D", "0xCCDD0C0A", "0x3FFF0E2D"},
    {0x64E2D10E, "0x83598D66", "0x83598D66", "0x83598D66"},
    {0x24069D6F, "0x5CDF28ED", "0x512BAEB5", "0x5CDF28ED"},
    {0x04D74313, "0x6D0FF04B", "0x6D0FF04B", "0x6D0FF04B"},
    {0xBF972A57, "0xEC6AD8FD", "0x512BAEB5", "0xEC6AD8FD"},
    {0x7D0D6AAE, "0x07ACFA38", "0x07ACFA38", "0x07ACFA38"},
    {0x9CE73934, "0xDAF120C1", "0xDAF120C1", "0xDAF120C1"},
    {0x2E9AD343, "0xC6A4785B", "0xC6A4785B", "0xC6A4785B"},
    {0x9006DDC1, "0x8B8F432D", "0x4D084334", "0x8B8F432D"},
    {0x1E937D02, "0x5F4AE7B9", "0x5F4AE7B9", "0x5F4AE7B9"},
    {0x02D89377, "0x900BF652", "0x900BF652", "0x900BF652"},
    {0xCCCDF502, "0x4D084334", "0x4D084334", "0x4D084334"},
    {0xFE30D3AA, "0x0018A952", "0x0018A952", "0x0018A952"},
    {0x8A571D20, "0xCEF46B49", "0xCEF46B49", "0xCEF46B49"},
    {0xC8DC351C, "0x4A4D3B03", "0x4A4D3B03", "0x4A4D3B03"},
    {0xA3D087E0, "0x8DA04FDF", "0x8DA04FDF", "0x8DA04FDF"},
    {0x4AAD5602, "0x8D14CFE4", "0x8D14CFE4", "0x8D14CFE4"},
    {0x0EFCBAEF, "0x74ED2FE5", "0x74ED2FE5", "0x74ED2FE5"},
    {0x9737FFD0, "0x6CF9718D", "0xCCDD0C0A", "0x6CF9718D"},
    {0xD57E1F9A, "0xD3661F7E", "0xD3661F7E", "0xD3661F7E"},
    {0xA1B3E551, "0xAF6367FA", "0xCCDD0C0A", "0xAF6367FA"},
    {0x1E722157, "0x2180A887", "0xCCDD0C0A", "0x2180A887"},
    {0x81D9FD4C, "0xF1B62404", "0xCCDD0C0A", "0xF1B62404"},
    {0xC6C1BE17, "0x5B09A922", "0x5B09A922", "0x5B09A922"},
    {0x3A0F4AB6, "com_kbos_neighb", "com_kbos_neighb", "com_kbos_neighb"},
    {0x2A54BD24, "com_rob_driveprep", "com_rob_driveprep", "com_rob_driveprep"},
};
// Titles of our own, for steps that have none in storylist.h: the dream after the abduction, one for each home and character.
struct OwnTitle { uint32_t node; const char* title; };
inline const OwnTitle kOwnTitles[] = {
    {0x1E722157, "Alien Dream"},
    {0x4A8A2D73, "Alien Dream"},
    {0x55527DFA, "Alien Dream"},
    {0x767AF876, "Alien Dream"},
    {0x81D9FD4C, "Alien Dream"},
    {0x9737FFD0, "Alien Dream"},
    {0xA1B3E551, "Alien Dream"},
    {0xE329558E, "Alien Dream"},
};
inline const MoreId* moreId(uint32_t node) {
    for (const MoreId& m : kMoreIds)
        if (m.node == node) return &m;
    return nullptr;
}
inline const MoreId* moreId(const std::string& id) {
    for (const MoreId& m : kMoreIds)
        if (id == m.id) return &m;
    return nullptr;
}
inline std::string partsId(const std::string& id) { const MoreId* m = moreId(id); return m ? m->parts : id; }
inline std::string placeId(const std::string& id) { const MoreId* m = moreId(id); return m ? m->place : id; }
// The Story Recap has one text for each mission, with its own id.
inline std::string recapId(const std::string& id) {
    if (id.rfind("ant_", 0) == 0) return "ant_intro";  // one for all parts of Dubious Provenance
    return id.rfind("rob_boat_", 0) == 0 ? "rob_boat_j" : partsId(id);
}

inline uint32_t joaat(const std::string& t);  // in flow_read.h
// The number of an id: "0x..." is the number itself.
inline uint32_t idHash(const std::string& id) { return id.rfind("0x", 0) == 0 ? static_cast<uint32_t>(strtoul(id.c_str() + 2, nullptr, 16)) : joaat(id); }
