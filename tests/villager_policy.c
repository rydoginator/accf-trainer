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
    unsigned char backup[VR_BACKUP_SIZE]={0}, town[VR_LAND_ID_SIZE]={0};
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
    assert(!vr_backup_valid(backup,sizeof(backup)-1,3));
    assert(!vr_backup_valid(backup,sizeof(backup),4));
    backup[VR_BACKUP_HEADER+100]^=1;
    assert(!vr_backup_valid(backup,sizeof(backup),3));
    backup[VR_BACKUP_HEADER+100]^=1;
    town[0]=1;
    /* Backups from another town remain valid. Copy to destination storage,
     * then rebind current town without altering origin or backup checksum. */
    assert(vr_backup_valid_any_slot(backup,sizeof(backup)));
    unsigned char resident[VR_RECORD_SIZE];
    unsigned char *draft=backup+VR_BACKUP_HEADER;
    for (unsigned i=0;i<VR_ID_SIZE;i++) draft[VR_ID_OFFSET+i]=(unsigned char)(i+3);
    put_be32(backup+0x3c,vr_backup_checksum(backup));
    for (unsigned i=0;i<VR_RECORD_SIZE;i++) resident[i]=draft[i];
    town[VR_LAND_ID_SIZE-1]=0xa5;
    vr_rebind_current_town(resident,town);
    for (unsigned i=0;i<VR_RECORD_SIZE;i++) {
        unsigned char expected=(i>=VR_ID_OFFSET && i<VR_ID_OFFSET+VR_LAND_ID_SIZE)
            ? town[i-VR_ID_OFFSET] : draft[i];
        assert(resident[i]==expected);
    }
    assert(vr_backup_valid_any_slot(backup,sizeof(backup)));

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
    for(int i=-1;i<=10;i++) assert(vr_house_scene(i)==(i>=0 && i<10 ? 0x11+i : -1));
    for(unsigned i=0;i<0x100;i++) assert(vr_live_profile(i)==(i>=0x4c && i<=0x54));
    for(unsigned i=0;i<0x100;i++) assert(vr_home_place(i)==(i>=1 && i<=4));
    for (int selected=-2; selected<=VR_SLOTS; ++selected) {
        int matched=0;
        for (int candidate=-1; candidate<=VR_SLOTS; ++candidate) {
            int expected=candidate>=0 && candidate<VR_SLOTS &&
                (selected==VR_GATHER_ALL || selected==candidate);
            assert(vr_gather_matches(selected,candidate)==expected);
            matched+=vr_gather_matches(selected,candidate);
        }
        assert(matched==(selected==VR_GATHER_ALL ? VR_SLOTS : (selected>=0 && selected<VR_SLOTS)));
    }
    assert(!vr_pointer_reclaim(6.f,6.f));
    assert(!vr_pointer_reclaim(31.f,0.f));
    assert(vr_pointer_reclaim(32.f,0.f));
    for (int m=0;m<4;m++) {
        assert(vr_mood_step(m,1)==(m+1)%4);
        assert(vr_mood_step(m,-1)==(m+3)%4);
    }
    assert(vr_mood_step(4,1)==0 && vr_mood_step(4,-1)==3);
    { int p=0,r=0;
      vr_scroll_step(&p,&r,VR_PROPERTY_ROWS,7,0,-1);
      assert(p==2 && r==0);
      assert(vr_scroll_rows(p,VR_PROPERTY_ROWS,7,0)==1);
      vr_scroll_step(&p,&r,VR_PROPERTY_ROWS,7,0,1);
      assert(p==0 && r==0);
      r=VR_PROPERTY_MOVING_IN;
      vr_scroll_step(&p,&r,VR_PROPERTY_ROWS,7,0,1);
      assert(p==1 && r==0);
      vr_scroll_step(&p,&r,VR_PROPERTY_ROWS,7,0,-1);
      assert(p==0 && r==VR_PROPERTY_MOVING_IN); }
    assert(vr_appointment_valid(12,30,12,31));
    assert(!vr_appointment_valid(12,30,12,30));
    assert(!vr_appointment_valid(12,30,22,0));
    assert(!vr_appointment_valid(5,0,5,59));
    assert(vr_locked_out(6,0) && vr_locked_out(6,1));
    assert(!vr_locked_out(6,2) && !vr_locked_out(5,0) && !vr_locked_out(21,0));
    /* Traverse every visible row in both directions, including empty lists,
     * repeated actions, partial final pages, and single-page submenus. */
    for (int fixed=0; fixed<=1; ++fixed) {
        for (int size=6; size<=7; ++size) {
            for (int n=0; n<=VR_FILE_LIMIT; ++n) {
                int last=n ? (n-1)/size : 0;
                int page=0, row=0, steps=0;
                for (int pg=0; pg<=last; ++pg) {
                    int rows=n-pg*size;
                    if (rows>size) rows=size;
                    rows+=fixed;
                    if (rows<1) rows=1;
                    assert(vr_scroll_rows(pg,n,size,fixed)==rows);
                    for (int r=0; r<rows; ++r) {
                        assert(page==pg && row==r);
                        vr_scroll_step(&page,&row,n,size,fixed,1);
                        ++steps;
                    }
                }
                assert(page==0 && row==0);
                for (int pg=last; pg>=0; --pg) {
                    for (int r=vr_scroll_rows(pg,n,size,fixed)-1; r>=0; --r) {
                        vr_scroll_step(&page,&row,n,size,fixed,-1);
                        assert(page==pg && row==r);
                        --steps;
                    }
                }
                assert(page==0 && row==0 && steps==0);
            }
        }
    }
    assert(vr_mood_frames(0)==3600 && vr_mood_frames(1)==3600);
    assert(vr_mood_frames(18)==64800 && vr_mood_frames(19)==64800);
    unsigned char clone[VR_ID_SIZE]={0}, original[VR_ID_SIZE]={0};
    original[0xbc]=clone[0xbc]=0x12; original[0xbd]=clone[0xbd]=0x34;
    assert(vr_identity_equal(clone,original));
    vr_clone_origin(clone,1);
    assert(!vr_identity_equal(clone,original));
    assert(clone[0x16]==0x80 && clone[0x17]==1);
    vr_clone_origin(original,1);
    assert(vr_identity_equal(clone,original));
    clone[0x15]=2; assert(vr_identity_equal(clone,original));
    clone[0x14]=2; assert(!vr_identity_equal(clone,original));
    int page=99,row=99;
    vr_scroll_step(&page,&row,0,6,1,1);
    assert(page==0 && row==0);
    page=1; row=0;
    vr_scroll_step(&page,&row,10,6,1,-1);
    assert(page==0 && row==6);
    page=0; row=0;
    vr_scroll_step(&page,&row,10,6,1,-1);
    assert(page==1 && row==4);
    return 0;
}
