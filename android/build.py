"""Windows-hosted Android build. JAVA_HOME, ANDROID_SDK_ROOT and an external signing directory are required."""
from pathlib import Path
import os, sys, subprocess, tempfile, zipfile, hashlib, re
root=Path(__file__).resolve().parent
web=root.parent/'web'
html=(web/'index.html').read_text(encoding='utf8')
pages={'index.html','spine-local.js',*re.findall(r'(?:src|href)="([A-Za-z0-9_-]+\.(?:css|js))"',html)}
sdk=Path(os.environ['ANDROID_SDK_ROOT'])
java=Path(os.environ['JAVA_HOME'])/'bin'
bt=sdk/'build-tools/35.0.0'
platform=sdk/'platforms/android-35/android.jar'
clang=sdk/'ndk/28.2.13676358/toolchains/llvm/prebuilt/windows-x86_64/bin/clang++.exe'
keys=Path(sys.argv[1]).resolve()
output=Path(sys.argv[2]).resolve()
output.parent.mkdir(exist_ok=True,parents=True)
def run(*args):
    subprocess.run(list(map(str,args)),check=True)
with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
    work=Path(tmp)
    classes=work/'classes'
    classes.mkdir()
    run(java/'javac.exe','--release','8','-encoding','UTF-8','-classpath',platform,'-d',classes,*sorted((root/'src').glob('*.java')))
    run(java/'java.exe','-cp',bt/'lib/d8.jar','com.android.tools.r8.D8','--min-api','26','--release','--lib',platform,'--output',work,*classes.rglob('*.class'))
    base=work/'base.apk'
    run(bt/'aapt2.exe','compile','-o',work,*sorted((root/'res').rglob('*.xml')))
    linked=work/'linked'
    (linked/'res/drawable').mkdir(parents=True)
    run(bt/'aapt2.exe','link','--output-to-dir','-I',platform,'--manifest',root/'AndroidManifest.xml','-o',linked,*work.glob('*.flat'))
    with zipfile.ZipFile(base,'w',compression=zipfile.ZIP_DEFLATED) as z:
        for f in linked.rglob('*'):
            if f.is_file():z.write(f,f.relative_to(linked).as_posix(),zipfile.ZIP_STORED)
        z.write(work/'classes.dex','classes.dex')
        for target,abi in [('aarch64','arm64-v8a'),('armv7a','armeabi-v7a'),('x86_64','x86_64'),('i686','x86')]:
            lib=work/'libstoryio.so'
            run(clang,'--target='+target+'-linux-android'+('eabi' if target=='armv7a' else '')+'26','-std=c++17','-O3','-shared','-fPIC','-fvisibility=hidden','-fno-exceptions','-fno-rtti','-static-libstdc++','-Wl,-z,max-page-size=16384','-Wl,--gc-sections','-s','-o',lib,root/'src/storyio.cpp')
            z.write(lib,'lib/'+abi+'/libstoryio.so')
        z.write(root.parent/'runtime/spine-LICENSE.txt','assets/theater/spine-LICENSE.txt')
        for name in sorted(pages):z.write(web/name,'assets/theater/'+name)
    unsigned=work/'aligned.apk'
    run(bt/'zipalign.exe','4',base,unsigned)
    signer=[java/'java.exe','-jar',bt/'lib/apksigner.jar']
    run(*signer,'sign','--ks',keys/'theater.p12','--ks-key-alias','theater','--ks-pass','file:'+str(keys/'store.pass'),'--v4-signing-enabled','false','--out',output,unsigned)
    run(*signer,'verify','--verbose',output)
    run(bt/'zipalign.exe','-c','4',output)
    report=subprocess.check_output([str(bt/'aapt2.exe'),'dump','badging',str(output)]).decode()
    assert 'uses-permission' not in report and 'app.storylite.player' in report
    with zipfile.ZipFile(output) as z:
        assert not z.testzip()
        assert all(z.read('assets/theater/'+name)==(web/name).read_bytes() for name in pages)
print(output,output.stat().st_size,hashlib.sha256(output.read_bytes()).hexdigest())
