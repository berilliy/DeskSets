"""Validate a built DeskSets binary offline, including nested Windows resources."""
import hashlib,struct,subprocess,sys,xml.etree.ElementTree as ET
from pathlib import Path
exe=Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).resolve().parent.parent/'DeskSets.exe'
pe=exe.read_bytes()
def unpack(fmt,offset):return struct.unpack_from('<'+fmt,pe,offset)
def u32(at):return unpack('I',at)[0]
def u16(at):return unpack('H',at)[0]
def align(at):return (at+3)&~3
def wide(s):return (s+'\0').encode('utf-16le')
head=u32(0x3c)
assert pe[:2]==b'MZ' and pe[head:head+4]==b'PE\0\0' and u16(head+4)==0x8664
opt=head+24
assert u16(opt)==0x20b and u16(opt+68)==2 and u16(opt+70)&0x160==0x160
sections=opt+u16(head+20)
def offset(rva):
    for i in range(u16(head+6)):
        start,nbytes,filepos=unpack('III',sections+40*i+12)
        if start<=rva<start+nbytes:return rva-start+filepos
    raise ValueError('No section for RVA '+hex(rva))
assert offset(u32(opt+16))<len(pe)
root=offset(u32(opt+112+2*8))
def entries(pos,depth=0):
    assert depth<=2 and not u16(pos+12)
    result={}
    for i in range(u16(pos+14)):
        idx,loc=unpack('II',pos+16+i*8)
        if loc&0x80000000:result[idx]=entries(root+(loc&0x7fffffff),depth+1)
        else:
            rva,size=unpack('II',root+loc)
            begin=offset(rva)
            assert depth==2 and begin+size<=len(pe)
            result[idx]=(begin,size)
    return result
resources=entries(root)
def blob(t,n=1):
    begin,size=resources[t][n][0]
    return pe[begin:begin+size]
assert set(resources)=={3,14,16,24}
manifest=ET.fromstring(blob(24))
assert manifest.find('{*}assemblyIdentity').get('version')=='1.0.0.1'
assert manifest.find('.//{*}requestedExecutionLevel').get('level')=='asInvoker'
g=blob(14)
n=struct.unpack_from('<H',g,4)[0]
assert n==len(resources[3])==7
for i in range(n):
    w,h,_,_,plane,bpp,size,idx=struct.unpack_from('<BBBBHHIH',g,6+i*14)
    ico=blob(3,idx)
    assert len(ico)==size and w==h and plane==1 and bpp==32
    assert struct.unpack_from('<III',ico)==(40,w,h*2)
def vnode(start,end):
    length,n,kind=unpack('HHH',start)
    assert 6<=length<=end-start
    end=start+length
    i=start+6
    while i<end and u16(i):i+=2
    assert i<end
    key=pe[start+6:i].decode('utf-16le')
    val=align(i+2)
    tail=val+(n*2 if kind else n)
    assert tail<=end
    contents=pe[val:tail]
    kids={}
    i=align(tail)
    while i<end:
        label,child=vnode(i,end)
        kids[label]=child
        i=align(i+u16(i))
    return key,(contents,kids)
start,n=resources[16][1][0]
key,(fixed,v)=vnode(start,start+n)
assert key=='VS_VERSION_INFO' and len(fixed)==52 and u16(start)==n
assert struct.unpack('<13I',fixed)[:8]==(0xFEEF04BD,0x10000,0x10000,1,0x10000,1,63,2)
strings=v['StringFileInfo'][1]['040904B0'][1]
for k,value in [('FileDescription','DeskSets for Windows 11'),('OriginalFilename','DeskSets.exe'),('FileVersion','1.0.0.1'),('ProductVersion','1.0 RC1')]:
    assert strings[k][0]==wide(value)
assert v['VarFileInfo'][1]['Translation'][0]==struct.pack('<HH',0x409,1200)
imports=subprocess.check_output(['objdump','-p',str(exe)],text=True)
assert set(s.split('DLL Name: ')[1].strip().lower() for s in imports.splitlines() if 'DLL Name: ' in s)=={
    'kernel32.dll','user32.dll','ole32.dll','advapi32.dll','shell32.dll'}
for fn in ['CommandLineToArgvW','GetModuleFileNameW','RegDeleteKeyValueW','SHSetKnownFolderPath','CopyFileW']:
    assert fn in imports
assert 'DeleteFileW' not in imports and 'SetWindowsHookEx' not in imports
for label in ('Open desktop folder','Separate shared shortcuts…','Start with Windows','--desksets-startup','--check','Exit and restore main desktop'):
    assert wide(label) in pe
print('PASS PE: x64, GUI, version 1.0 RC1, manifest asInvoker, 7 icons, Windows imports.')
print('SHA256',hashlib.sha256(pe).hexdigest(),exe.name)
