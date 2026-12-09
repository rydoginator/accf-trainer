#ifndef ACCF_VILLAGER_POLICY_H
#define ACCF_VILLAGER_POLICY_H
/* Native dAnimal.hpp, d_animal_id.hpp, d_save_town.hpp, d_save_building.hpp */
enum {
    VR_SLOTS = 10,
    VR_NPC_COUNT = 0xd2,
    VR_TEMPLATE_SIZE = 0x198,
    VR_RECORD_SIZE = 0x3040,
    VR_ID_OFFSET = 0x224c,
    VR_ID_SIZE = 0xc0,
    VR_NPC_OFFSET = VR_ID_OFFSET + 0xbc,
    VR_TOWN_ANIMALS = 0x21b20,
    VR_BUILDING_LIST = 0x5eb04
};
static int vr_safe_scene(unsigned scene_id) { return scene_id >= 1 && scene_id <= 0x10; }
static int vr_valid_template_fields(unsigned id, unsigned traits) {
    return id < VR_NPC_COUNT && (traits >> 4) < 6;
}
static int vr_contains_id(const unsigned short *residents, unsigned id) {
    for (int i = 0; i < VR_SLOTS; i++) if (residents[i] == id) return 1;
    return 0;
}
static void vr_rank_insert(unsigned short *ids, short *scores, int *count, int id, int score) {
    if (*count >= VR_NPC_COUNT || score < 0) return;
    int at = (*count)++;
    while (at > 0 && (scores[at-1] < score ||
           (scores[at-1] == score && ids[at-1] > id))) {
        scores[at] = scores[at-1]; ids[at] = ids[at-1]; at--;
    }
    scores[at] = score; ids[at] = id;
}
#endif
