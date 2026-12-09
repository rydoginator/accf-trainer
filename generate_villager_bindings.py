"""Regenerate optional villager guards from private native DOLs and symbol maps."""
import argparse, json, struct, pathlib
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
}
def sym(r,s):
 config=r if '_' in r else r+'_00'
 hits=[(a,n) for k,sec,a,n in symbol_rows(D/config/'symbols.txt') if k==s and sec=='.text']
 assert len(hits)==1,(r,s,hits)
 return hits[0]
def dolwords(path,addr,n):
 b=path.read_bytes(); u=lambda p: struct.unpack_from('>I',b,p)[0]
 for i in range(7):
  start,sz,off=u(0x48+i*4),u(0x90+i*4),u(i*4)
  if start<=addr and addr+n<=start+sz:
   return struct.unpack_from('>'+'I'*(n//4),b,off+addr-start)
 raise ValueError((path,addr,n))
ref={'RUUE01':args.usa_dol,'RUUP01':args.pal_dol}
profiles={}
for p in sorted(P.glob('*.json')):
 r=p.stem; source='RUUP01' if r[3]=='P' else 'RUUE01'; rows={}
 for alias,s in functions.items():
  a,n=sym(r,s); a0,n0=sym(source,s)
  code=dolwords(ref[source],a0,n0)
  # Full normalized routine AND exact layout-bearing member accesses, not just prologue.
  # Source map sizes must match; otherwise optional feature refuses to run.
  if n != n0: print('size differs',r,alias,hex(n),hex(n0))
  accesses=[w & 0xffff0000 if alias=="LIST" and i==1 else w for i,w in enumerate(code) if 32<=w>>26<=55 and (w>>16&31) not in (0,1,2,13)]
  rows[alias]=[a,n//4,checksum(map(norm,code)) if n==n0 else 0,checksum(accesses)]
 cfg=r if '_' in r else r+'_00'
 packs=[a for k,sec,a,n in symbol_rows(D/cfg/'symbols.txt') if k=='sPack__9dNpcSetup' and sec=='.bss']
 assert len(packs)==1, (r,packs)
 profiles[r]={'pack':packs[0], 'functions':rows}
args.output.write_text(json.dumps(profiles,indent=2,sort_keys=True)+'\n')
