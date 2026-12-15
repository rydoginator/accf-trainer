/* Native villager quests and per-player speech. Included after friend_record. */
static int vr_appointment_hour=12, vr_appointment_minute=0, vr_appointment_kind=17;
static u8 vr_quest_identity[VR_ID_SIZE], vr_quest_player[0x2c];
static int vr_quest_slot=-1;
static int vr_new_ready(u32 address) {
    for (unsigned i=0;i<sizeof(vr_quest_checks)/sizeof(*vr_quest_checks);i++)
        if (vr_quest_checks[i][0]==address) return vr_check_table(vr_quest_checks+i,1);
    return 0;
}
static int vr_capture_quest(u8 *p) {
    u8 *player=priv();
    if (!p || !player) return 0;
    vr_quest_slot=villager_slot;
    memcpy(vr_quest_identity,p+VR_ID_OFFSET,VR_ID_SIZE);
    memcpy(vr_quest_player,player+TR_PLAYER_ID,sizeof(vr_quest_player));
    return 1;
}
static int vr_quest_context(u8 *p) {
    u8 *player=priv();
    if (!p || !player || vr_quest_slot!=villager_slot || trainer_dialogue_visible() ||
        !vr_same_identity(vr_quest_identity,p+VR_ID_OFFSET)) return 0;
    for (unsigned i=0;i<sizeof(vr_quest_player);i++)
        if (vr_quest_player[i]!=B(player,TR_PLAYER_ID+i)) return 0;
    return 1;
}
static int vr_quest_free(u8 *t,u8 *p) {
    return vr_native_ready() && B(p,0x2bf0)==21 && !FN(VR_NATIVE_MOVING,int (*)(void *))(p) &&
        FN(VR_NATIVE_QUEST,int (*)(void *,void *,int,int))(t+VR_TOWN_ANIMALS,p+VR_ID_OFFSET,2,1)==21;
}
static int vr_request_kind(u16 item) {
    if (!bank() || !vr_new_ready(VR_NATIVE_QUEST_WISH_ITEM)) return -1;
    for (int k=0;k<4;k++)
        if (FN(VR_NATIVE_QUEST_WISH_ITEM,int (*)(const u16 *,int))(&item,k)) return k;
    return -1;
}
static const char *vr_request_item(u8 *t,u8 *p,u16 item) {
    if (!vr_quest_context(p)) return "PLAYER OR VILLAGER CHANGED";
    if (!vr_properties_ready() || !vr_quest_free(t,p)) return "VILLAGER BUSY OR SIGNATURE MISMATCH";
    int k=vr_request_kind(item);
    if (k<0 || !vr_new_ready(VR_NATIVE_QUEST_MATCH) || !vr_new_ready(VR_NATIVE_QUEST_WISH_SET)) return "INVALID REQUEST ITEM OR SIGNATURE";
    if (!FN(VR_NATIVE_QUEST_MATCH,int (*)(void *,const u16 *,int,u8,u8,const u16 *))(p,&item,k,0,0,&item))
        return "ITEM DOES NOT MATCH NATIVE REQUEST";
    Calendar *now=current_time();
    if (!now || !valid_time(now)) return "GAME CLOCK NOT READY";
    u8 *q=p+0x2be6;
    /* Native start sets the player participation flag; its return register is
     * always zero on PAL, so validate the record rather than that register. */
    FN(VR_NATIVE_QUEST_START,void (*)(void *,int,const void *,const u16 *,void *,u8,u8))
        (q,k,priv()+TR_PLAYER_ID+0x16,&item,now,6,0);
    if (B(q,0xa)!=k || !B(q,0x7c)) return "NATIVE REQUEST INIT FAILED";
    B(q,0x7d)=0; B(q,0x7e)=0;
    FN(VR_NATIVE_QUEST_WISH_SET,void (*)(void *,int))(p+0x2be4,k);
    FN(VR_NATIVE_CHECKSUM,void (*)(void *))(t+VR_TOWN_ANIMALS);
    return 0;
}
static int vr_pending_kind(u8 *p) {
    u8 *entry=villager_mood_entry(p);
    return entry?B(entry,0x248):-1;
}
static const char *vr_offer(u8 *t,u8 *p,int kind) {
    u8 *player=priv(), *entry=villager_mood_entry(p);
    if (!player || !entry || trainer_dialogue_visible() || !vr_new_ready(VR_NATIVE_QUEST_OFFER_SET) ||
        !vr_new_ready(VR_NATIVE_QUEST_OFFER_CLEAR)) return "OUTDOOR TOWN / NATIVE OFFER REQUIRED";
    u8 *q=entry+0x23e;
    if (B(q,0xa)==kind) {
        FN(VR_NATIVE_QUEST_OFFER_CLEAR,void (*)(void *))(q);
        return 0;
    }
    if (!vr_quest_free(t,p) || B(q,0xa)!=21) return "VILLAGER ALREADY HAS A QUEST OR OFFER";
    Calendar *now=current_time();
    if (!now || !valid_time(now)) return "GAME CLOCK NOT READY";
    if (kind==20) {
        if (!vr_new_ready(VR_NATIVE_QUEST_HIDE_CAN) || !vr_new_ready(VR_NATIVE_QUEST_HIDE_ASK)) return "HIDE AND SEEK SIGNATURE MISMATCH";
        if (now->hour<6 || now->hour>=22 ||
            !FN(VR_NATIVE_QUEST_HIDE_CAN,int (*)(void *,void *))(t+VR_TOWN_ANIMALS,player) ||
            !FN(VR_NATIVE_QUEST_HIDE_ASK,int (*)(void *,const void *))(t+VR_TOWN_ANIMALS,p+VR_ID_OFFSET))
            return "NATIVE HIDE AND SEEK CONDITIONS NOT MET";
    }
    /* This is the game's pending offer, not a fake accepted quest. Native
     * dialogue selects participants, handles the scene, or gives the package. */
    u16 empty=0xfff1;
    FN(VR_NATIVE_QUEST_OFFER_SET,void (*)(void *,int,const u16 *,void *,u8,u8))(q,kind,&empty,now,2,0);
    return B(q,0xa)==kind?0:"NATIVE OFFER INIT FAILED";
}
static const char *vr_appointment(u8 *t,u8 *p) {
    if (!vr_quest_context(p)) return "PLAYER OR VILLAGER CHANGED";
    if (!vr_quest_free(t,p) || !vr_new_ready(VR_NATIVE_QUEST_APPT_CAN) ||
        !vr_new_ready(VR_NATIVE_QUEST_APPT_START)) return "VILLAGER BUSY OR SIGNATURE MISMATCH";
    Calendar *now=current_time();
    if (!now || !valid_time(now) || !vr_appointment_valid(now->hour,now->min,vr_appointment_hour,vr_appointment_minute))
        return "CHOOSE A LATER TIME TODAY (06:00-21:59)";
    u8 *block=t+VR_TOWN_ANIMALS, *player=priv();
    if (!FN(VR_NATIVE_QUEST_APPT_CAN,int (*)(void *,void *,void *,int))(block,player,now,vr_appointment_kind))
        return "NATIVE APPOINTMENT CONDITIONS NOT MET";
    if (!FN(VR_NATIVE_QUEST_APPT_START,int (*)(void *,u8,const void *,const void *,u8,u8,void *))
        (block,vr_appointment_kind,player+TR_PLAYER_ID+0x16,p+VR_ID_OFFSET,vr_appointment_hour,vr_appointment_minute,now))
        return "NATIVE APPOINTMENT INIT FAILED";
    FN(VR_NATIVE_CHECKSUM,void (*)(void *))(block);
    return 0;
}
static unsigned vr_speech_mask(int greeting) { return greeting?0x08000000u:0x04000000u; }
static int vr_speech_read(u8 *p,int greeting,char *out) {
    u8 *m=friend_record(p,0); int n=0;
    if (m && (W(m,0)&vr_speech_mask(greeting))) {
        int offset=greeting?0x62:0x50, limit=greeting?16:8;
        for (;n<limit && H(m,offset+2*n);n++) {
            u16 c=H(m,offset+2*n);
            out[n]=c>=32 && c<127?(char)c:'?';
        }
    }
    out[n]=0;
    return n;
}
static const char *vr_speech_submit(int greeting,const char *s) {
    u8 *t=town_data(), *p=town_animal(t);
    if (!t || !vr_quest_context(p)) return "PLAYER OR VILLAGER CHANGED";
    u32 address=greeting?VR_NATIVE_QUEST_GREET:VR_NATIVE_QUEST_NICK;
    u16 text[17]; for (unsigned i=0;i<17;i++) ((volatile u16 *)text)[i]=0;
    unsigned n=0,limit=greeting?16:8;
    for (;s[n];n++) {
        if (n>=limit || (unsigned char)s[n]<32 || (unsigned char)s[n]>=127) return "TEXT TOO LONG OR UNSUPPORTED CHARACTER";
        text[n]=(u16)s[n];
    }
    if (!vr_new_ready(address) || !vr_native_ready()) return "SPEECH SIGNATURE MISMATCH";
    u8 *m=friend_record(p,n!=0);
    if (!m) return n?"NO FRIENDSHIP RECORD AVAILABLE":0;
    FN(address,void (*)(void *,const u16 *,u32))(m,text,n);
    if (!n) W(m,0)&=~vr_speech_mask(greeting);
    FN(VR_NATIVE_CHECKSUM,void (*)(void *))(t+VR_TOWN_ANIMALS);
    return 0;
}
/* The flea is a live NPC-out REL component, not a saved resident flag.
 * Match the exact PAL retail isItchy / retire code in the linked module.
 * No fixed RAM address, no custom insect actor or effects. */
static u32 vr_flea_retire(void) {
    static const u32 itchy[]={0x80032a54,0x7c000034,0x5403d97e,0x4e800020};
    static const u32 retire[]={0x9421fff0,0x7c0802a6,0x90010014,0x85830004,0x818c0018,0x7d8903a6,0x4e800421,0x80010014,0x38600001,0x7c0803a6,0x38210010,0x4e800020};
    u8 *module=*(u8 *volatile *)0x800030c8u;
    for (int m=0;m<256 && ptr(module,0x20);m++,module=(u8 *)W(module,4)) {
        if (W(module,0)!=22 || W(module,0xc)<2 || W(module,0xc)>64) continue;
        u8 *sections=(u8 *)W(module,0x10);
        if (!ptr(sections,W(module,0xc)*8)) continue;
        u32 start=W(sections,8)&~3u,size=W(sections,12);
        if (!(W(sections,8)&1) || size<sizeof(retire) || size>0x40000 || !ptr((void *)start,size)) continue;
        const volatile u32 *code=(const volatile u32 *)start;
        u32 match=0;
        for (u32 i=0;i<=size/4-sizeof(retire)/4;i++) {
            if (code[i]!=itchy[0] || i+0xd4c4/4+sizeof(retire)/4>size/4) continue;
            unsigned j=1;
            for (;j<sizeof(itchy)/4 && code[i+j]==itchy[j];j++) {}
            if (j!=sizeof(itchy)/4) continue;
            u32 k=i+0xd4c4/4;
            for (j=0;j<sizeof(retire)/4 && code[k+j]==retire[j];j++) {}
            if (j!=sizeof(retire)/4) continue;
            if (match) return 0;
            match=start+k*4;
        }
        return match;
    }
    return 0;
}
static u8 *vr_flea_actor(u8 *p) {
    u8 *a=villager_live_actor(p);
    return a && scene()==0 && H(a,8)==0x4c && ptr(a,0x2ad8) && B(a,0x1c38) && W(a,0x2a54)<2?a:0;
}
static const char *vr_toggle_flea(u8 *p) {
    u8 *a=vr_flea_actor(p);
    if (!a || trainer_dialogue_visible()) return "LOADED OUTDOOR VILLAGER REQUIRED";
    u32 retire=vr_flea_retire();
    if (!retire) return "NPC FLEA SIGNATURE MISMATCH";
    u8 *flea=a+0x2a54;
    if (W(flea,0)==0) {
        FN(retire,int (*)(void *))(flea);
        W(flea,0)=1;
    } else W(flea,0)=0;
    W(flea,0x80)=0; /* native execute starts its next effect when timer is zero */
    return 0;
}
