"""Local Windows builder for the pinned IPA. Run from the project root."""
from pathlib import Path
import subprocess as sp,os,sys,zipfile,hashlib,secrets,shutil,struct,tempfile
from generic.immutable_output import publish_verified
from generic.arm64_image import audit_placement,elf,macho
root=Path(__file__).resolve().parent
os.chdir(root)
tools=Path(os.getenv('WOG_TOOLS',root.parent/'Shared/builder-cache/tools'))
bt=tools/'build-tools-36.0.0'
jdk=tools/'jdk25/bin'
jar=tools/'platform-36.1/android.jar'
ndk=tools/'ndk-r29-arm64/toolchains/llvm/prebuilt/windows-x86_64/bin'
objdump=Path(os.getenv('LLVM_OBJDUMP',Path.home()/'AppData/Local/Android/Sdk/ndk/29.0.14206865/toolchains/llvm/prebuilt/windows-x86_64/bin/llvm-objdump.exe'))
out=Path('work')
out.mkdir(exist_ok=True)
rel=Path('release');rel.mkdir(exist_ok=True)
def run(*args,output=None,env=None):
    print(args[0],flush=True)
    if output:
        with open(output,'wb') as f:sp.run(args,check=True,stdout=f,env=env)
    else:sp.run(args,check=True,env=env)
def java(tool,*args,**opts):
    if tool=='d8':return run(jdk/'java.exe','-cp',bt/'lib/d8.jar','com.android.tools.r8.D8',*args,**opts)
    run(jdk/'java.exe','-jar',bt/('lib/'+tool+'.jar'),*args,**opts)
if __name__=='__main__':
    if len(sys.argv)>1:raise SystemExit('Strict port. Only the diagnostic PIE is available. Use python -B build.py')
    sys.path[:0]=[str(root/'tools'),str(root/'strict')]
    from bootstrap import compile_probe
    compile_probe()
