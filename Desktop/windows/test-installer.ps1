# Run on a disposable native Windows runner only. Wine does not implement
# Explorer's merged HKCR view or its context menu enumeration.
$ErrorActionPreference = 'Stop'
$root = Join-Path $env:LOCALAPPDATA 'Programs\7zip-desktop'
if ($env:GITHUB_ACTIONS -ne 'true' -or (Test-Path -LiteralPath $root)) {
    throw 'Installer smoke test requires a clean GitHub Actions runner.'
}
$setup = @(Get-ChildItem -Path 'dist/*-windows-x64-setup.exe')
if ($setup.Count -ne 1) { throw 'Expected exactly one installer' }
$work = (New-Item -ItemType Directory -Path (Join-Path $env:RUNNER_TEMP ([guid]::NewGuid()))).FullName
$classes = 'Registry::HKEY_CLASSES_ROOT'
$verb = 'SevenZipDesktop.QuickExtract'
$uninstall = Join-Path $root 'uninstall.exe'

function Run-Silent($path) {
    $result = Start-Process -FilePath $path -ArgumentList '/S' -Wait -PassThru
    if ($result.ExitCode) { throw "$path failed with exit code $($result.ExitCode)" }
}

try {
    Run-Silent $setup[0].FullName
    $shell = New-Object -ComObject Shell.Application
    $dir = $shell.NameSpace($work)
    Set-Content -LiteralPath "$work\sample.txt" -Value '7-Zip'
    foreach ($ext in 'zip', '7z') {
        $name = "测试 1.$ext"
        & "$root\7zz.exe" a -bso0 "-t$ext" "$work\$name" "$work\sample.txt"
        if ($LASTEXITCODE) { throw "Failed to create $name" }

        $icon = (Get-Item -LiteralPath "$classes\SevenZipDesktop.$ext\DefaultIcon").GetValue('')
        if ($icon -ne "`"$root\archive-icons\$ext.ico`",0" -or !(Test-Path "$root\archive-icons\$ext.ico")) {
            throw "Missing or invalid icon: $icon"
        }
        $menu = "$classes\SystemFileAssociations\.$ext\shell"
        $group = (Get-Item -LiteralPath "$menu\SevenZipDesktop").GetValue('ExtendedSubCommandsKey')
        $command = (Get-Item -LiteralPath "$menu\$verb\command").GetValue('')
        if ($command -ne "`"$root\7zip-desktop.exe`" --extract --quick -- `"%1`"" -or
            $command -ne (Get-Item -LiteralPath "$classes\$group\shell\QuickExtract\command").GetValue('')) {
            throw "Wrong extraction command: $command"
        }
        # Test what the shell actually offers, not just the presence of a key.
        $verbs = @($dir.ParseName($name).Verbs() | ForEach-Object { $_.Name.Replace('&', '') })
        if ($verbs -notcontains '7-Zip：解压到同名文件夹') {
            throw "Missing quick extract on $name. Shell verbs: $($verbs -join ', ')"
        }
    }
} finally {
    if (Test-Path -LiteralPath $uninstall) { Run-Silent $uninstall }
    Remove-Item -LiteralPath $work -Recurse -Force
}
if ((Test-Path -LiteralPath "$classes\SevenZipDesktop.zip") -or
    (Test-Path -LiteralPath "$classes\SystemFileAssociations\.zip\shell\$verb")) {
    throw 'Archive registration left behind after uninstall'
}
