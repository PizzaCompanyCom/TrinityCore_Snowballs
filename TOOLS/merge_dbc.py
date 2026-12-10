"""Python 3: append only festival records; never overwrite inputs. Spell string offsets relocated."""
import argparse, pathlib, struct
IDS={'Item':(900001,900002,900003),'Spell':(90001,90002,90003),'SpellVisual':(90000,), 'SpellVisualKit':(90000,90001)}
def read(p):
 b=p.read_bytes(); m,n,k,s,t=struct.unpack_from('<4sIIII',b); assert m==b'WDBC' and s==4*k and len(b)==20+n*s+t, str(p)
 rows=[list(struct.unpack_from('<'+'I'*k,b,20+i*s)) for i in range(n)]; strings=b[20+n*s:]; assert len({r[0] for r in rows})==n, 'duplicate IDs'; return k,rows,strings
def merge(src,dst,name):
 k,rows,strings=read(dst); q,ref,rs=read(src); assert k==q
 ids=IDS[name]; assert not set(ids)&{r[0] for r in rows}, 'ID collision: '+name
 if name=='Spell':
  assert not any(r[1]==9000 for r in rows), 'Spell category collision'
 for r in ref:
  if r[0] not in ids: continue
  if name=='Spell':
   # 3.3.5a localized Name, Rank, Description, Tooltip: 16 offsets each, followed by flags.
   for start in (136,153,170,187):
    for i in range(start,start+16):
     v=r[i]; assert v<len(rs) and (v==0 or rs[v-1]==0), (name,i,v)
     if v: r[i]=v+len(strings)
  rows.append(r)
 if name=='Spell': strings+=rs
 return struct.pack('<4sIIII',b'WDBC',len(rows),k,k*4,len(strings))+b''.join(struct.pack('<'+'I'*k,*r) for r in rows)+strings
if __name__=='__main__':
 p=argparse.ArgumentParser(); p.add_argument('input',type=pathlib.Path); p.add_argument('output',type=pathlib.Path); p.add_argument('--server',action='store_true'); a=p.parse_args(); assert not a.output.exists(), 'output must not exist'
 names=['Spell'] if a.server else list(IDS); ref=pathlib.Path(__file__).parent/'reference'; result={n:merge(ref/(n+'.dbc'),a.input/(n+'.dbc'),n) for n in names}; a.output.mkdir(parents=True)
 for n,b in result.items(): (a.output/(n+'.dbc')).write_bytes(b)
 print('Merged:', ', '.join(names))
