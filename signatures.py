"""Resolve PowerPC locations from relocation-tolerant instruction signatures."""
import struct, collections

def u32(b,o):
    return struct.unpack_from('>I', b, o)[0]
def s16(w):
    return (w & 65535) - 65536 if w & 32768 else w & 65535
def words(b):
    return struct.unpack('>' + str(len(b) // 4) + 'I', b[:len(b) // 4 * 4])
def norm(w):
    op = w >> 26
    ra = w >> 16 & 31
    if op==18:
        return w & 0xfc000003
    if op==16:
        return w & 0xffff0003
    if op==15 and ra==0 and 0x8000<=w&65535<=0x9400:
        return w & 0xffff0000
    if op in (14,24,25) or (32<=op<=55 and ra not in (0,1)):
        return w & 0xffff0000
    return w
class Image:
    def __init__(self,b,sections):
        self.b = b
        self.sections = sections
        self.code = []
        for a,o,n,e in sections:
            if e and n:
                w = words(b[o:o + n])
                self.code.append((a, w, struct.pack('>' + str(len(w)) + 'I', *map(norm, w))))
    def word(self,a):
        for v,o,n,e in self.sections:
            if v<=a<=v+n-4:
                return u32(self.b, o + a - v)
        raise ValueError(f'unmapped {a:08x}')
    def loc(self,a):
        for v,w,n in self.code:
            if v<=a<v+len(n) and not (a-v)%4:
                return (v, w, n, (a - v) // 4)
        raise ValueError(f'not code {a:08x}')
    def matches(self,p):
        out = []
        for v,w,n in self.code:
            i = n.find(p)
            while i>=0:
                if not i%4:
                    out.append(v + i)
                if len(out)>16:
                    return out
                i = n.find(p, i + 1)
        return out
    def contains(self,a):
        return any((v <= a < v + n for (v, o, n, e) in self.sections))
class Dol(Image):
    def __init__(self,b):
        super().__init__(b, [(u32(b, 0x48 + i * 4), u32(b, i * 4), u32(b, 0x90 + i * 4), i < 7) for i in range(18) if u32(b, 0x90 + i * 4)])
        self.bss = u32(b, 0xd8)
        self.bss_size = u32(b, 0xdc)
    def contains(self,a):
        return super().contains(a) or self.bss <= a < self.bss + self.bss_size
class Rel(Image):
    def __init__(self,b):
        t = u32(b, 0x10)
        self.module = u32(b, 0)
        self.parts = [(u32(b, t + i * 8) & ~3, u32(b, t + i * 8 + 4)) for i in range(u32(b, 0xc))]
        (o, n) = self.parts[1]
        super().__init__(b, [(0, o, n, True)])
class Resolver:
    def __init__(self,r,t):
        self.r = r
        self.t = t
        self.cache = {}
    def code(self,a):
        if a in self.cache:
            return self.cache[a]
        (v, w, n, i) = self.r.loc(a)
        votes = collections.Counter()
        for size in (32,24,16,12,8,6):
            for shift in (0,-size//2,-size+1,2,-2,4,-4):
                j = i + shift
                if j<0 or j+size>len(w):
                    continue
                p = n[4 * j:4 * (j + size)]
                if len(set(words(p)))<4:
                    continue
                m = self.t.matches(p)
                if len(m)!=1 or self.r.matches(p)!=[v+4*j]:
                    continue
                b = m[0] - 4 * shift
                try:
                    if norm(self.t.word(b))==norm(w[i]):
                        votes[b] += size
                except ValueError:
                    pass
            if len(votes)==1 and sum(votes.values())>=24:
                break
        if len(votes)!=1:
            raise ValueError(f'code signature {a:08x}: {dict(votes)}')
        b = next(iter(votes))
        self.cache[a] = b
        return b
    def regs(self):
        a = self.code(0x8000421c)
        return tuple(((self.t.word(a + i) & 65535) << 16 | self.t.word(a + i + 4) & 65535 for i in (0, 8, 16)))
    def data(self,addresses):
        wanted = set(addresses)
        found = collections.defaultdict(collections.Counter)
        r = Resolver(self.r, self.r).regs()
        t = self.regs()
        for v,w,_ in self.r.code:
            for i,x in enumerate(w):
                op = x >> 26
                ra = x >> 16 & 31
                rt = x >> 21 & 31
                c = []
                if (op==14 or 32<=op<=55) and ra in (2,13):
                    k = 1 if ra == 2 else 2
                    a = r[k] + s16(x)
                    if a in wanted:
                        c.append((a, i, k, None))
                if op==15 and ra==0 and 0x8000<=x&65535<=0x807f:
                    hi = (x & 65535) << 16
                    for j in range(i+1,min(i+13,len(w))):
                        y = w[j]
                        o = y >> 26
                        rr = y >> 16 & 31
                        if rr==rt and (o==14 or 32<=o<=55):
                            a = hi + s16(y)
                        elif o==24 and ((y>>21)&31)==rt:
                            a = hi | y & 65535
                        else:
                            continue
                        if a in wanted:
                            c.append((a, j, None, i))
                for a,j,k,h in c:
                    if sum(found[a].values())>=6:
                        continue
                    try:
                        q = self.code(v + 4 * j)
                        y = self.t.word(q)
                        if k is not None:
                            b = t[k] + s16(y)
                        else:
                            z = self.code(v + 4 * h)
                            if q-z!=(j-h)*4:
                                continue
                            b = (self.t.word(z) & 65535) << 16
                            b = b | y & 65535 if y >> 26 == 24 else b + s16(y)
                        if self.t.contains(b):
                            found[a][b] += 1
                    except ValueError:
                        pass
        return {a: next(iter(found[a])) for a in wanted if len(found[a]) == 1}
