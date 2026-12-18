"""Build only the local OpenAL dependency. No network access. Requires the official source tarball."""
import os,subprocess,hashlib,tarfile,shutil
from pathlib import Path
name='openal-soft-1.24.3'
digest='cb5e6197a1c0da0edcf2a81024953cc8fa8545c3b9474e48c852af709d587892'
base=Path('work/strict')
def build():
    source=base/name
    packed=base/(name+'.tar.bz2')
    if hashlib.sha256(packed.read_bytes()).hexdigest()!=digest:raise ValueError('OpenAL source hash')
    if not source.exists():
        with tarfile.open(packed) as t:t.extractall(base,filter='data')
    sdk=Path(os.environ.get('WOG_NDK',Path.home()/'AppData/Local/Android/Sdk/ndk/29.0.14206865'))
    cmake=Path(os.environ.get('WOG_TOOLS','../Shared/builder-cache/tools'))/'cmake-3.22.1/bin'
    output=base/'provider'
    run=lambda *args:subprocess.run([cmake/'cmake.exe',*args],check=True)
    run('-G','Ninja','-S',source,'-B',output,'-DCMAKE_TOOLCHAIN_FILE='+str(sdk/'build/cmake/android.toolchain.cmake'),
        '-DCMAKE_MAKE_PROGRAM='+str((cmake/'ninja.exe').resolve()),'-DCMAKE_BUILD_TYPE=Release',
        '-DANDROID_ABI=arm64-v8a','-DANDROID_PLATFORM=android-30','-DANDROID_STL=c++_static',
        '-DLIBTYPE=SHARED','-DALSOFT_REQUIRE_OPENSL=ON','-DALSOFT_BACKEND_WAVE=OFF',
        '-DALSOFT_UTILS=OFF','-DALSOFT_EXAMPLES=OFF','-DALSOFT_INSTALL=OFF',
        '-DALSOFT_EMBED_HRTF_DATA=OFF','-DALSOFT_UPDATE_BUILD_VERSION=OFF')
    run('--build',output,'--target','OpenAL','--parallel','6')
    so=output/'libopenal.so'
    print(so,hashlib.sha256(so.read_bytes()).hexdigest())
if __name__=='__main__':build()
