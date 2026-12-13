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
$archive=[IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $Sdk).Path)
try {
 foreach($name in 'lib/net462/Microsoft.Web.WebView2.Core.dll','lib/net462/Microsoft.Web.WebView2.WinForms.dll','runtimes/win-x64/native/WebView2Loader.dll','LICENSE.txt'){
  $entry=$archive.GetEntry($name)
  [IO.Compression.ZipFileExtensions]::ExtractToFile($entry,(Join-Path $dir $entry.Name),$true)
 }
} finally { $archive.Dispose() }
$web=New-Item -ItemType Directory -Force -Path (Join-Path $dir 'web')
Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot '..\web') -File | Where-Object { $_.Extension -in '.css','.js','.html' } | Copy-Item -Destination $web.FullName
$compiler=Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
& $compiler /nologo /target:winexe /platform:x64 /optimize+ "/out:$dir\StoryLite.exe" /r:System.Windows.Forms.dll /r:System.Drawing.dll "/r:$dir\Microsoft.Web.WebView2.Core.dll" "/r:$dir\Microsoft.Web.WebView2.WinForms.dll" (Join-Path $PSScriptRoot Player.cs)
if ($LASTEXITCODE) { throw 'Build failed' }
Write-Output "$dir\StoryLite.exe"
