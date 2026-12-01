<#
.SYNOPSIS
    Copie les plugins VST3 et les applications Standalone (.exe) compilés par Visual Studio dans un dossier choisi.

.DESCRIPTION
    Cherche tous les dossiers « *_artefacts » produits par CMake/JUCE (gamme Rand à la racine, Makam Shifter dans
    MakamShifter/), dans tous les dossiers de compilation habituels :
      build\, MakamShifter\build\, out\build\* (Visual Studio « Ouvrir un dossier »), ou ceux passés en -Sources.
    Pour la configuration demandée (Release par défaut), copie :
      <Destination>\VST3\<Plugin>.vst3   (le bundle complet, c'est un dossier)
      <Destination>\Standalone\<Plugin>.exe
    Les anciennes versions présentes dans la destination sont remplacées. Rien n'est supprimé ailleurs.

.PARAMETER Destination
    Dossier de destination (créé s'il n'existe pas). Par défaut : compiled_latest à la racine du dépôt.

.PARAMETER Config
    Configuration de compilation : Release (défaut), Debug, RelWithDebInfo...

.PARAMETER Sources
    Dossiers de compilation à fouiller (facultatif). Par défaut : build, MakamShifter\build, out\build.

.PARAMETER InstallVst3
    Copie aussi les .vst3 dans le dossier VST3 commun de Windows (C:\Program Files\Common Files\VST3).
    Demande les droits administrateur.

.EXAMPLE
    .\tools\collecter_binaires.ps1 -Destination D:\Musique\Plugins
.EXAMPLE
    .\tools\collecter_binaires.ps1 -Destination D:\Plugins -Config Debug
.EXAMPLE
    .\tools\collecter_binaires.ps1 -InstallVst3
#>
[CmdletBinding()]
param(
    [string]   $Destination,
    [string]   $Config = "Release",
    [string[]] $Sources,
    [switch]   $InstallVst3
)

$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot

if (-not $Destination) { $Destination = Join-Path $repo "compiled_latest" }
if (-not $Sources) {
    $Sources = @(
        (Join-Path $repo "build"),
        (Join-Path $repo "MakamShifter\build"),
        (Join-Path $repo "out\build"),
        (Join-Path $repo "MakamShifter\out\build")
    )
}

$vstDest = Join-Path $Destination "VST3"
$exeDest = Join-Path $Destination "Standalone"
New-Item -ItemType Directory -Force -Path $vstDest, $exeDest | Out-Null

# dossiers *_artefacts de tous les dossiers de compilation qui existent
$artefacts = @()
foreach ($s in $Sources) {
    if (Test-Path $s) {
        $artefacts += Get-ChildItem -Path $s -Recurse -Directory -Filter "*_artefacts" -ErrorAction SilentlyContinue
    }
}
if ($artefacts.Count -eq 0) {
    Write-Warning "Aucun dossier *_artefacts trouvé dans : $($Sources -join ', '). As-tu compilé (cmake --build build --config $Config) ?"
    exit 1
}

$copied = @()
foreach ($a in $artefacts) {
    $cfg = Join-Path $a.FullName $Config
    if (-not (Test-Path $cfg)) { continue }

    # VST3 : le bundle .vst3 est un dossier ; on remplace l'ancien en entier
    $vstDir = Join-Path $cfg "VST3"
    if (Test-Path $vstDir) {
        foreach ($v in Get-ChildItem -Path $vstDir -Filter "*.vst3") {
            $target = Join-Path $vstDest $v.Name
            if (Test-Path $target) { Remove-Item -Recurse -Force $target }
            Copy-Item -Recurse -Force $v.FullName $target
            $copied += [pscustomobject]@{ Type = "VST3"; Nom = $v.Name; Date = $v.LastWriteTime }
        }
    }

    # Standalone : un .exe par plugin
    $exeDir = Join-Path $cfg "Standalone"
    if (Test-Path $exeDir) {
        foreach ($e in Get-ChildItem -Path $exeDir -Filter "*.exe") {
            Copy-Item -Force $e.FullName (Join-Path $exeDest $e.Name)
            $copied += [pscustomobject]@{ Type = "Standalone"; Nom = $e.Name; Date = $e.LastWriteTime }
        }
    }
}

if ($copied.Count -eq 0) {
    Write-Warning "Des dossiers *_artefacts existent, mais rien en configuration '$Config'. Essaie -Config Debug ?"
    exit 1
}

$copied | Sort-Object Type, Nom | Format-Table -AutoSize
Write-Host ("{0} fichier(s) copié(s) dans {1}" -f $copied.Count, (Resolve-Path $Destination))

# facultatif : installation dans le dossier VST3 commun (là où Live les cherche par défaut)
if ($InstallVst3) {
    $common = Join-Path $env:CommonProgramFiles "VST3"
    $isAdmin = ([Security.Principal.WindowsPrincipal] [Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
        [Security.Principal.WindowsBuiltInRole]::Administrator)
    if (-not $isAdmin) {
        Write-Host "Installation dans $common : relance avec les droits administrateur..."
        Start-Process powershell -Verb RunAs -Wait -ArgumentList @(
            "-NoProfile", "-ExecutionPolicy", "Bypass", "-Command",
            "Get-ChildItem -Path '$vstDest' -Filter *.vst3 | ForEach-Object { `$t = Join-Path '$common' `$_.Name; if (Test-Path `$t) { Remove-Item -Recurse -Force `$t }; Copy-Item -Recurse -Force `$_.FullName `$t }")
    }
    else {
        foreach ($v in Get-ChildItem -Path $vstDest -Filter "*.vst3") {
            $t = Join-Path $common $v.Name
            if (Test-Path $t) { Remove-Item -Recurse -Force $t }
            Copy-Item -Recurse -Force $v.FullName $t
        }
    }
    Write-Host "VST3 installés dans $common (relance un scan des plugins dans Live)."
}
