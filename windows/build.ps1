param(
 [string]$Output,
 [string]$Sdk = (Join-Path $env:TEMP 'webview2.1.0.2903.40.zip'),
 [ValidateSet('x64','x86')][string]$Arch = 'x64'
)
$ErrorActionPreference='Stop'
$Arch=$Arch.ToLowerInvariant()
if (!$Output) {
 $leaf=if($Arch -eq 'x86'){'StoryLite-x86'}else{'StoryLite'}
 $Output=Join-Path $PSScriptRoot "..\dist\$leaf"
}
$version='1.0.2903.40'
if (!(Test-Path -LiteralPath $Sdk)) {
 Invoke-WebRequest -UseBasicParsing -Uri "https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/$version/microsoft.web.webview2.$version.nupkg" -OutFile $Sdk
}
if ((Get-FileHash -LiteralPath $Sdk -Algorithm SHA256).Hash -ne 'EF128016DD1E51C59178C827ED5B8AA3322C57AFA8675D930F8109505542AD74') {
 throw 'Unexpected WebView2 package checksum.'
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$dir=(New-Item -ItemType Directory -Force -Path $Output).FullName
$inc=New-Item -ItemType Directory -Force -Path (Join-Path (Split-Path $dir) ".wv-build-$Arch")
$archive=[IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $Sdk).Path)
try {
 foreach($name in 'build/native/include/WebView2.h',"build/native/$Arch/WebView2LoaderStatic.lib",'LICENSE.txt'){
  $entry=$archive.GetEntry($name)
  $destination=if($entry.Name -eq 'LICENSE.txt'){$dir}else{$inc.FullName}
  [IO.Compression.ZipFileExtensions]::ExtractToFile($entry,(Join-Path $destination $entry.Name),$true)
 }
} finally { $archive.Dispose() }
$web=New-Item -ItemType Directory -Force -Path (Join-Path $dir 'web')
$sourceWeb=Join-Path $PSScriptRoot '..\web'
$index=[IO.File]::ReadAllText((Join-Path $sourceWeb 'index.html'))
$entries=[regex]::Matches($index,'(?:src|href)="([A-Za-z0-9_-]+\.(?:css|js))"')
$webFiles=@('index.html','spine-local.js') + @($entries | ForEach-Object { $_.Groups[1].Value })
foreach($name in $webFiles){ Copy-Item -LiteralPath (Join-Path $sourceWeb $name) -Destination $web.FullName }
Copy-Item -LiteralPath (Join-Path $PSScriptRoot '..\runtime\spine-LICENSE.txt') -Destination $dir
$fx=New-Item -ItemType Directory -Force -Path (Join-Path $web.FullName 'fx')
$vendor=New-Item -ItemType Directory -Force -Path (Join-Path $fx.FullName 'vendor\ba-click-fx')
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'fx\windows.js') -Destination $fx.FullName
Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot 'fx\vendor\ba-click-fx') -File | Where-Object {
 $_.Extension -eq '.js' -or $_.Name -in 'LICENSE','THIRD_PARTY_NOTICES.md'
} | Copy-Item -Destination $vendor.FullName
# Only WebView2's local HTTPS origin loads the Windows modules. Keep file:// Web builds unchanged.
$html=Join-Path $web.FullName 'index.html'
$page=[IO.File]::ReadAllText($html).Replace('</head>','<script type="module" src="fx/windows.js"></script></head>')
[IO.File]::WriteAllText($html,$page,[Text.UTF8Encoding]::new($false))
$vswhere=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install Visual Studio C++ build tools and the Windows SDK.' }
$vcvars=if($Arch -eq 'x86'){'vcvarsamd64_x86.bat'}else{'vcvars64.bat'}
$vc=Join-Path $vs "VC\Auxiliary\Build\$vcvars"
$env:SL_SOURCE=Join-Path $PSScriptRoot 'Player.cpp'
$env:SL_VERSION=Join-Path $PSScriptRoot 'version.rc'
$env:SL_BIN=Join-Path $dir 'StoryLite.exe'
$env:SL_VCVARS=$vc
Push-Location $inc.FullName
try {
 & cmd.exe /d /c 'call "%SL_VCVARS%" >nul && rc /nologo /foVersion.res "%SL_VERSION%" && cl /nologo /O2 /utf-8 /MT /std:c++17 /EHsc /I. "%SL_SOURCE%" Version.res /Fe:"%SL_BIN%" /link /SUBSYSTEM:WINDOWS /LARGEADDRESSAWARE /OPT:REF /OPT:ICF WebView2LoaderStatic.lib user32.lib ole32.lib shell32.lib shlwapi.lib version.lib advapi32.lib'
 if($LASTEXITCODE){throw 'Build failed'}
} finally {Pop-Location}
$binary=[IO.File]::ReadAllBytes($env:SL_BIN)
$pe=[BitConverter]::ToInt32($binary,0x3c)
$expected=if($Arch -eq 'x86'){0x014c}else{0x8664}
if ([BitConverter]::ToUInt16($binary,$pe+4) -ne $expected) { throw "Unexpected PE architecture. Expected $Arch." }
Write-Output $env:SL_BIN
