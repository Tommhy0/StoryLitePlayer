"""Local release builds. Toolchain and signing credentials always live outside the source."""
from pathlib import Path
import os,sys,subprocess,shutil,zipfile,hashlib
r=Path(__file__).resolve().parent
os.chdir(r)
sdk=Path(os.environ.get('ANDROID_SDK_ROOT') or os.environ.get('ANDROID_HOME') or (Path.home()/'AppData/Local/Android/Sdk'))
ndk=Path(os.environ.get('ANDROID_NDK_HOME',sdk/'ndk/28.2.13676358'))
bin=sdk/'cmake/3.22.1/bin'
cmake=shutil.which('cmake') or bin/'cmake.exe'
ninja=shutil.which('ninja') or bin/'ninja.exe'
dest=r/'dist'
font=Path(os.environ.get('STORYLITE_FONT',''))
licenses={'nanosvg':'nanosvg/LICENSE','spine':'spine/LICENSE','webp':'libwebp-1.5.0/COPYING','stb':'stb/LICENSE','json':'nlohmann/LICENSE.MIT','miniaudio':'miniaudio/LICENSE','vorbis':'miniaudio/STB-LICENSE','zlib':'zlib-1.3.1/LICENSE'}
licenses.update({'ba-click-fx':'ba-click-fx/LICENSE','ba-click-fx-notices':'ba-click-fx/THIRD_PARTY_NOTICES.md'})
parallel=os.environ.get('SL_JOBS','8')
def run(*cmd,env=None):
 subprocess.run([str(c) for c in cmd],check=True,env=env)
def build(abi,android=False,targets=()):
 out=r/'build'/('android-x86' if android and abi=='x86' else abi)
 out.mkdir(parents=True,exist_ok=True)
 env=dict(os.environ)
 args=[cmake,'-G','Ninja','-S',r,'-B',out,'-DCMAKE_MAKE_PROGRAM='+str(ninja),'-DCMAKE_BUILD_TYPE=Release']
 if android:
  args+=['-DCMAKE_TOOLCHAIN_FILE='+str(ndk/'build/cmake/android.toolchain.cmake'),'-DANDROID_ABI='+abi,'-DANDROID_PLATFORM=android-26','-DANDROID_STL=c++_static']
 else:
  vs=Path(subprocess.check_output([os.environ['ProgramFiles(x86)']+'/Microsoft Visual Studio/Installer/vswhere.exe','-latest','-products','*','-requires','Microsoft.VisualStudio.Component.VC.Tools.x86.x64','-property','installationPath'],text=True).strip())
  v=vs/'VC/Auxiliary/Build'/('vcvars64.bat' if abi=='x64' else 'vcvarsamd64_x86.bat')
  for line in subprocess.check_output('cmd.exe /d /u /c call "'+str(v)+'" >nul && set',encoding='utf-16-le').splitlines():
   if '=' in line and not line.startswith('='):
    k,s=line.split('=',1);env[k.upper()]=s
  env['VSLANG']='1033'
  args+=['-DCMAKE_C_COMPILER=cl','-DCMAKE_CXX_COMPILER=cl']
 args+=['-DSTORYLITE_TESTS='+('ON' if 'check-players' in targets else 'OFF')]
 run(*args,env=env)
 run(cmake,'--build',out,'-j',parallel,'--target',*(targets or ['StoryLite']),env=env)
 return out
def windows(abi):
 d=build(abi)
 target=dest/('Windows-'+abi)
 (target/'licenses').mkdir(parents=True,exist_ok=True)
 shutil.copy2(d/'StoryLite.exe',target)
 for name,path in licenses.items():shutil.copy2(r/'third'/path,target/'licenses'/(name+'.txt'))
 if font.is_file():shutil.copy2(font,target/'AnthropicSans.ttf')
 print(target)
native_libs={}
def apk(abis,pure=False):
 for abi in abis:
  if abi not in native_libs:native_libs[abi]=build(abi,True)/'libStoryLite.so'
 binaries={abi:native_libs[abi] for abi in abis}
 bt=sdk/'build-tools/35.0.0'
 jars=Path(os.environ['JAVA_HOME'])/'bin'
 platform=sdk/'platforms/android-35/android.jar'
 keys=Path(os.environ.get('STORYLITE_KEYS',Path.home()/'.storylite/signing'))
 work=r/'build'/('apk-pure' if pure else 'apk')
 work.mkdir(parents=True,exist_ok=True);dest.mkdir(exist_ok=True)
 manifest=(r/'android/AndroidManifest.xml').read_text('utf8')
 if pure:manifest=manifest.replace('android:label="StoryLite C++"','android:label="StoryLite Pure"').replace('app.storylite.cpp.Native','android.app.NativeActivity').replace('android:hasCode="true"','android:hasCode="false"').replace('package="app.storylite.cpp"','package="app.storylite.cpp.pure"')
 (work/'AndroidManifest.xml').write_text(manifest,encoding='utf8')
 if not pure:
  run(jars/'javac.exe','--release','8','-encoding','UTF-8','-classpath',platform,'-d',work,r/'android/Native.java')
  run(jars/'java.exe','-cp',bt/'lib/d8.jar','com.android.tools.r8.D8','--min-api','26','--release','--lib',platform,'--output',work,work/'app/storylite/cpp/Native.class')
 run(bt/'aapt2.exe','compile','-o',work,r/'android/res/drawable/icon.xml')
 run(bt/'aapt2.exe','link','-I',platform,'--manifest',work/'AndroidManifest.xml','-o',work/'base.apk',*work.glob('*.flat'))
 with zipfile.ZipFile(work/'base.apk','a',compression=zipfile.ZIP_DEFLATED,compresslevel=6) as z:
  if not pure:z.write(work/'classes.dex','classes.dex')
  for abi,file in binaries.items():z.write(file,'lib/'+abi+'/libStoryLite.so')
  for k,p in licenses.items():z.write(r/'third'/p,'assets/licenses/'+k+'.txt')
  if font.is_file():z.write(font,'assets/AnthropicSans.ttf')
 run(bt/'zipalign.exe','-f','4',work/'base.apk',work/'aligned.apk')
 signer=[jars/'java.exe','-jar',bt/'lib/apksigner.jar']
 out=dest/('StoryLite-Pure.apk' if pure else 'StoryLite-Native.apk')
 run(*signer,'sign','--ks',keys/'theater.p12','--ks-key-alias','theater','--ks-pass','file:'+str(keys/'store.pass'),'--v4-signing-enabled','false','--out',out,work/'aligned.apk')
 run(*signer,'verify','--verbose',out)
 run(bt/'zipalign.exe','-c','4',out)
 print(out,out.stat().st_size,hashlib.sha256(out.read_bytes()).hexdigest())
if __name__=='__main__':
 for task in sys.argv[1:] or ['x64']:
  if task in ('x64','x86'):windows(task)
  elif task in ('android','pure'):apk(os.environ.get('SL_ABIS','arm64-v8a armeabi-v7a x86_64 x86').split(),task=='pure')
  elif task=='tests':build('x64',False,['check-players'])
  elif task.startswith('prepare-'):
   abi=task[8:];build(abi,abi not in ('x64','x86'),['webpdecoder','skeleton'])
  else:raise ValueError(task)
