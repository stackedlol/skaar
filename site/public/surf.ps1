# SURF installer for Windows, served at https://skaar.lol/surf.ps1
#
#   irm https://skaar.lol/surf.ps1 | iex
#
# Downloads the ready-made build (a few MB) from the Skaar repo's releases, checks its SHA-256, and installs it to
# %LOCALAPPDATA%\Programs\skaar-surf with `surf` on your PATH and a Start menu entry. Run it again to update.
# No admin rights needed. macOS and Linux: curl -fsSL https://skaar.lol/surf | sh
#
# Uninstall: delete %LOCALAPPDATA%\Programs\skaar-surf and the Start menu entry "surf", and take that folder off
# your user PATH. Best times live in %LOCALAPPDATA%\skaar-surf.
# GPLv2 or later. Source: https://github.com/stackedlol/skaar/tree/main/game/surf

# Everything runs inside this block, so a half-downloaded script runs nothing and no variables leak into your session.
& {
    $ErrorActionPreference = 'Stop'
    $ProgressPreference = 'SilentlyContinue'  # Windows PowerShell 5.1 downloads far slower with the progress bar on
    [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12

    $release = if ($env:SURF_RELEASE) { $env:SURF_RELEASE } else { 'https://github.com/stackedlol/skaar/releases/download/surf' }
    $pkg = 'surf-windows-x64.zip'
    $dir = Join-Path $env:LOCALAPPDATA 'Programs\skaar-surf'
    $parent = Split-Path $dir
    function Say($m) { Write-Host "surf: $m" }

    New-Item -ItemType Directory -Force $parent | Out-Null
    $tmp = Join-Path $parent (".surf-download-" + [guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory $tmp | Out-Null
    try {
        Say "downloading $pkg"
        Invoke-WebRequest "$release/$pkg" -OutFile "$tmp\$pkg" -UseBasicParsing
        Invoke-WebRequest "$release/SHA256SUMS" -OutFile "$tmp\SHA256SUMS" -UseBasicParsing
        $want = Get-Content "$tmp\SHA256SUMS" | ForEach-Object {
            $f = $_ -split '\s+\*?'
            if ($f.Count -ge 2 -and $f[1] -eq $pkg) { $f[0].ToLower() }
        } | Select-Object -First 1
        $got = (Get-FileHash "$tmp\$pkg" -Algorithm SHA256).Hash.ToLower()
        if ($want -ne $got) { throw "the download's checksum doesn't match (a new build may be going up): try again in a minute" }
        Expand-Archive "$tmp\$pkg" -DestinationPath "$tmp\app"

        # A running copy holds surf.exe open, so close it before swapping the folder.
        Get-Process surf -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($dir) } | ForEach-Object {
            Say 'closing the running game to update it'
            $_ | Stop-Process -Force
            $_.WaitForExit(5000) | Out-Null
        }
        if (Test-Path $dir) { Remove-Item $dir -Recurse -Force }
        Move-Item "$tmp\app" $dir
    } finally {
        Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
    }

    # `surf` on the user PATH. Read and write the raw registry value so entries like %USERPROFILE%\bin stay as written.
    $key = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey('Environment', $true)
    $path = [string]$key.GetValue('Path', '', [Microsoft.Win32.RegistryValueOptions]::DoNotExpandEnvironmentNames)
    if (-not (($path -split ';') -contains $dir)) {
        $key.SetValue('Path', (@($path.TrimEnd(';'), $dir) | Where-Object { $_ }) -join ';', [Microsoft.Win32.RegistryValueKind]::ExpandString)
        # Setting any user variable broadcasts the change, so terminals opened from now on see the new PATH.
        [Environment]::SetEnvironmentVariable('SURF_INSTALL', '1', 'User')
        [Environment]::SetEnvironmentVariable('SURF_INSTALL', $null, 'User')
        Say "added $dir to your PATH"
    }
    $key.Close()
    if (-not (($env:Path -split ';') -contains $dir)) { $env:Path = "$env:Path;$dir" }

    # A Start menu entry. Starting minimised keeps the console from flashing up before surf lets it go.
    try {
        $lnk = Join-Path ([Environment]::GetFolderPath('Programs')) 'surf.lnk'
        $s = (New-Object -ComObject WScript.Shell).CreateShortcut($lnk)
        $s.TargetPath = Join-Path $dir 'surf.exe'
        $s.WorkingDirectory = $dir
        $s.WindowStyle = 7
        $s.Description = 'surf: foggy ramps and your ghost'
        $s.Save()
    } catch {
        Say "couldn't add the Start menu entry ($($_.Exception.Message)); surf still runs from a terminal"
    }

    Say 'done. Type `surf` to play, or open surf from the Start menu (`surf --help` lists the options).'
}
