"""Regenerate optional villager guards from private native DOLs and symbol maps."""
import argparse, json, struct, pathlib
from functools import lru_cache
from profiles import symbol_rows
from signatures import norm
from map_profiles import checksum
ROOT = pathlib.Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--cf-decomp', type=pathlib.Path, required=True)
parser.add_argument('--usa-dol', type=pathlib.Path, required=True)
parser.add_argument('--pal-dol', type=pathlib.Path, required=True)
parser.add_argument('--output', type=pathlib.Path, default=ROOT/'src/villager_native.json')
args = parser.parse_args()
D = args.cf_decomp/'config'
P = ROOT/'src/regions' 
functions={
 'LIST':'getList__9dNpcSetupFPUl', 'INIT':'init__9dAnimal_cFUsUcPC9dLandID_cPC17dAnimalTemplate_c',
 'APPEARED':'setAppeared__14dAnimalBlock_cFUs',
 'REMOVE_MOVED':'removeMovedOut__14dAnimalBlock_cFUs','HOUSE':'hasNpcHouse__19dSaveBuildingList_cCFUl',
 'MOVING':'isMoving__9dAnimal_cFv','QUEST':'getBusyQuestKind__14dAnimalBlock_cFPC16dAnmPersonalID_cii',
 'ERRAND':'findErrandAll__14dPrivateData_cFP14dPrivateData_cP16dAnmPersonalID_ciUl',
 'UMBRELLA':'pickUmbrella__9dAnimal_cFv',
 'OUTDOOR':'addToOutdoorQueue__14dAnimalBlock_cFUl', 'CHECKSUM':'updateChecksum__13dAnimalSave_cFv',
 'CLEAR':'clear__9dAnimal_cFv', 'COMPACT':'compactOutdoorQueue__14dAnimalBlock_cFv',
 'REMOVE_HOUSE':'removeNpcHouse__19dSaveBuildingList_cFUl',
 'HOUSE_POS':'getNpcHousePos__19dSaveBuildingList_cCFPiPiUl',
 'SET_HOUSE_POS':'setPos__19dSaveBuildingList_cFiiQ25dItem4Item',
 'PUSH_MOVED':'pushMovedOut__14dAnimalBlock_cFUs',
}
extra_functions={
 'SD_FIRST':'FAFsfirst', 'SD_NEXT':'FAFsnext', 'SD_ERR':'FAErrnum',
 'LOCK_IDX':'getLostItemAnimalIdx__14dAnimalBlock_cFv',
 'LOCK_KEY':'fn_801423D8__12dLostQuest_cFv',
 'LOCK_SET':'set__12dLostQuest_cFRC7dTime_ciPCQ25dItem4Item',
 'LOCK_TIME':'setTime__12dLostQuest_cFRC7dTime_c',
 'SICK_IDX':'getSickAnimalIdx__14dAnimalBlock_cFv',
 'SICK_START':'start__12dQuestSick_cFi', 'SICK_CLEAR':'clear__12dQuestSick_cFv',
 'QUEST_START':'start__16dQuestVillager_cFiPC11dPlayerID_cPCQ25dItem4ItemP7dTime_cUcUc',
 'QUEST_CLEAR':'clear__16dQuestVillager_cFv', 'MEDICINE':'getMedicine__12dQuestSick_cFv',
 'CLEAR_PLACE_TIME':'clearPlaceChangeTime__9dAnimal_cFv',
 'MOOD_START':'startTimer__10dNpcMood_cFii',
 'MOOD_ENTRY':'getEntryByAnimal__4dNpcFPC16dAnmPersonalID_c',
 'MOOD_SET':'set__Q24dNpc7timer_cFiUs',
 'EDIT_HOUSE':'setNpcHouse__19dSaveBuildingList_cFUl',
 'EDIT_MOVING_IN':'setMovingIn__9dAnimal_cFv',
 'EDIT_BOX_FTR':'pickBoxedFtr__9dAnimal_cFv',
 'EDIT_NEW_MEMORY':'getNewMemoryIdx__9dAnimal_cFv',
 'EDIT_INIT_MEMORY':'init__15dAnimalMemory_cFPC13dPersonalID_cPC9dLandID_cPC7dTime_c',
 'EDIT_SITE':'isBuildSite__19dSaveBuildingList_cCFii',
 'GATHER_CONSTRUCT':'construct__8dActor_cFUsP7fBase_cUlPC7mVec3_cPC7mAng3_c',
 'GATHER_FREE':'canPutItemOnUnit__4dNpcFiiPCQ25dItem4ItemP9dFdBase_cUcii',
 'GATHER_CENTER':'getUnitCenterPos__9dFdBase_cFPQ34nw4r4math4VEC3ii',
 'GATHER_GROUND':'getGroundY__5dBGCFFPC7mVec3_ci',
}
quest_functions={'QUEST_NICK': 'setNickname__15dAnimalMemory_cFPCwUl', 'QUEST_GREET': 'setGreeting__15dAnimalMemory_cFPCwUl', 'QUEST_WISH_ITEM': 'isWishItem__12dQuestWish_cFPCQ25dItem4Itemi', 'QUEST_MATCH': 'isRequestMatch__9dAnimal_cFPCQ25dItem4ItemiUcUcPCQ25dItem4Item', 'QUEST_APPT_CAN': 'canStartAppointment__14dAnimalBlock_cFP14dPrivateData_cP7dTime_ci', 'QUEST_APPT_START': 'startAppointment__14dAnimalBlock_cFUcPC11dPlayerID_cPC16dAnmPersonalID_cUcUcP7dTime_c', 'QUEST_HIDE_CAN': 'canStartHideAndSeek__14dAnimalBlock_cFP14dPrivateData_c', 'QUEST_HIDE_ASK': 'canAskHideAndSeekById__14dAnimalBlock_cFPC16dAnmPersonalID_c', 'QUEST_OFFER_SET': 'set__12dQuestBase_cFiPCQ25dItem4ItemP7dTime_cUcUc', 'QUEST_OFFER_CLEAR': 'clear__12dQuestBase_cFv', 'QUEST_WISH_SET': 'set__12dQuestWish_cFi'}
extra_functions.update(quest_functions)
extra_branches={
 'SD_FIRST':(3,'pfstub_fsfirst'), 'SD_NEXT':(3,'pfstub_fsnext'), 'SD_ERR':(3,'pfstub_errnum'),
 'LOCK_TIME':(0,'set__12dTimeStamp_cFRC7dTime_c'),
 'MEDICINE':(1,'__ct__Q25dItem4ItemFi'), 'CLEAR_PLACE_TIME':(1,'reset__12dTimeStamp_cFv'),
}
@lru_cache(None)
def map_rows(config):
 return list(symbol_rows(D/config/'symbols.txt'))
@lru_cache(None)
def dol_bytes(path):
 return path.read_bytes()
def sym(r,s):
 config=r if '_' in r else r+'_00'
 hits=[(a,n) for k,sec,a,n in map_rows(config) if k==s and sec=='.text']
 assert len(hits)==1,(r,s,hits)
 return hits[0]
def dolwords(path,addr,n):
 b=dol_bytes(path); u=lambda p: struct.unpack_from('>I',b,p)[0]
 for i in range(7):
  start,sz,off=u(0x48+i*4),u(0x90+i*4),u(i*4)
  if start<=addr and addr+n<=start+sz:
   return struct.unpack_from('>'+'I'*(n//4),b,off+addr-start)
 raise ValueError((path,addr,n))
ref={'RUUE01':args.usa_dol,'RUUP01':args.pal_dol}
profiles={}
for p in sorted(P.glob('*.json')):
 r=p.stem; source='RUUP01' if r[3]=='P' else 'RUUE01'; rows={}
 for alias,s in (functions | extra_functions).items():
  a,n=sym(r,s); reference="RUUP01" if alias in quest_functions else source
  a0,n0=sym(reference,s)
  code=dolwords(ref[reference],a0,n0)
  # Full normalized routine AND exact layout-bearing member accesses, not just prologue.
  # Source map sizes must match; otherwise optional feature refuses to run.
  if n != n0: print('size differs',r,alias,hex(n),hex(n0))
  accesses=[w & 0xffff0000 if alias=="LIST" and i==1 else w for i,w in enumerate(code) if 32<=w>>26<=55 and (w>>16&31) not in (0,1,2,13)]
  rows[alias]=[a,n//4,checksum(map(norm,code)) if n==n0 else 0,checksum(accesses)]
 cfg=r if '_' in r else r+'_00'
 packs=[a for k,sec,a,n in symbol_rows(D/cfg/'symbols.txt') if k=='sPack__9dNpcSetup' and sec=='.bss']
 assert len(packs)==1, (r,packs)
 profiles[r]={'pack':packs[0], 'functions':{k:rows[k] for k in functions},
              'extra_functions':{k:rows[k] for k in extra_functions},
              'extra_branches':{k:[rows[k][0]+word*4,sym(r,dest)[0],int(k.startswith('SD_'))]
                                for k,(word,dest) in extra_branches.items()}}
args.output.write_text(json.dumps(profiles,indent=2,sort_keys=True)+'\n')
