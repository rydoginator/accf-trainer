#include <assert.h>
#include "../src/villager_policy.h"
static void put_be32(unsigned char *p, unsigned v) {
    p[0]=v>>24; p[1]=v>>16; p[2]=v>>8; p[3]=v;
}
int main(void) {
    unsigned char seen[VR_NPC_COUNT]={0};
    for (unsigned i=0;i<VR_VANILLA_COUNT;i++) assert(vr_accept_template(seen,i,0x50));
    assert(!vr_accept_template(seen,0,0));
    /* Model a 454-entry sparse Deluxe roster: never index by row number. */
    for(unsigned i=222;i<466;i++) assert(vr_accept_template(seen,i,0x10));
    assert(!vr_accept_template(seen,465,0x10));
    assert(!vr_accept_template(seen,65535,0));
    assert(!vr_accept_template(seen,511,0x60));
    unsigned char backup[VR_BACKUP_SIZE]={0}, town[0x15]={0};
    put_be32(backup,0x41564231u); put_be32(backup+4,VR_BACKUP_SIZE); put_be32(backup+8,3);
    town[1]=0x42; backup[25]=0x42; backup[VR_BACKUP_HEADER+100]=123;
    put_be32(backup+0x3c,vr_backup_checksum(backup));
    assert(vr_backup_valid(backup,sizeof(backup),3));
    assert(vr_backup_valid_any_slot(backup,sizeof(backup)));
    assert(!vr_backup_valid_any_slot(backup,sizeof(backup)-1));
    char first[VR_FILE_NAME], second[VR_FILE_NAME];
    vr_make_filename(first,"Bob",0x007d,1);
    vr_make_filename(second,"Bob",0x007d,2);
    assert(vr_filename_equal(first,"Bob-007D-0001.AVB"));
    assert(vr_filename_equal(second,"Bob-007D-0002.AVB"));
    assert(!vr_filename_equal(first,second));
    assert(vr_filename_valid(first));
    assert(vr_filename_valid("V123400.BAK"));
    assert(vr_filename_valid("BOB-00~1.AVB"));
    assert(!vr_filename_valid("../Bob.AVB"));
    assert(!vr_filename_valid("Bob\\other.AVB"));
    assert(!vr_filename_valid("Bob.txt"));
    vr_make_filename(second,"P. /?",0x01d1,9999);
    assert(vr_filename_equal(second,"P____-01D1-9999.AVB"));
    assert(vr_filename_valid(second));
    assert(vr_filename_equal(vr_place_name(0),"OUTSIDE"));
    assert(vr_filename_equal(vr_place_name(4),"ASLEEP"));
    assert(vr_backup_same_town(backup,town));
    assert(!vr_backup_valid(backup,sizeof(backup)-1,3));
    assert(!vr_backup_valid(backup,sizeof(backup),4));
    backup[VR_BACKUP_HEADER+100]^=1;
    assert(!vr_backup_valid(backup,sizeof(backup),3));
    backup[VR_BACKUP_HEADER+100]^=1;
    town[0]=1;
    assert(!vr_backup_same_town(backup,town));

    unsigned short ids[VR_NPC_COUNT]; short scores[VR_NPC_COUNT]; int count=0;
    for (int i=VR_NPC_COUNT-1;i>=0;i--) {
        assert(vr_valid_template_fields(i, 0x50));
        vr_rank_insert(ids,scores,&count,i,0);
    }
    assert(count==VR_NPC_COUNT);
    for(int i=0;i<count;i++) assert(ids[i]==i);
    vr_rank_insert(ids,scores,&count,0,2000); assert(count==VR_NPC_COUNT);
    assert(vr_valid_template_fields(465,0)); assert(!vr_valid_template_fields(VR_NPC_COUNT,0)); assert(!vr_valid_template_fields(1,0x60));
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
