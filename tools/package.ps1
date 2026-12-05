param()
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$source=Join-Path $root 'out/build/educode-qt5-release/EduCode'
$appRoot=Join-Path $root 'out/app'
$destination=Join-Path $appRoot 'EduCode'
$resolvedRoot=[IO.Path]::GetFullPath($appRoot)+[IO.Path]::DirectorySeparatorChar
$resolvedDestination=[IO.Path]::GetFullPath($destination)
if(-not $resolvedDestination.StartsWith($resolvedRoot,[StringComparison]::OrdinalIgnoreCase)){throw 'Unsafe portable destination'}
if([IO.Directory]::Exists($resolvedDestination)){[IO.Directory]::Delete($resolvedDestination,$true)}
New-Item -ItemType Directory -Force $destination | Out-Null
# A clean stage prevents retired binaries and assets from leaking into a release archive.
& robocopy $source $destination /E /XO /MT:8 /R:1 /W:1 /NFL /NDL /NJH /NJS /NP /XD CMakeFiles EduCode_autogen CoreTests_autogen /XF CoreTests.exe TeacherTests.exe Qt5Test.dll cmake_install.cmake CTestTestfile.cmake | Out-Null
if($LASTEXITCODE -ge 8){throw "Runtime copy failed: robocopy exit code $LASTEXITCODE"}
Copy-Item -LiteralPath (Join-Path $root 'README.md'),(Join-Path $root 'THIRD_PARTY_NOTICES.md') -Destination $destination -Force
Write-Output "Portable application: $destination/EduCode.exe"

