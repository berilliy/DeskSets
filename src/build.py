"""Reproducible cross-build on Debian x86_64 with GCC 14, LLVM 19, binutils 2.44."""
from pathlib import Path
import re, subprocess as sp, tempfile, os, struct
import ctypes as c
from collections import defaultdict
os.chdir(Path(__file__).resolve().parent)

def translate(source):
    lines=[]; bss=[]; func=None; pro=False
    for line in source.splitlines():
        s=line.strip()
        if s.startswith(('.file','.local','.ident','.section\t.note')):continue
        if s.startswith('.comm'):
            name,size,align=s.split()[1].split(',')
            bss.extend(['.balign '+align,name+':','.zero '+size]);continue
        if s.startswith('.section\t.rodata'):
            lines.append('.section .rdata,"dr"');continue
        if s.startswith('.type'):
            if '@function' in s:
                func=s.split()[1].split(',')[0]
                lines.append('.seh_proc '+func)
            continue
        if s.startswith('.size'):
            if func:lines.append('.seh_endproc')
            func=None;continue
        if func and s==func+':':
            pro=True;lines.append(s);continue
        if pro and s.startswith('pushq'):
            lines.extend([s,'.seh_pushreg '+s.split()[1]]);continue
        if pro and s.startswith('subq') and s.endswith(', %rsp'):
            lines.extend([s,'.seh_stackalloc '+s.split('$')[1].split(',')[0]]);continue
        if pro:
            lines.append('.seh_endprologue');pro=False
        if s=="subq\t$-128, %rsp":
            # GCC -Os sometimes emits the shorter sub -128 epilogue.
            # Use an ADD encoding permitted by the x64 Windows unwinder.
            lines.append("addq $128, %rsp");continue
        assert not s.startswith('pushq') and not (s.startswith('subq') and s.endswith(', %rsp')),s
        lines.append(line.replace('@PLT','').replace('.string\t','.asciz\t').replace('.value\t','.short\t'))
    return lines+['.bss']+bss

def imports():
    by=defaultdict(list);out=[]
    for dll,f in re.findall(r'^API\((\w+), [^,]+, (\w+),',Path('win.h').read_text(),re.M):by[dll].append(f)
    for dll,fs in by.items():
        out+=['.section .idata$2,"dw"',f'.rva lookup_{dll}', '.long 0,0',f'.rva dll_{dll}, iat_{dll}',
              '.section .idata$6,"dw"',f'dll_{dll}: .asciz "{dll}.dll"']
        for f in fs:out+=['.balign 2',f'name_{f}: .short 0',f'.asciz "{f}"']
        for sec,label in [(4,'lookup'),(5,'iat')]:
            out+=[f'.section .idata${sec},"dw"',f'{label}_{dll}:']
            for f in fs:out += [f'{label}_{f}: .rva name_{f}', '.long 0']
            out+=['.quad 0']
        out+=['.text']
        for f in fs:out += [f'{f}: jmp *iat_{f}(%rip)']
    # A relocation for the image base, keeping ASLR enabled on fully PIC builds.
    return out+['.section .rdata,"dr"','.balign 8','.quad entry']

def ico(n):
    # Keep the two desktop frames recognizable at taskbar scale.
    def inside(x,y,x0,y0,w,h,r):
        u=max(x0+r-x,0,x-x0-w+r)
        v=max(y0+r-y,0,y-y0-h+r)
        return u*u+v*v<=r*r
    px=bytearray()
    for j in reversed(range(n)):
        for i in range(n):
            samples=[]
            for sy in (0.125,0.375,0.625,0.875):
                for sx in (0.125,0.375,0.625,0.875):
                    x,y=(i+sx)*16/n,(j+sy)*16/n
                    c=None
                    if inside(x,y,0,1,12,10,1.7):c=(20,58,109)
                    if inside(x,y,0.8,1.8,10.4,8.4,1.05):c=(87,219,243)
                    if inside(x,y,3,4,13,11,1.9):c=(11,47,99)
                    if inside(x,y,3.7,4.7,11.6,9.6,1.32):c=(249,253,255)
                    if inside(x,y,5,6,9,6,0.55):
                        c=(18,round(136-9*(y-6)),round(249-3*(y-6)))
                    if c:samples.append(c)
            if not samples:px+=bytes(4)
            else:
                rgb=[round(sum(t)/len(samples)) for t in zip(*samples)]
                px+=bytes(rgb[::-1]+[round(255*len(samples)/16)])
    mask=bytearray(n*((n+31)//32)*4)
    for j in range(n):
        for i in range(n):
            if not px[(j*n+i)*4+3]:
                mask[j*((n+31)//32)*4+i//8]|=0x80>>(i%8)
    return struct.pack('<IIIHHIIIIII',40,n,n*2,1,32,0,len(px),0,0,0,0)+px+mask

def version_info():
    def pad(value):return value+bytes(-len(value)%4)
    def wide(text):return (text+'\0').encode('utf-16le')
    def block(key, kind=1, value=b'', children=()):
        if isinstance(value,str):value=wide(value)
        body=pad(struct.pack('<HHH',0,len(value)//(2 if kind else 1),kind)+wide(key))+value
        for child in children:body=pad(body)+child
        return struct.pack('<H',len(body))+body[2:]
    items={
        'FileDescription':'DeskSets for Windows 11',
        'FileVersion':'1.0.0.1',
        'InternalName':'DeskSets',
        'OriginalFilename':'DeskSets.exe',
        'ProductName':'DeskSets',
        'ProductVersion':'1.0 RC1',
    }
    strings=block('040904B0',children=[block(k,value=v) for k,v in items.items()])
    version=struct.pack('<13I',0xFEEF04BD,0x10000,0x10000,1,0x10000,1,0x3F,2,0x40004,1,0,0,0)
    translations=block('Translation',0,struct.pack('<HH',0x409,1200))
    return block('VS_VERSION_INFO',0,version,[
        block('StringFileInfo',children=[strings]),
        block('VarFileInfo',children=[translations])])

def resources():
    sizes=[16,20,24,32,40,48,64]
    icons=[ico(n) for n in sizes]
    group=struct.pack('<HHH',0,1,len(icons))+b''.join(struct.pack('<BBBBHHIH',n,n,0,0,1,32,len(data),i+1) for i,(n,data) in enumerate(zip(sizes,icons)))
    manifest=b'''<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
<assemblyIdentity version="1.0.0.1" processorArchitecture="amd64" name="DeskSets.Lite" type="win32"/>
<trustInfo xmlns="urn:schemas-microsoft-com:asm.v3"><security><requestedPrivileges>
<requestedExecutionLevel level="asInvoker" uiAccess="false"/>
</requestedPrivileges></security></trustInfo>
<application xmlns="urn:schemas-microsoft-com:asm.v3"><windowsSettings>
<dpiAwareness xmlns="http://schemas.microsoft.com/SMI/2016/WindowsSettings">PerMonitorV2</dpiAwareness>
</windowsSettings></application>
<compatibility xmlns="urn:schemas-microsoft-com:compatibility.v1"><application>
<supportedOS Id="{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}"/></application></compatibility>
</assembly>'''
    data={3:icons,14:[group],16:[version_info()],24:[manifest]}
    out=['.section .rsrc,"dr"','root:']
    def directory(items):
        out.extend(['.long 0,0,0',f'.short 0,{len(items)}'])
        for id,label,child in items:out.append(f'.long {id},{label}-root+'+('0x80000000' if child else '0'))
    directory([(k,f't_{k}',True) for k in data])
    for k,ds in data.items():
        out.append(f't_{k}:')
        directory([(i+1,f'res_{k}_{i}',True) for i in range(len(ds))])
        for i,d in enumerate(ds):
            name=f'{k}_{i}'
            out.append(f'res_{name}:')
            directory([(0,'data_'+name,False)])
            out.extend([f'data_{name}: .rva blob_{name}',f'.long {len(d)},0,0'])
    for k,ds in data.items():
        for i,d in enumerate(ds):
            out.append(f'blob_{k}_{i}:')
            for j in range(0,len(d),64):out.append('.byte '+','.join(map(str,d[j:j+64])))
            out.append('.balign 4')
    return out

def assemble(asm,obj):
    llvm=c.CDLL('libLLVM.so.19.1')
    ptr,st,num=c.c_void_p,c.c_char_p,c.c_int
    def fn(name,t,*args):
        f=getattr(llvm,'LLVM'+name);f.argtypes=args;f.restype=t;return f
    for name in ['TargetInfo','Target','TargetMC','AsmParser','AsmPrinter']:fn('InitializeX86'+name,None)()
    t=b'x86_64-pc-windows-msvc'
    m=fn('ModuleCreateWithName',ptr,st)(b'DeskSets')
    fn('SetTarget',None,ptr,st)(m,t)
    fn('SetModuleInlineAsm2',None,ptr,st,c.c_size_t)(m,asm,len(asm))
    target=ptr();err=st()
    if fn('GetTargetFromTriple',num,st,ptr,ptr)(t,c.byref(target),c.byref(err)):raise ValueError(err.value)
    tm=fn('CreateTargetMachine',ptr,ptr,st,st,st,num,num,num)(target,t,b'generic',b'',2,0,0)
    if fn('TargetMachineEmitToFile',num,ptr,ptr,st,num,ptr)(tm,m,os.fsencode(obj),1,c.byref(err)):raise ValueError(err.value)

with tempfile.TemporaryDirectory(dir='.') as tmp:
    s=Path(tmp)/'app.s';o=s.with_suffix('.obj')
    flags='-std=c11 -Os -ffreestanding -fshort-wchar -mabi=ms -maccumulate-outgoing-args -mgeneral-regs-only -fno-stack-protector -mno-red-zone -fpie -fno-shrink-wrap -fno-asynchronous-unwind-tables -fno-schedule-insns2 -fno-optimize-sibling-calls -fno-jump-tables -fno-toplevel-reorder -Wall -Wextra -Werror -Wframe-larger-than=3200'
    sp.run(['gcc','-S','app.c','-o',s,*flags.split()],check=True)
    assemble(('\n'.join(translate(s.read_text())+imports()+resources())+'\n').encode(),o)
    sp.run(['ld','-mi386pep','--entry','entry','--subsystem','windows:6.02','--no-insert-timestamp','--dynamicbase','--high-entropy-va','--nxcompat','--disable-auto-import','--strip-all','-o','../DeskSets.exe',o],check=True)
