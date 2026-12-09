#include <assert.h>
#include "../src/villager_policy.h"
int main(void) {
    unsigned short ids[VR_NPC_COUNT]; short scores[VR_NPC_COUNT]; int count=0;
    for (int i=VR_NPC_COUNT-1;i>=0;i--) {
        assert(vr_valid_template_fields(i, 0x50));
        vr_rank_insert(ids,scores,&count,i,0);
    }
    assert(count==210);
    for(int i=0;i<count;i++) assert(ids[i]==i);
    vr_rank_insert(ids,scores,&count,0,2000); assert(count==210);
    assert(!vr_valid_template_fields(210,0)); assert(!vr_valid_template_fields(1,0x60));
    unsigned short residents[VR_SLOTS]={0,1,2,3,4,5,0xffff,0xffff,0xffff,209};
    assert(vr_contains_id(residents,0)); assert(vr_contains_id(residents,209));
    assert(!vr_contains_id(residents,17));
    count=0;
    vr_rank_insert(ids,scores,&count,12,5); vr_rank_insert(ids,scores,&count,3,5);
    vr_rank_insert(ids,scores,&count,10,2000); vr_rank_insert(ids,scores,&count,2,-1);
    assert(count==3 && ids[0]==10 && ids[1]==3 && ids[2]==12);
    for(int i=0;i<68;i++) assert(vr_safe_scene(i)==(i>=1 && i<=16));
    return 0;
}
