from pathlib import Path
import struct,zlib,hashlib
root=Path('D:/psv-AR-fp')
def unpack(b):
    u=lambda fmt,i:struct.unpack_from('<'+fmt,b,i)
    assert b[:4]==b'SCE\0' and u('Q',32)[0]==len(b)
    elf,ph,_,seg=u('4Q',64)
    n=u('H',elf+44)[0]
    assert n==3
    r=[]
    for j in range(n):
        header=u('8I',ph+32*j)
        size=header[4]
        off,length,c,e=u('4Q',seg+32*j)
        assert c in (1,2) and off+length<=len(b)
        raw=b[off:off+length]
        if c==2:
            obj=zlib.decompressobj();raw=obj.decompress(raw)+obj.flush()
            print(obj.eof,len(obj.unused_data),obj.unused_data[:16]);assert obj.eof and not any(obj.unused_data)
        assert len(raw)==size
        print(j,size,length,c)
        r.append((header,e,raw))
    return r
for id in ('214','215'):
    a=(root/('fp'+id)/'eboot.bin').read_bytes()
    b=(root/'size-probe'/(id+'.self')).read_bytes()
    assert unpack(a)==unpack(b)
    print(id,len(a),len(b),hashlib.sha256(b).hexdigest(),'segments PASS')

