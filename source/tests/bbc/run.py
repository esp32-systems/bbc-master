# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      run.py
#       Purpose :   Check tapes, turbo, and the RAM in a B's spare sockets, with BASIC.
#       Date :      26th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       python3 run.py      It needs build/roms/bbc. What BASIC finds out is written to memory, and looked at here.
#
# *******************************************************************************************
# *******************************************************************************************

import gzip,os,shutil,struct,subprocess,sys,tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE,"../../..")
PROGRAM = os.path.join(ROOT,"build/bbc")
ROMS = os.path.join(ROOT,"build/roms")
EMPTY = b"UEF File!\0\x0A\x00"
WHERE = 0x2F00                                                                  # Below any of the screens
wrong = 0

def Check(name,ok,why = ""):
    global wrong
    wrong += not ok
    print("{0:<48} {1} {2}".format(name,"ok" if ok else "WRONG","" if ok else why))

def Storage():
    storage = tempfile.mkdtemp()
    shutil.copytree(ROMS,storage,dirs_exist_ok = True)
    return storage

def Run(storage,frames,*options):
    dump = os.path.join(storage,"dump")
    subprocess.run([PROGRAM,"-storage",storage,"-headless","-speed","0","-frames",str(frames),"-dump",dump,*options],check = True,
                   stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL,env = dict(os.environ,SDL_AUDIODRIVER = "dummy"))
    return open(dump,"rb").read()

def BASIC(model,program,*options,frames = 900):
    """Run lines of BASIC, and give what they left at WHERE."""
    text = "".join("{0} {1}\\n".format(10 * i + 10,l) for i,l in enumerate(program))
    return Run(Storage(),frames,"-model",model,"-type",text + "RUN\\n",*options)[WHERE:WHERE + 16]

def Chunks(tape):
    p = 12
    while p < len(tape):
        kind,size = struct.unpack("<HI",tape[p:p + 6])
        yield kind,tape[p + 6:p + 6 + size]
        p += 6 + size

def Tapes(model):
    results,storage = [],Storage()
    file = os.path.join(storage,"t.uef")
    open(file,"wb").write(EMPTY)
    text = "10 REM {0}\\n20 ?&2F00=123:?&2F01=45\\n".format("X" * 200) + "*TAPE\\nSAVE \"TEST\"\\n\\n"
    Run(storage,4000,"-model",model,"-tape","/t.uef","-type",text)
    tape = open(file,"rb").read()
    data = b"".join(d for k,d in Chunks(tape) if k == 0x100)
    results.append((model + " : it saves a block, with its name",data.count(b"*TEST\0") == 1 and b"X" * 200 in data,str([ (hex(k),len(d)) for k,d in Chunks(tape) ])))
    #
    #       The same thing in other ways : compressed ; bytes one at a time with 2 stop bits, silence as a number, and at 300 baud.
    #
    slow = EMPTY + b"\x00\x00\x03\x00\x00\x00Hi\0" + b"\x17\x01\x02\x00\x00\x00" + struct.pack("<H",1200)
    for k,d in Chunks(tape):
        if k == 0x100: slow += b"\x04\x01" + struct.pack("<I",len(d) + 3) + b"\x08N\x02" + d
        elif k == 0x112: slow += b"\x16\x01\x04\x00\x00\x00" + struct.pack("<f",1.5)
        else: slow += struct.pack("<HI",k,len(d)) + d
    for name,what in (("as it is",tape),("compressed",gzip.compress(tape)),("from other chunks",slow)):
        file = os.path.join(storage,"x.uef")
        open(file,"wb").write(what)
        results.append((model + " : it loads " + name,Run(storage,3000,"-model",model,"-load",file)[WHERE:WHERE + 2] == b"\x7B\x2D",""))
    return results

def Turbo(model):
    count = [ "T=TIME:N%=0","REPEAT:N%=N%+1:UNTIL TIME>T+100","!&2F00=N%" ]
    real,fast = [ struct.unpack("<I",BASIC(model,count,*o)[:4])[0] for o in (("-speed","1"),("-speed","1","-turbo")) ]
    return [ (model + " : turbo is quicker, and its clock isn't",300 < real < 1500 and fast > real * 3,"{0} and {1}".format(real,fast)) ]

def Spare(model):
    program = [ "DIM C% 50:P%=C%","[OPT 2:LDA #4:STA &F4:STA &FE30:LDA #90:STA &9000:INC &9000","LDA &9000:STA &2F00:LDA #15:STA &F4:STA &FE30:RTS","]","CALL C%" ]
    return [ (model + " : there is RAM in socket 4",BASIC(model,program,frames = 2500)[0] == 91,"") ]

if not os.path.exists(os.path.join(ROMS,"bbc/mos320.ic24")): print("There are no ROMs, so nothing was checked");sys.exit(0)

with ThreadPoolExecutor(6) as pool:
    jobs = [ pool.submit(f,m) for f in (Tapes,Turbo,Spare) for m in ("master","b","b+") ]
    for j in jobs:
        for r in j.result(): Check(*r)
print("{0} wrong".format(wrong))
sys.exit(1 if wrong else 0)
