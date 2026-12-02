$ErrorActionPreference='Stop'
$vswhere="${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$installation=& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if(!$installation){throw 'Visual Studio C++ tools are required.'}
$compiler=Get-ChildItem -LiteralPath (Join-Path $installation 'VC/Tools/MSVC') -Directory | Sort-Object Name -Descending | Select-Object -First 1
$env:PATH=(Join-Path $compiler.FullName 'bin/Hostx64/x64')+';'+$env:PATH
& (Join-Path $installation 'MSBuild/Current/Bin/MSBuild.exe') (Join-Path $PSScriptRoot 'MoonlitOpenWorld.sln') /p:Configuration=Release /p:Platform=x64 /p:PreferredToolArchitecture=x64 /m /v:minimal
if($LASTEXITCODE){throw 'Build failed.'}
