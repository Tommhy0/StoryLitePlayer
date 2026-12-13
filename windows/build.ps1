param(
 [string]$Output = (Join-Path $PSScriptRoot '..\dist\StoryLite'),
 [string]$Sdk = (Join-Path $env:TEMP 'webview2.1.0.2903.40.zip')
)
$ErrorActionPreference='Stop'
$version='1.0.2903.40'
if (!(Test-Path -LiteralPath $Sdk)) {
 Invoke-WebRequest -UseBasicParsing -Uri "https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/$version/microsoft.web.webview2.$version.nupkg" -OutFile $Sdk
}
if ((Get-FileHash -LiteralPath $Sdk -Algorithm SHA256).Hash -ne 'EF128016DD1E51C59178C827ED5B8AA3322C57AFA8675D930F8109505542AD74') {
 throw 'Unexpected WebView2 package checksum.'
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$dir=(New-Item -ItemType Directory -Force -Path $Output).FullName
$inc=New-Item -ItemType Directory -Force -Path (Join-Path (Split-Path $dir) '.wv-build')
$archive=[IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $Sdk).Path)
try {
 foreach($name in 'build/native/include/WebView2.h','build/native/x64/WebView2LoaderStatic.lib','LICENSE.txt'){
  $entry=$archive.GetEntry($name)
  $destination=if($entry.Name -eq 'LICENSE.txt'){$dir}else{$inc.FullName}
  [IO.Compression.ZipFileExtensions]::ExtractToFile($entry,(Join-Path $destination $entry.Name),$true)
 }
} finally { $archive.Dispose() }
$web=New-Item -ItemType Directory -Force -Path (Join-Path $dir 'web')
Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot '..\web') -File | Where-Object { $_.Extension -in '.css','.js','.html' } | Copy-Item -Destination $web.FullName
$vswhere=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install Visual Studio C++ build tools and the Windows SDK.' }
$vc=Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
$env:SL_SOURCE=Join-Path $PSScriptRoot 'Player.cpp'
$env:SL_BIN=Join-Path $dir 'StoryLite.exe'
$env:SL_VCVARS=$vc
Push-Location $inc.FullName
try {
 & cmd.exe /d /c 'call "%SL_VCVARS%" >nul && cl /nologo /O2 /utf-8 /MT /std:c++17 /EHsc /I. "%SL_SOURCE%" /Fe:"%SL_BIN%" /link /SUBSYSTEM:WINDOWS /OPT:REF /OPT:ICF WebView2LoaderStatic.lib user32.lib ole32.lib shell32.lib shlwapi.lib version.lib advapi32.lib'
 if($LASTEXITCODE){throw 'Build failed'}
} finally {Pop-Location}
Write-Output $env:SL_BIN
